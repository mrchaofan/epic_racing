#pragma once
#include <algorithm>
#include <cmath>

namespace jd {
// Independent of UE and collision detection. Car frame: +X nose, +Y right.
// Inputs are half-length/half-width fractions, m/s and kg. FL, FR, RL, RR.
struct Damage {
    enum class Owner { NPC, Player };
    static constexpr double impactScale(Owner owner){return owner==Owner::Player?.33:1.;}
    double health=100., engine=0., cooling=0., wheel[4]{};
    // Observable mechanical response. Temperature is excess heat (0..1).
    double power=1.,temperature=0.,toe[4]{};
    double grip[4]{1.,1.,1.,1.},brakes[4]{1.,1.,1.,1.},steering[4]{1.,1.,1.,1.};
    enum class Layout { Front, Mid, Rear };
    Layout layout=Layout::Front;
    void repair(){
        const auto keep=layout;
        *this=Damage{};
        layout=keep;
    }
    // deltaV is THIS car's normal change of velocity, not closing speed.
    // Return the amount deducted from the structural meter for this event.
    double impact(double localX,double localY,double deltaV,double massKg=1350.,double tangentialSpeed=0.,
                  Owner owner=Owner::NPC){
        if(!std::isfinite(localX) || !std::isfinite(localY) || !std::isfinite(deltaV) ||
           !std::isfinite(tangentialSpeed) || !std::isfinite(massKg) || massKg<=0.)return 0.;
        const double dv=std::min(std::abs(deltaV),100.);
        constexpr double elasticSpeed=2.2;
        if(dv<=elasticSpeed)return 0.;
        const double x=std::clamp(localX,-1.,1.),y=std::clamp(localY,-1.,1.);
        const double mass=std::clamp(massKg,400.,5000.);
        // Crush-energy proxy. Ignore compliant bumper travel and limit the
        // sliding work by normal impulse. A fast glancing rub stays minor.
        const double normalJ=.5*mass*(dv*dv-elasticSpeed*elasticSpeed);
        const double scrapeJ=.055*mass*(dv-elasticSpeed)*std::min(2.*dv,std::abs(tangentialSpeed));
        const double energyJ=normalJ+scrapeJ;
        const double addedJ=increment(x,y,energyJ);
        if(addedJ<=0.)return 0.;
        // A heavier body also has a larger crush-energy budget. Calibration
        // constants are design estimates, not measured crash-test curves.
        const double capacityJ=560000.*std::pow(mass/1350.,.70);
        // Scale only the structural and component damage, after contact
        // deduplication and before saturating any individual meter.
        const double dose=addedJ/capacityJ*impactScale(owner);
        const double front=blend((x+.18)/.96),rear=blend((.18-x)/.96);
        const double centre=1.-.48*blend((std::abs(y)-.16)/.78);
        const double engineArea=layout==Layout::Front?front:layout==Layout::Rear?rear:
                                  .80*rear+.2*(1.-std::abs(x));
        const double coolerArea=layout==Layout::Rear?rear:front;
        engine=unit(engine+dose*(.09+1.12*engineArea*centre));
        cooling=unit(cooling+dose*(.075+1.33*coolerArea*centre));
        for(int i=0;i<4;++i){
            const double along=(i<2?x:-x);
            const double side=(i%2?y:-y);
            const double nearAxle=blend((along+.27)/.79);
            const double nearSide=blend((side-.04)/.70);
            // Narrow side hits load one upright. A central hit shares a
            // smaller part of the impulse across both suspension mounts.
            const double wheelZone=std::exp(-4.5*(along-.63)*(along-.63));
            const double direct=nearSide*(1.37*wheelZone+.42*nearAxle);
            wheel[i]=unit(wheel[i]+dose*(.035+.25*nearAxle*centre+direct));
        }
        const double cost=dose*100.*(.94+.06*std::abs(x)+.055*std::abs(y));
        const double lost=std::min(health,cost);
        health-=lost;
        return lost;
    }

    double wheelImpact(int index,double excessWork,double massKg,Owner owner=Owner::NPC){
        const double capacity=52000.*std::pow(massKg/1350.,.7);
        const double added=std::clamp(excessWork/capacity*impactScale(owner),0.,1.-wheel[index]);
        wheel[index]+=added;
        const double lost=std::min(health,9.*added);
        health-=lost;
        return lost;
    }

    // Damaged components react over a finite interval. There is no external
    // yaw impulse, speed correction, random steering or forced engine stop.
    void advance(double dt,double throttle,double revFraction,double speed){
        if(dt<=0.)return;
        for(auto& c:contacts)c.remaining=std::max(0.,c.remaining-dt);
        if(health>=100.)return;
        const double airflow=unit(std::abs(speed)/28.);
        const double heatIn=cooling*(.022+.19*unit(throttle)*(.35+.65*unit(revFraction)));
        const double heatOut=.085+(1.-cooling)*(.116+.22*airflow);
        temperature=unit((temperature+dt*heatIn)/(1.+dt*heatOut));
        const double wreck=blend((38.-health)/38.);
        const double target=std::max(.25,1.-.61*engine-.28*temperature-.75*wreck);
        power+=(target-power)*(dt/(.26+dt));
        const double response=dt/(.17+dt);
        for(int i=0;i<4;++i){
            const double d=wheel[i],side=i%2?1.:-1.;
            // Bent front and rear links create opposing toe errors. A
            // symmetric head-on impact increases scrub without a yaw bias.
            const double offset=(i<2?.035:-.020)*side*d;
            toe[i]+=response*(offset-toe[i]);
            grip[i]+=response*(1.-.40*d-grip[i]);
            brakes[i]+=response*(1.-.59*d-brakes[i]);
            if(i<2)steering[i]+=response*(1.-.19*d-steering[i]);
        }
    }
private:
    struct Contact {double x=0.,y=0.,peakJ=0.,remaining=0.;};
    Contact contacts[4]{};
    static double unit(double a){return std::clamp(a,0.,1.);}
    static double blend(double a){a=unit(a);return a*a*(3.-2.*a);}
    double increment(double x,double y,double energyJ){
        // Repeated fixed-step contacts in the same patch form a single
        // event. Charge only the rise in peak energy, keeping independent
        // hits on other sides of the vehicle separate.
        Contact* oldest=&contacts[0];
        for(auto& c:contacts){
            if(c.remaining>0. && std::hypot(c.x-x,c.y-y)<.67){
                const double extra=std::max(0.,energyJ-c.peakJ);
                c.peakJ+=extra;
                c.remaining=.30;
                return extra;
            }
            if(c.remaining<oldest->remaining)oldest=&c;
        }
        *oldest={x,y,energyJ,.30};
        return energyJ;
    }
};
}
