#include "DriveSim.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>

namespace {
using jd::Sim;
constexpr int hz=120;
constexpr double dt=1./hz,deg=57.295779513;
constexpr double speeds[]={100.,160.,200.,220.};

// Use rolling starts to compare every chassis at the same speed, including
// speeds some models cannot maintain on engine power alone.
Sim rolling(int model,double kph){
    Sim car;
    car.reset(0.,0.,0.,model);
    car.absEnabled=car.tc.enabled=true;
    car.escEnabled=false;
    car.u=kph/3.6;
    const auto& c=car.setup;
    const double rate=car.u/c.radius*c.finalDrive*9.549296586;
    while(car.gear<c.gearCount && c.gears[car.gear-1]*rate>.75*c.redline)++car.gear;
    car.rpm=std::min(c.redline,c.gears[car.gear-1]*rate);
    for(auto& w:car.omega)w=car.u/c.radius;
    return car;
}

void checkTurnResponse(){
    using jd::SteeringInput;
    double worst=0.;
    auto check=[&](double x,auto fn){
        constexpr double h=1.e-6;
        const double a=(3.*fn(x)-4.*fn(x-h)+fn(x-2.*h))/(2.*h);
        const double b=(4.*fn(x+h)-fn(x+2.*h)-3.*fn(x))/(2.*h);
        assert(std::isfinite(a) && std::isfinite(b) && std::abs(a-b)<1.e-5);
        worst=std::max(worst,std::abs(a-b));
    };
    for(double speed:{6.,10.5,16.,20.,24.,27.,28.,35.,43.,48.}){
        for(double stick:{.2,.48,.8})for(double sideSpeed:{0.,-2.5})check(speed,[&](double u){
            return SteeringInput::sample(u,0.,sideSpeed,stick,true).rack;
        });
    }
    for(double side:{-1.,1.}){
        // Hold the direction of travel fixed across each speed join,
        // including the low-speed keyboard and sustained-slide ranges.
        for(double speed:{8.,12.,15.,16.,21.,22.,25.,35.}){
            for(bool pad:{false,true})check(speed,[&](double v){
                return SteeringInput::sample(.96*v,.28*v,.28*v-.7,side*(pad?.70:1.),pad,1.).rack;
            });
        }
        for(double rotation:{.20,1.15})check(side*rotation,[&](double x){
            return SteeringInput::sample(14.,4.5,4.5+x,side,false,1.).rack;
        });
        for(double speed:{13.,23.})for(double angle:{.07,.19,speed<15.?.38:.25}){
            check(side*angle,[&](double a){
                const double v=std::hypot(speed,1.5)*std::tan(a);
                return SteeringInput::sample(speed,v,v,side*.70,true).rack;
            });
        }
        for(double t:{.16,.22})check(t,[&](double duration){
            SteeringInput::Keys key{int(side),duration-dt};
            return SteeringInput::sample(13.,-4.5,-3.9,side,false,key.update(side,false,dt)).rack;
        });
        for(double stick:{.085,.085+.915*.012,.35,.6})check(side*stick,[](double x){
            return SteeringInput::sample(29.,0.,0.,x,true).rack;
        });
        for(double duration:{.16,.22})check(duration,[&](double t){
            SteeringInput::Keys key{int(side),t-dt};
            return SteeringInput::sample(29.,0.,0.,side,false,key.update(side,false,dt)).rack;
        });
        for(double angle:{0.,.05,.06,.11})check(side*angle,[&](double a){
            const double forward=std::hypot(29.,1.5);
            const double v=std::tan(a*forward/29.)*forward;
            return SteeringInput::sample(29.,0.,v,side,false,.6).rack;
        });
    }
    // No dead spots or steering reversals at intermediate stick travel.
    for(double u:{11.,14.,18.,23.,30.,45.})for(double v:{-9.,-5.,-2.,0.,3.,6.,10.}){
        double last=0.;
        for(int i=9;i<=100;++i){
            const double axis=i/100.;
            const auto a=SteeringInput::sample(u,v,v+.6,axis,true);
            const auto b=SteeringInput::sample(u,v,v+.6,-axis,true);
            assert(a.rack>last && a.rack==-b.rack && a.rack<=a.limit);
            if(i==100)assert(a.rack==a.limit);
            last=a.rack;
        }
        const auto tap=SteeringInput::sample(u,v,v+.6,1.,false,1.);
        const auto held=SteeringInput::sample(u,v,v+.6,1.,false,0.);
        assert(tap.rack>0. && tap.rack<=held.rack && held.rack==held.limit);
    }
    std::printf("Steering angle: max one-sided slope difference at speed, stick, hold and slip joins %.2g PASS\n",worst);
    for(bool pad:{false,true}){
        auto car=rolling(0,100.);
        for(int i=0;i<hz/2;++i)car.step({.25,0.,pad?.7:1.,0.,false,pad},dt);
        std::printf("E46 100 km/h %.0f%% %s, 500 ms: heading change %.2f deg, slip angle %.2f deg\n",
                    pad?70.:100.,pad?"stick":"key",car.yaw*deg,car.beta*deg);
        assert(car.yaw*deg>(pad?6.4:9.4) && std::abs(car.beta)*deg<3.);
    }
}

void checkEnvelope(){
    double previousKey=1.,previousPad=1.;
    for(double kph:speeds){
        // Sample the first fixed step, including any controller-specific gain.
        // Keep total speed constant when varying direction of travel.
        auto sample=[&](double angle,double request,bool pad){
            auto car=rolling(0,kph);
            car.beta=angle;
            car.u=kph/3.6*std::cos(angle);
            car.v=kph/3.6*std::sin(angle);
            car.step({.25,0.,request,0.,false,pad},dt);
            return car.steer;
        };
        const double key=sample(0.,1.,false),stick=sample(0.,.35,true);
        assert(key>0. && key<previousKey && stick>0. && stick<previousPad);
        // A held key must recover full wheel travel. A direction change
        // immediately starts a new tap, without averaging the previous one.
        jd::SteeringInput::Keys keys;
        const double u=kph/3.6;
        auto press=[&](double direction){
            return jd::SteeringInput::sample(u,0.,0.,direction,false,keys.update(direction,false,dt)).rack;
        };
        const double full=sample(0.,1.,true);
        assert(key<full && press(1.)==key);
        for(int tick=1;tick<30;++tick)press(1.);
        assert(press(1.)==full);
        assert(press(-1.)==-key && press(1.)==key && press(0.)==0.);
        assert(sample(.15,1.,false)==sample(.15,1.,true));
        previousKey=key;
        previousPad=stick;
        for(bool pad:{false,true})for(double side:{-1.,1.}){
            const double request=side*(pad?.35:1.);
            const double straight=side*sample(0.,request,pad);
            const double small=side*sample(side*.02,request,pad);
            const double slide=side*sample(side*.15,request,pad);
            assert(small>0. && slide>straight && slide>small);
            assert(side*sample(-side*.15,request,pad)>0.);
            assert(sample(side*.15,0.,pad)==0.);
        }
        std::printf("%3.0f km/h   first step: key %5.3f deg   35%% stick %5.3f deg\n",
                    kph,key*deg,stick*deg);
    }
}

// Start in a slide with the same yaw momentum for both drivers. A short
// opposite input must still arrest rotation more quickly than doing nothing.
void checkCountersteer(){
    double smallestReduction=1.e6;
    for(double kph:speeds)for(int i=0;i<Sim::count();++i)for(double side:{-1.,1.}){
        auto neutral=rolling(i,kph);
        neutral.r=side*45./deg;
        neutral.beta=-side*8./deg;
        neutral.v=std::tan(neutral.beta)*neutral.u;
        auto counter=neutral;
        for(int tick=0;tick<6;++tick){
            neutral.step({.25},dt);
            counter.step({.25,0.,-side},dt);
            assert(neutral.steer==0. && side*counter.steer<0.);
        }
        const double reduction=(std::abs(neutral.r)-std::abs(counter.r))*deg;
        smallestReduction=std::min(smallestReduction,reduction);
    }
    std::printf("8 deg slide, 45 deg/s yaw: 50 ms of opposite lock reduces |yaw rate| by at least %.2f deg/s vs neutral\n",
                smallestReduction);
    assert(smallestReduction>10.);
}

// The former speed-only limit could turn the rack without reversing the
// front tyre forces in an established slide. A large yaw rate alone isn't
// proof of a successful catch, so measure both the force and the response.
void checkDeepSlide(){
    double weakest=1.e6;
    int cases=0;
    for(double kph:{40.,55.,80.,100.,140.,200.})for(double angle:{8.,15.,21.,27.}){
        for(double side:{-1.,1.})for(bool pad:{true,false}){
            Sim car=rolling(0,kph);
            car.tc.enabled=false;
            car.beta=-side*angle/deg;
            car.r=side*50./deg;
            car.u=kph/3.6*std::cos(car.beta);
            car.v=kph/3.6*std::sin(car.beta);
            for(double& w:car.omega)w=car.u/car.setup.radius;
            const auto& ch=car.setup;
            const double front=car.v+car.r*ch.wheelbase*(1.-ch.frontWeight);
            for(double magnitude:{.12,.35,.6,.72,1.}){
                const auto a=jd::SteeringInput::sample(car.u,car.v,front, magnitude,pad);
                const auto b=jd::SteeringInput::sample(car.u,car.v,front,-magnitude,pad);
                assert(a.rack==-b.rack && a.limit==b.limit && a.rack>0.);
            }
            Sim neutral=car;
            bool reversedForce=false;
            double firstAngle=0.;
            for(int tick=0;tick<12;++tick){
                neutral.step({1.},dt);
                car.step({1.,0.,-side,0.,false,pad},dt);
                if(!tick)firstAngle=std::abs(car.steer)*deg;
                assert(car.steer*side<0. && neutral.steer==0. && car.throttle==1. && !car.brake);
                reversedForce|=side*(car.lateralN[0]+car.lateralN[1])<0.;
            }
            const double reduction=(std::abs(neutral.r)-std::abs(car.r))*deg;
            weakest=std::min(weakest,reduction);
            assert(reversedForce && reduction>10. && std::abs(car.r)*deg<40.);
            if(kph==80. && angle==21. && !pad && side>0.){
                assert(firstAngle>18. && firstAngle<21.);
                std::printf("80 km/h, 21 deg slide, yaw 50 deg/s: first lock %.2f deg, yaw at 100 ms %.2f vs %.2f neutral\n",
                    firstAngle,car.r*deg,neutral.r*deg);
            }
            car.step({1.},dt);
            assert(car.steer==0.);
            ++cases;
        }
    }
    std::printf("E46 40..200 km/h, 8..27 deg slides: %d catches, minimum yaw reduction %.2f deg/s vs neutral PASS\n",cases,weakest);
}

constexpr int pulses=10;
struct Peaks {
    double beta=0.,yawRate=0.,offset=0.,yaw1=0.,beta2=0.,yaw2=0.;
    double yawGrowth=0.,betaGrowth=0.;
};

void run(Peaks& peak,int model,double kph,double throttle,double amount,int hold,int gap){
    auto left=rolling(model,kph),right=left;
    const bool pad=amount<1.;
    const int period=hold+gap,duration=pulses*period-gap;
    double ratePeak[pulses/2]{},betaPeak[pulses/2]{};
    for(int i=0;i<duration+2*hz;++i){
        const bool pressed=i<duration && i%period<hold;
        const double turn=pressed ? (i/period%2?-amount:amount) : 0.;
        for(Sim* car:{&left,&right}){
            const double request=car==&left?-turn:turn;
            car->step({throttle,0.,request,0.,false,pad},dt);
            assert(request==0. ? car->steer==0. : car->steer*request>0.);
            assert(car->throttle==throttle && car->brake==0.);
            for(int wheel=0;wheel<4;++wheel)
                assert(car->brakeNm[wheel]==0. && car->escBrakeNm[wheel]==0.);
        }
        assert(std::abs(left.y+right.y)<1.e-6 && std::abs(left.x-right.x)<1.e-6);
        assert(std::abs(left.r+right.r)<1.e-6 && std::abs(left.beta+right.beta)<1.e-6);
        const double beta=std::abs(right.beta)*deg,rate=std::abs(right.r)*deg;
        peak.beta=std::max(peak.beta,beta);
        peak.yawRate=std::max(peak.yawRate,rate);
        peak.offset=std::max(peak.offset,std::abs(right.y));
        if(i<duration+gap){
            // Each pair includes both turns and their neutral gaps. Comparing
            // full pairs avoids mistaking a left/right phase lag for growth.
            const int pair=i/(2*period);
            ratePeak[pair]=std::max(ratePeak[pair],rate);
            betaPeak[pair]=std::max(betaPeak[pair],beta);
        }
        if(i+1==duration+hz)peak.yaw1=std::max(peak.yaw1,rate);
        if(i+1==duration+2*hz){
            peak.beta2=std::max(peak.beta2,beta);
            peak.yaw2=std::max(peak.yaw2,rate);
        }
    }
    // The first pair includes initial tyre and chassis response. Compare
    // every later pair to the larger of the first two peaks.
    const auto growth=[](const double (&values)[pulses/2]){
        const double start=std::max(values[0],values[1]);
        assert(start>0.);
        return *std::max_element(values+2,values+pulses/2)/start;
    };
    peak.yawGrowth=std::max(peak.yawGrowth,growth(ratePeak));
    peak.betaGrowth=std::max(peak.betaGrowth,growth(betaPeak));
}
}

