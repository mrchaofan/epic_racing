#include "DriveSim.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>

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
    for(double speed:{6.,10.5,16.,20.,21.,24.,27.,28.,35.,39.,43.,48.}){
        for(double stick:{.2,.48,.8})for(double sideSpeed:{0.,-2.5})check(speed,[&](double u){
            return SteeringInput::sample(u,0.,sideSpeed,stick,true).rack;
        });
    }
    for(double side:{-1.,1.}){
        // Hold the direction of travel fixed across each speed join,
        // including the low-speed keyboard and sustained-slide ranges.
        for(double speed:{8.,12.,15.,15.25,16.,17.5,21.,23.,25.,29.,35.}){
            for(bool pad:{false,true})check(speed,[&](double v){
                return SteeringInput::sample(.96*v,.28*v,.28*v-.7,side*(pad?.70:1.),pad,1.).rack;
            });
        }
        for(double speed:{5.25,6.5})for(bool pad:{false,true})check(speed,[&](double v){
            return SteeringInput::sample(.8*v,.6*v,.6*v-.4,side*(pad?.8:1.),pad,1.).rack;
        });
        for(double u:{7.,13.})for(double angle:{.41,.49,.54,.69})for(bool pad:{false,true})check(side*angle,[&](double a){
            const double v=std::hypot(u,1.5)*std::tan(a);
            return SteeringInput::sample(u,v,v-side*.4,side*(pad?.8:1.),pad,1.).rack;
        });
        for(double rotation:{.20,1.,1.15,1.55})for(bool pad:{false,true})
            check(side*rotation,[&](double x){
                return SteeringInput::sample(pad?20.:14.,side*5.,side*5.+x,side*(pad?.8:1.),pad,1.).rack;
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
        // A shallow slide should not jump to full lock when the tyres
        // regain grip partway through a short correction.
        for(bool pad:{false,true}){
            for(double t:{.16,.34})check(t,[&](double duration){
                SteeringInput::Keys keys{int(side),duration-dt,1.,pad};
                const double axis=side*(pad?.6:1.);
                const double tap=keys.update(axis,pad,dt);
                return SteeringInput::sample(9.,-.6,.1,axis,pad,tap,jd::steering::driftLock,keys.correction()).rack;
            });
            for(double speed:{1.5,4.,7.,11.,16.5,19.})check(speed,[&](double v){
                return SteeringInput::sample(v,0.,.2,side*(pad?.6:1.),pad,1.,jd::steering::driftLock,1.).rack;
            });
            for(double speed:{6.,13.})for(double angle:{.11,.19,.27,.42})check(angle,[&](double a){
                const double v=std::hypot(speed,1.5)*std::tan(a);
                return SteeringInput::sample(speed,v,v,side*(pad?.6:1.),pad,1.,jd::steering::driftLock,1.).rack;
            });
        }
        for(double slip:{.018,.058,.065,.13})check(side*slip,[](double x){
            return SteeringInput::rearSlide(x,.05);
        });
        for(double spin:{.02,.08})check(side*spin,[](double x){
            return SteeringInput::rearSlide(.07,x);
        });
        check(side*.72,[](double x){
            return SteeringInput::sample(9.,0.,0.,x,true,0.,jd::steering::driftLock,1.).rack;
        });
        for(double stick:{.085,.085+.915*.012,.35,.6})check(side*stick,[](double x){
            return SteeringInput::sample(29.,0.,0.,x,true).rack;
        });
        for(double duration:{.16,.22})check(duration,[&](double t){
            SteeringInput::Keys key{int(side),t-dt};
            return SteeringInput::sample(29.,0.,0.,side,false,key.update(side,false,dt)).rack;
        });
        for(double stick:{.38,.70,.75,.88,.90})for(double rotation:{.4,1.6})
            check(side*stick,[&](double x){
                return SteeringInput::sample(20.,5.,5.+rotation,x,true).rack;
            });
        for(double angle:{0.,.05,.06,.10,.11,.175})check(side*angle,[&](double a){
            const double forward=std::hypot(29.,1.5);
            const double v=std::tan(a*forward/29.)*forward;
            return SteeringInput::sample(29.,0.,v,side,false,.6).rack;
        });
    }
    // The inside wheel must keep turning as the linkage transitions
    // towards parallel steering. Check the full sweep on each chassis.
    for(int i=0;i<Sim::count();++i){
        const auto& c=Sim::spec(i);
        for(double offset:{-.5*c.track,.5*c.track}){
            auto angle=[&](double rack){return jd::steering::wheelAngle(rack,c.wheelbase,offset);};
            for(double join:{jd::steering::roadLock,jd::steering::parallelLock})check(join,angle);
            double last=0.;
            for(int tick=1;tick<=2048;++tick){
                const double rack=c.maxSteer*tick/2048.;
                const double wheel=angle(rack);
                assert(wheel>last && wheel<=c.maxSteer+1.e-12);
                assert(std::abs(wheel+jd::steering::wheelAngle(-rack,c.wheelbase,-offset))<1.e-12);
                const double t=std::tan(rack);
                if(rack<=jd::steering::roadLock)
                    assert(std::abs(wheel-std::atan2(c.wheelbase*t,c.wheelbase-offset*t))<1.e-12);
                if(rack>=jd::steering::parallelLock)assert(std::abs(wheel-rack)<1.e-12);
                last=wheel;
            }
        }
        for(double side:{-1.,1.}){
            auto car=rolling(i,50.);
            car.stepControls({0.,0.,side*1.4},dt);
            assert(car.steer==side*c.maxSteer);
            for(bool pad:{false,true}){
                const auto full=SteeringInput::sample(1.,12.,12.,side,pad,1.,c.maxSteer);
                assert(full.rack==side*c.maxSteer);
                assert(SteeringInput::sample(1.,12.,12.,0.,pad,0.,c.maxSteer).rack==0.);
            }
        }
    }
    // No dead spots or steering reversals at intermediate stick travel.
    for(double u:{1.,7.,11.,14.,18.,23.,30.,45.})for(double v:{-9.,-5.,-2.,0.,3.,6.,10.})for(double correction:{0.,1.}){
        double last=0.;
        for(int i=9;i<=100;++i){
            const double axis=i/100.;
            const auto a=SteeringInput::sample(u,v,v+.6,axis,true,0.,jd::steering::driftLock,correction);
            const auto b=SteeringInput::sample(u,v,v+.6,-axis,true,0.,jd::steering::driftLock,correction);
            assert(a.rack>last && a.rack==-b.rack && a.rack<=a.limit);
            if(i==100)assert(a.rack==a.limit);
            last=a.rack;
        }
        const auto tap=SteeringInput::sample(u,v,v+.6,1.,false,1.);
        const auto held=SteeringInput::sample(u,v,v+.6,1.,false,0.);
        assert(tap.rack>0. && tap.rack<=held.rack && held.rack==held.limit);
    }
    std::printf("Steering angle: max one-sided slope difference at speed, stick, hold, slip and linkage joins %.2g PASS\n",worst);
    for(double kph:{100.,160.,200.})for(bool pad:{false,true}){
        auto car=rolling(0,kph);
        for(int i=0;i<hz/2;++i)car.step({.25,0.,pad?.7:1.,0.,false,pad},dt);
        std::printf("E46 %.0f km/h %.0f%% %s, 500 ms: heading change %.2f deg, slip angle %.2f deg\n",
                    kph,pad?70.:100.,pad?"stick":"key",car.yaw*deg,car.beta*deg);
        if(kph==100.)assert(car.yaw*deg>(pad?6.4:9.4) && std::abs(car.beta)*deg<3.);
        else assert(car.yaw*deg>6. && std::abs(car.beta)*deg<5.);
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
Sim sliding(double kph,double angle,double yaw,double side){
    Sim car=rolling(0,kph);
    car.tc.enabled=false;
    car.beta=-side*angle/deg;
    car.r=side*yaw/deg;
    car.u=kph/3.6*std::cos(car.beta);
    car.v=kph/3.6*std::sin(car.beta);
    for(double& w:car.omega)w=car.u/car.setup.radius;
    car.steeringKeys={int(side),.5}; // Reverse a held key without a neutral frame.
    return car;
}

void checkDeepSlide(double yaw,std::initializer_list<double> kmh,std::initializer_list<double> angles){
    double weakest=1.e6;
    int cases=0;
    for(double kph:kmh)for(double angle:angles){
        for(double side:{-1.,1.})for(bool pad:{true,false}){
            Sim car=sliding(kph,angle,yaw,side);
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
            if(kph==30. && angle==34.)assert(firstAngle>33.);
            car.step({1.},dt);
            assert(car.steer==0.);
            ++cases;
        }
    }
    std::printf("E46 %.0f deg/s initial yaw, TC off: %d catches, minimum yaw reduction %.2f deg/s vs neutral PASS\n",
                yaw,cases,weakest);
}

// A key reversal used to be treated as a tight-circle tap at 60 km/h.
// Also reproduce a fast rotation with loaded tyres and a partial stick.
void checkSlideEntry(){
    double weakest=1.e6;
    int cases=0;
    for(double kph:{60.,70.,80.,100.,120.,140.,160.})for(double side:{-1.,1.}){
        auto entry=rolling(0,kph+(kph>=100.?8.:5.));
        entry.tc.enabled=false;
        const double lock=std::atan(10.*entry.setup.wheelbase/(entry.u*entry.u))+.04;
        for(int i=0;i<180 && -side*entry.beta*deg<15.;++i)
            entry.stepControls({.5,0.,side*lock,i<18?1.:0.},dt);
        assert(-side*entry.beta*deg>=15. && std::abs(std::hypot(entry.u,entry.v)*3.6-kph)<3.);
        entry.steeringKeys={int(side),.5};
        for(bool fromHandbrake:{false,true})for(bool pad:{false,true}){
            auto car=fromHandbrake?entry:sliding(kph,pad?18.:15.,pad?35.:20.,side);
            auto neutral=car;
            const double front=car.v+car.r*car.setup.wheelbase*(1.-car.setup.frontWeight);
            const double heading=std::abs(std::atan2(front,car.u))*deg;
            double first=0.;
            int crossed=0;
            for(int i=0;i<12;++i){
                car.step({1.,0.,-side*(pad?.8:1.),0.,false,pad},dt);
                neutral.step({1.},dt);
                if(!i)first=-side*car.steer*deg;
                if(!crossed && side*(car.lateralN[0]+car.lateralN[1])<0.)crossed=i+1;
                assert(side*car.steer<0. && !neutral.steer && car.throttle==1. && !car.brake && !car.handbrake);
            }
            const double drop=(std::abs(neutral.r)-std::abs(car.r))*deg;
            if(fromHandbrake){
                assert(first>heading && crossed && drop>15.);
                weakest=std::min(weakest,drop);
                ++cases;
            }else if(!pad){
                assert(first>heading && crossed && std::abs(car.r)*deg<16.);
            }else{
                // At a gentler yaw rate, 80% stick can slow rotation
                // without reversing the force on the front axle.
                assert(drop>(kph>=70.?15.:7.));
            }
            if(side>0. && ((!fromHandbrake && !pad && kph==60.) || (fromHandbrake && pad && kph==120.)))
                std::printf("E46 %.0f km/h %s: wheel %.2f vs front travel %.2f deg, force reversed at tick %d, yaw at 100 ms %.2f vs %.2f neutral\n",
                    kph,pad?"handbrake entry, 80% stick":"15 deg slide, key",first,heading,crossed,car.r*deg,neutral.r*deg);
        }
    }
    std::printf("E46 handbrake entry 60-160 km/h: %d catches, minimum yaw reduction %.2f deg/s vs neutral PASS\n",cases,weakest);
}

// A very deep spin can outrun the physical steering lock. Verify the
// driver can reach it immediately, with the same response as a direct rack.
void checkMechanicalLimit(){
    for(double side:{-1.,1.})for(bool pad:{true,false}){
        for(double angle:{50.,90.}){
            auto car=sliding(50.,angle,20.,side),direct=car;
            for(int tick=0;tick<12;++tick){
                car.step({1.,0.,-side,0.,false,pad},dt);
                direct.stepControls({1.,0.,-side*car.setup.maxSteer},dt);
                assert(car.steer==-side*car.setup.maxSteer && car.r==direct.r && car.v==direct.v);
            }
            car.step({1.},dt);
            assert(car.steer==0.);
        }
    }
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
    checkSlideEntry();
    checkDeepSlide(50.,{40.,55.,80.,100.,140.,200.},{8.,15.,21.,27.});
    checkDeepSlide(30.,{24.,30.,40.,55.,80.,120.},{28.,30.,34.,36.});
    checkMechanicalLimit();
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