int main(){
    std::printf("%d cars, dry flat road, 120 Hz, mirrored rolling starts, TC/ABS on, ESC off\n",Sim::count());
    checkTurnResponse();
    checkEnvelope();
    checkCountersteer();
    checkDeepSlide();
    std::puts("10 alternating inputs, 0/25/50 ms gaps, 0/25/100% throttle. Then release steering for 2 s.");
    std::puts("Keys: 50/83.33/100/125/150 ms. Stick: 100/150/200 ms at 15% or 35%.");
    std::puts("Worst absolute values per column. beta in deg, yaw rate in deg/s, times since release.");
    std::puts("Growth: maximum of pairs 3-5 divided by maximum of pairs 1-2, worst ratio over runs.");
    std::puts("km/h  input       beta    yaw  max_y_m   yaw_1s  beta_2s   yaw_2s  yaw_ratio  beta_ratio");
    int runs=0;
    const auto keyTicks={6,10,12,15,18},padTicks={12,18,24};
    for(double kph:speeds)for(double amount:{1.,.15,.35}){
        Peaks p;
        for(int i=0;i<Sim::count();++i)for(double throttle:{0.,.25,1.})for(int gap:{0,3,6}){
            for(int hold:amount==1.?keyTicks:padTicks){
                run(p,i,kph,throttle,amount,hold,gap);
                runs+=2;
            }
        }
        std::printf("%4.0f  %-4s %3.0f%%  %5.2f  %5.2f   %6.3f   %6.3f   %6.3f   %6.3f    %6.3f      %6.3f\n",
                    kph,amount==1.?"keys":"pad",100.*amount,p.beta,p.yawRate,p.offset,p.yaw1,p.beta2,p.yaw2,
                    p.yawGrowth,p.betaGrowth);
        // Allow some peak variation as the speed changes under constant
        // throttle. Check the dynamics after release, not a return to lane.
        assert(p.yawGrowth<1.15 && p.betaGrowth<1.15);
        assert(p.beta<(amount==1.?2.5:.5) && p.yawRate<(amount==1.?40.:7.));
        if(kph>=160.)assert(p.offset<1. && p.yawRate<(amount==1.?17.:3.));
        assert(p.yaw1<.5 && p.beta2<.05 && p.yaw2<.05);
    }
    std::printf("%d runs PASS\n",runs);
}
