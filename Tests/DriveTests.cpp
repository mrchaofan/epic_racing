#include "DriveSim.h"
#include "SteeringInput.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
using jd::Input;
using jd::Sim;
constexpr double dt=1./120.;
constexpr double deg=57.295779513;
Sim cruise(double kph){
    Sim s; s.reset(0,0,0);
    s.u=kph/3.6;
    s.gear=kph<50?1:kph<110?2:4;
    for(double& w:s.omega)w=s.u/s.setup.radius;
    return s;
}
void ticks(Sim& s,Input in,int n){
    for(int i=0;i<n;++i)s.step(in,dt);
}
Sim playback(int fps){
    Sim s; int tick=0;
    double accumulator=0;
    for(int f=0;f<fps*15;++f){
        accumulator+=1./fps;
        while(accumulator>=dt-1e-12){
            Input in{tick<1300?.81:0., tick>1300?.7:0., tick>480?.72*std::sin(.026*tick):0.};
            s.step(in,dt); ++tick;accumulator-=dt;
        }
    }
    assert(tick==1800);
    return s;
}
// These regressions drive the same SI model as the game. No intervention in
// velocity, yaw, wheel speed or pose once the driver starts a run.
struct Stop {
    double metres=0.,seconds=0.,meanSlip=0.,meanAx=0.;
};
Stop stopFromLaunch(int index,bool pad){
    Sim car;
    car.reset(0,0,0,index);
    for(int j=0;j<1800 && car.u<100./3.6;++j)car.step({1.,0.,0.,0.,false,pad},dt);
    assert(car.u>=100./3.6);
    const double from=car.x;
    int n=0,window=0;
    double slip=0.,accel=0.;
    while(car.u>0. && n<900){
        car.step({0.,1.,0.,0.,false,pad},dt);
        ++n;
        if(car.u>12. && car.u<24.){
            slip-=car.slip[0];accel+=car.ax;
            ++window;
        }
    }
    assert(n<900 && window>20 && car.u==0. && car.y==0.);
    return {car.x-from,n*dt,slip/window,accel/window};
}

void keyboardThrottle(){
    Sim off,on,physical;
    on.tc.enabled=physical.tc.enabled=true;
    int full=0,released=0;
    double low=1.,high=0.,mean=0.;
    for(int i=0;i<360;++i){
        // The same W pulses with stick steering must operate the same
        // pedal with either assist state, even during actual torque cuts.
        const bool press=i<48 || (i>=60 && i<300 && (i-60)%30<12);
        auto key=Input::keys(press,.25);
        key.gamepad=true;
        const double before=off.throttle;
        on.step(key,dt);off.step(key,dt);
        physical.stepControls({on.throttle,0.,on.steer},dt);
        assert(on.throttle==off.throttle && on.throttle>=0. && on.throttle<=1.);
        assert(on.u==physical.u && on.v==physical.v && on.r==physical.r &&
               on.tc.reduction==physical.tc.reduction && on.shaftNm==physical.shaftNm);
        if(press && before<1.)assert(on.throttle>before);
        if(!press && before>0.)assert(on.throttle<before);
        if(i==0)assert(on.throttle>0. && on.throttle<.10);
        if(!full && on.throttle==1.)full=i+1;
        if(i==47){
            assert(on.tc.reduction>0.);
            for(int mode=0;mode<4;++mode){
                auto cancel=on;
                auto input=Input::keys(false);
                if(mode==0)input.brake=.63;
                if(mode==1)input.handbrake=1.;
                if(mode==2)input.reverse=true;
                if(mode==3)input={.37};
                cancel.step(input,dt);
                assert(cancel.gasKey.travel==0. && cancel.throttle==input.throttle &&
                       cancel.brake==input.brake && cancel.handbrake==input.handbrake);
            }
        }
        if(i>=120 && i<300){
            low=std::min(low,on.throttle);
            high=std::max(high,on.throttle);
            mean+=on.throttle/180.;
        }
        if(i>=300 && !released && on.throttle==0.)released=i-299;
    }
    assert(full>0 && full<=30 && released>0 && released+18<=36);
    assert(low>.2 && high<.85 && mean>.45 && mean<.60);
    std::printf("Keyboard W: full in %.0f ms, 100 ms on / 150 ms off pedal %.1f..%.1f%% mean %.1f%%, lift to zero %.0f ms after last press, TC on/off and physical replay PASS\n",
        full*dt*1000.,low*100.,high*100.,100.*mean,(released+18)*dt*1000.);
}

void gripEntry(){
    // The RX-7 and Elise demand more lateral acceleration than the E46
    // for the same rack angle. Include both short-wheelbase cars.
    struct Entry {int model,lift;};
    constexpr Entry cases[]={{0,0},{0,24},{0,48},{0,90},{0,180},{3,90},{11,180}};
    for(double side:{-1.,1.})for(auto [model,lift]:cases){
        Sim car;
        car.reset(0.,0.,0.,model);
        car.tc.enabled=car.absEnabled=true;
        for(int tick=0;tick<400 && car.u*3.6<44.;++tick)car.step(Input::keys(true),dt);
        assert(car.u*3.6>=44. && car.u*3.6<44.5);
        const int turn=std::max(90,lift);
        double peak=0.,spin=0.,oversteer=0.;
        for(int tick=0;tick<turn+270;++tick){
            car.step(Input::keys(tick<lift,tick<turn?side:0.),dt);
            peak=std::max(peak,std::abs(car.beta)*deg);
            if(tick<lift)oversteer=std::max(oversteer,-side*car.beta*deg);
            spin=std::max(spin,.5*(car.slip[2]+car.slip[3]));
            assert(car.brake==0. && car.handbrake==0. && car.u>0.);
        }
        // Demand modest oversteer while still under power. Lifting early
        // should hold the line and a longer pull must still be recoverable.
        if(lift<turn)assert(peak<3.);
        else if(model==0)assert(oversteer>(turn==90?3.1:8.) && spin>.175);
        else assert(oversteer>4.);
        assert(peak<(model==0 && turn==90?5.:10.) && spin<.20);
        assert(car.throttle==0. && std::abs(car.beta)<.005 && std::abs(car.r)<.01);
        std::printf("TC grip from 44 km/h %s: %s, turn %.0f ms, lift after %.0f ms, peak sideslip %.2f deg, peak rear slip %.2f%% PASS\n",
                    side<0.?"left":"right",Sim::name(model),turn*dt*1000.,lift*dt*1000.,peak,100.*spin);
    }
}

void tractionWheelBrake(){
    // Begin with one spinning contact patch. During this first step the
    // driveline slew limit keeps shaft torque identical with TC on and off,
    // so the change in wheel speed isolates the brake's physical effect.
    int actuations=0;
    double leastDrop=1.e6;
    for(int model:{0,1,9})for(double direction:{-1.,1.})for(int axle:{0,2}){
        const jd::Controls power{1.,0.,0.,0.,direction<0.};
        double leftTorque=0.;
        for(int wheel:{axle,axle+1}){
            Sim entry;
            entry.reset(0.,0.,0.,model);
            entry.absEnabled=entry.tc.enabled=true;
            entry.u=8.*direction;
            entry.gear=power.reverse?-1:1;
            entry.rpm=4000.;entry.boost=1.;entry.shaftNm=1100.*direction;
            for(double& rate:entry.omega)rate=entry.u/entry.setup.radius;
            entry.slip[wheel]=direction*.52;
            entry.omega[wheel]+=entry.slip[wheel]*std::hypot(entry.u,1.5)/entry.setup.radius;
            Sim manual=entry,controlled=entry;
            manual.tc.enabled=false;
            manual.stepControls(power,dt);
            controlled.stepControls(power,dt);
            assert(controlled.shaftNm==manual.shaftNm && controlled.throttle==1. && controlled.brake==0.);
            const bool driven=axle==0?entry.setup.frontDrive>0.:entry.setup.frontDrive<1.;
            for(int i=0;i<4;++i){
                assert(manual.tcBrakeNm[i]==0. && controlled.brakeNm[i]==0. && controlled.escBrakeNm[i]==0.);
                if(i!=wheel || !driven)assert(controlled.tcBrakeNm[i]==0. && controlled.omega[i]==manual.omega[i]);
            }
            if(!driven)continue;
            ++actuations;
            const double torque=controlled.tcBrakeNm[wheel];
            const double drop=direction*(manual.omega[wheel]-controlled.omega[wheel]);
            assert(torque>0. && drop>0. && direction*(manual.slip[wheel]-controlled.slip[wheel])>0.);
            if(wheel==axle)leftTorque=torque;
            else assert(torque==leftTorque);
            leastDrop=std::min(leastDrop,drop);

            Sim both=entry;
            both.omega[wheel^1]=entry.omega[wheel];
            both.slip[wheel^1]=entry.slip[wheel];
            both.stepControls(power,dt);
            assert(both.tc.reduction>0.);
            for(double brake:both.tcBrakeNm)assert(brake==0.);

            // An active wheel request must yield to either driver brake
            // and to ESC when it uses the same outside front wheel.
            for(bool parking:{false,true}){
                Sim braking=controlled;
                braking.stepControls({1.,parking?0.:1.,0.,parking?1.:0.,power.reverse},dt);
                assert(braking.tc.brakeDemand[wheel]>0.);
                for(double brake:braking.tcBrakeNm)assert(brake==0.);
            }
            if(axle==0 && !power.reverse){
                Sim yaw=entry;
                yaw.escEnabled=true;
                yaw.r=wheel==0?1.:-1.;yaw.v=-2.*yaw.r;yaw.rearSlip=.24*yaw.r;
                yaw.stepControls(power,dt);
                assert(yaw.tc.brakeDemand[wheel]>0. && yaw.escBrakeNm[wheel]>0. && yaw.tcBrakeNm[wheel]==0.);
            }
        }
    }
    assert(actuations==16);
    std::printf("TC wheel brake: %d driven-wheel cases, minimum extra speed drop %.3f rad/s at equal shaft torque, D/R, mirrored RWD/AWD/FWD, common spin and brake priority PASS\n",actuations,leastDrop);
}

void brakeCheck(){
    std::puts("\nE46: first step at 100 km/h to rest, 12-24 m/s sampling window");
    std::puts("input   distance_m   time_s   avg_ax  mean_FL_brake_slip");
    for(bool pad:{false,true}){
        const auto b=stopFromLaunch(0,pad);
        std::printf("%5s     %6.2f    %.3f   %6.2f         %.3f\n",
            pad?"pad":"keys",b.metres,b.seconds,b.meanAx,b.meanSlip);
        assert(b.meanSlip>.94 && b.metres>39. && b.metres<45.);
    }
    // Hold the initial speed exactly constant across adhesion and grade cases.
    auto exact=[](double kph,double muScale,double slope){
        Sim car=cruise(kph);
        car.grade=slope;car.surfaceGrip=muScale;
        for(int i=0;i<1400 && car.u>0.;++i)car.step({0.,1.},dt);
        assert(car.u==0.);
        return car.x;
    };
    const double flat=exact(100.,1.,0.),wet=exact(100.,.62,0.),up=exact(100.,1.,.08);
    const double down=exact(100.,1.,-.08),fast=exact(140.,1.,0.);
    std::printf("E46 fixed start, rolling wheels: 100-0 flat %.2f m, grip x0.62 %.2f m, +8%% %.2f m, -8%% %.2f m, 140-0 flat %.2f m\n",flat,wet,up,down,fast);
    assert(up<flat && flat<down && wet>flat*1.4 && fast>flat*1.8);
}

// Check the driver's entire brake request, including pressure vented by ABS.
void checkBrakeCircuit(const Sim& car,int wheel,int heldTicks){
    const double share=wheel<2?car.setup.brakeBias:1.-car.setup.brakeBias;
    const double pressure=share*car.setup.mass*9.80665*.77*car.setup.radius;
    const double travel=std::min(1.,heldTicks*dt/.040);
    const double linePressure=pressure*travel*travel*(3.-2.*travel);
    assert(std::abs(car.brakeNm[wheel]+car.absReleaseNm[wheel]-linePressure)<1e-6);
}

void antiLockBrakes(){
    struct Result {double distance=0.,locked=0.,release=0.;};
    for(double grip:{1.,.38})for(bool reverse:{false,true}){
        const double direction=reverse?-1.:1.;
        Sim starting=cruise(reverse?-60.:100.);
        if(reverse)starting.gear=-1;
        starting.surfaceGrip=grip;
        auto stopping=[&](bool abs){
            Sim car=starting;
            car.absEnabled=abs;
            Result result;
            for(int i=0;i<1800 && direction*car.u>0.;++i){
                car.step({0.,1.,0.,0.,reverse},dt);
                assert(car.brake==1. && car.throttle==0. && car.steer==0.);
                bool locked=false,release=false;
                for(int wheel=0;wheel<4;++wheel){
                    checkBrakeCircuit(car,wheel,i+1);
                    assert((abs || car.absReleaseNm[wheel]==0.) && car.escBrakeNm[wheel]==0.);
                    locked|=car.slip[wheel]*direction<-.85;
                    release|=car.absReleaseNm[wheel]>1.;
                }
                if(locked && direction*car.u>3.)result.locked+=dt;
                if(release)result.release+=dt;
            }
            assert(car.u==0.);
            result.distance=direction*(car.x-starting.x);
            return result;
        };
        const Result raw=stopping(false),controlled=stopping(true);
        std::printf("ABS %.2f grip %s: %.2f -> %.2f m, locking %.3f -> %.3f s, release %.3f s\n",
            grip,reverse?"R":"D",raw.distance,controlled.distance,raw.locked,controlled.locked,controlled.release);
        assert(raw.locked>.4 && controlled.locked==0. && controlled.release>.5 && controlled.distance<.95*raw.distance);
        starting.absEnabled=true;
        ticks(starting,{0.,1.,0.,0.,reverse},12);
        assert(*std::max_element(starting.absReleaseNm,starting.absReleaseNm+4)>1.);
        starting.step({0.,0.,0.,0.,reverse},dt);
        for(int wheel=0;wheel<4;++wheel)
            assert(starting.brakeNm[wheel]==0. && starting.absReleaseNm[wheel]==0.);
    }
    Sim direct=cruise(60.),controlled=direct;
    controlled.absEnabled=true;
    for(int i=0;i<60;++i){
        direct.step({0.,0.,0.,1.},dt);
        controlled.step({0.,0.,0.,1.},dt);
        assert(direct.u==controlled.u && direct.v==controlled.v && direct.r==controlled.r);
        for(int wheel=0;wheel<4;++wheel)
            assert(direct.omega[wheel]==controlled.omega[wheel] && controlled.absReleaseNm[wheel]==0.);
    }
}

void brakeCurveConsistency(){
    auto trace=[](int framesPerSecond,bool pad,bool otherAssists){
        Sim car=cruise(100.);
        car.absEnabled=true;
        car.tc.enabled=car.escEnabled=otherAssists;
        std::array<std::array<double,4>,480> curve{};
        double timeBank=0.;
        std::size_t tick=0;
        while(tick<curve.size()){
            timeBank+=1./framesPerSecond;
            while(timeBank>=dt-1.e-12 && tick<curve.size()){
                timeBank-=dt;
                const double speed=car.u;
                car.step({0.,1.,0.,0.,false,pad},dt);
                assert(car.u<=speed);
                curve[tick++]={car.x,car.u,car.ax,car.brakeNm[0]};
            }
        }
        return curve;
    };
    const auto reference=trace(120,false,false);
    for(int fps:{24,60,144})for(bool pad:{false,true})for(bool otherAssists:{false,true})
        assert(trace(fps,pad,otherAssists)==reference);
    std::puts("ABS speed, distance, deceleration and pressure traces match at fixed 120 Hz across inputs, render rates and other assists");
}

void directPedals(){
    // Both pedals register on the first tick. Lifting W while S remains
    // held must not restart the master cylinder's stroke or select reverse.
    for(double speed:{0.,100.}){
        Sim car=cruise(speed);
        car.tc.enabled=car.absEnabled=true;
        for(int tick=1;tick<=180;++tick){
            const double throttle=tick<=160?1.:0.;
            car.step({throttle,1.},dt);
            assert(car.throttle==throttle && car.brake==1. && car.gear>0);
            for(int wheel=0;wheel<4;++wheel){
                checkBrakeCircuit(car,wheel,tick);
                assert(car.brakeNm[wheel]>0.);
            }
        }
        car.step({},dt);
        assert(car.throttle==0. && car.brake==0.);
        for(int wheel=0;wheel<4;++wheel)
            assert(car.brakeNm[wheel]==0. && car.absReleaseNm[wheel]==0.);
    }
    std::puts("W+S immediate pedals, 40 ms pressure rise, sustained brake after W release and same-tick vent PASS");

    Sim gas=cruise(80.);
    Sim both=gas;
    for(int i=0;i<12;++i){
        gas.step({.8},dt);
        both.step({.8,.85},dt);
        assert(gas.throttle==.8 && both.throttle==.8 && both.brake==.85);
        if(i==0)assert(both.shaftNm==gas.shaftNm);
        for(double torque:both.brakeNm)assert(torque>0.);
    }
    assert(both.u<gas.u);
    both.step({},dt);
    assert(both.throttle==0. && both.brake==0.);
    for(double torque:both.brakeNm)assert(torque==0.);

    for(bool reverse:{false,true}){
        const double sign=reverse?-1.:1.;
        Sim car=cruise(-sign*28.8);
        car.gear=reverse?1:-1;
        int frames=0;
        for(;frames<420 && sign*car.u<=0.;++frames){
            car.step({1.,0.,0.,0.,reverse},dt);
            assert(car.gear*sign>0. && car.throttle==1. && car.brake==0.);
            for(double torque:car.brakeNm)assert(torque==0.);
        }
        assert(frames<420);
        std::printf("Moving direction selection %s: %.3f s to change direction, no service brake torque\n",
            reverse?"R":"D",frames*dt);
    }
}

// Sample the whole launch. A single check at 250 ms can miss a large cut
// and a second surge before the car has even reached walking speed.
void tractionLaunch(){
    for(int model=0;model<Sim::count();++model){
        Sim car;car.reset(0.,0.,0.,model);
        car.tc.enabled=car.absEnabled=true;
        double early=0.,mean=0.,peak=0.,step=0.,travel=0.,overspeed=0.;
        for(int i=0;i<60;++i){
            const double before=car.tc.reduction;
            car.step({1.},dt);
            const double trim=car.tc.reduction;
            const double change=std::abs(trim-before);
            if(i<18)early+=trim/18.;
            mean+=trim/60.;
            peak=std::max(peak,trim);
            step=std::max(step,change);
            travel+=change;
            const double front=car.setup.frontDrive;
            const double omega=.5*(front*(car.omega[0]+car.omega[1])+(1.-front)*(car.omega[2]+car.omega[3]));
            overspeed=std::max(overspeed,omega*car.setup.radius-car.u);
            assert(trim>=0. && trim<=.94 && car.throttle==1. && car.brake==0.);
        }
        std::printf("TC launch car %2d | first 150 ms mean %4.1f%% | first 500 ms mean %4.1f%%, peak %4.1f%%, step %4.1f pp, variation %5.1f pp, tread overspeed %.2f m/s\n",
                    model,100.*early,100.*mean,100.*peak,100.*step,100.*travel,overspeed);
        assert(step<.12 && overspeed<10.5);
        if(model==0){
            assert(early<.165 && mean<.38 && peak<.53 && step<.075 && travel<.7);
            assert(overspeed>5. && overspeed<5.5);
        }
    }
}

void tractionContinuity(){
    // Hold controller history fixed on both sides of every join. Use
    // one-sided second-order differences so a kink cannot average away.
    jd::TractionControl start;
    start.enabled=true;
    const double load[]={3000.,3000.,3000.,3000.};
    auto sample=[&](jd::TractionControl& tc,double speed,double left,double right,double gas,double rate,double step=dt){
        const double slip[]={0.,0.,left,right},omega[]={0.,0.,rate,rate};
        return tc.driveScale(1,gas,speed,0.,0.,0.,0.,slip,omega,load,step);
    };
    for(int i=0;i<8;++i)sample(start,8.,.43,.26,1.,16.);
    assert(start.reduction>.1);
    auto scale=[&](double speed,double left,double right,double gas=1.,double rate=16.){
        auto tc=start;
        return sample(tc,speed,left,right,gas,rate);
    };
    double worst=0.;
    auto check=[&](double x,auto fn){
        constexpr double h=1.e-6;
        const double y=fn(x);
        const double a=(3.*y-4.*fn(x-h)+fn(x-2.*h))/(2.*h);
        const double b=(4.*fn(x+h)-fn(x+2.*h)-3.*y)/(2.*h);
        assert(std::isfinite(a) && std::isfinite(b) && std::abs(a-b)<1.e-5);
        worst=std::max(worst,std::abs(a-b));
    };
    for(double v:{0.,1.,2.,2.5,6.,6.5,7.,8.,11.,15.,23.,27.})
        for(double slip:{.16,.37,.52,.88})
            check(v,[&](double x){return scale(std::abs(x),slip,.21);});
    for(double slip:{.0,.01,.20,.202,.25,.28,.42,.56})
        check(slip,[&](double x){return scale(7.,x,.20);});
    // Equal loaded wheels at speed, where the identity of the faster
    // wheel changes. Check pedal and wheel-speed gates with a live cut.
    check(.12,[&](double x){return scale(30.,x,.12);});
    for(double gas:{.02,.06,.25,.55,.75,.95})check(gas,[&](double x){return scale(3.,.6,.4,x);});
    for(double rate:{0.,1.})check(rate,[&](double x){return scale(3.,.6,.4,1.,x);});
    for(double rate:{0.,16.})check(rate,[&](double x){return scale(12.,.6,.4,1.,x);});
    check(.25,[&](double x){return scale(12.,x,.22,1.,8.);});
    // Run the clock with no wheelspin before applying the same probe.
    // This separates time under power from regulator memory.
    auto probe=[&](double held,double speed,double angle,double spin,double gas=1.,double hand=0.,
                   double lateral=6.,double grip=1.){
        jd::TractionControl tc;
        tc.enabled=true;
        sample(tc,speed,0.,0.,1.,16.,held-dt);
        const double slip[]={0.,0.,spin,spin},omega[]={0.,0.,16.,16.};
        return tc.driveScale(1,gas,speed,0.,0.,angle,lateral,slip,omega,load,dt,hand,grip);
    };
    check(.75,[&](double x){return probe(x,3.,0.,.80);});
    check(.75,[&](double x){return probe(x,3.,0.,2.1);});
    for(double speed:{2.,6.,11.,15.,23.})
        check(speed,[&](double x){return probe(1.,x,.20,.74);});
    for(double angle:{.025,.035,.11,.12,.19,.38})
        check(angle,[&](double x){return probe(.8,13.,x,.58);});
    // At the same wheel speed check the crossover from slow to medium
    // bends and the return to normal intervention at highway speed.
    for(double speed:{4.,9.,11.5,14.,16.,18.,27.})
        check(speed,[&](double x){return probe(.8,x,.05,x<6.?.42:.20);});
    for(double speed:{14.,18.,27.})check(speed,[&](double x){return probe(.8,x,.13,.12);});
    for(double angle:{.035,.108,.12})check(angle,[&](double x){return probe(.8,11.,x,.20);});
    for(double angle:{.108,.18,.26})check(angle,[&](double x){return probe(.8,18.,x,.12);});
    for(double gas:{.25,.75})check(gas,[&](double x){return probe(.8,18.,.05,.16,x);});
    for(double grip:{.64,1.})check(grip,[&](double x){return probe(.8,18.,.05,.16,1.,0.,6.,x);});
    for(double gas:{.55,.95})check(gas,[&](double x){return probe(.8,11.,.05,.16,x);});
    for(double hand:{0.,.5})check(hand,[&](double x){return probe(.8,11.,.05,.16,1.,x);});
    for(double lateral:{12.,16.})check(lateral,[&](double x){return probe(.8,11.,.05,.16,1.,0.,x);});
    assert(probe(.8,11.,.05,.16,1.,0.,13.5)>probe(.8,11.,.05,.16,1.,0.,14.5));
    assert(probe(.8,11.,.05,.16)>probe(.8,11.,.05,.16,.55));
    assert(probe(.8,11.,.12,.16)==probe(.8,11.,.12,.16,.55));
    assert(probe(.8,16.,.05,.16)>probe(.8,16.,.05,.16,.55));
    assert(probe(.8,16.,.05,.16)>probe(.8,16.,.05,.16,1.,0.,6.,.64));
    assert(probe(.8,18.,.26,.16)==probe(.8,18.,.26,.16,.55));
    assert(probe(.8,27.,.05,.16)==probe(.8,27.,.05,.16,.55));
    // Probe the sport target with actual rear lock in the controller
    // history. Each side of a join must start from the same history.
    auto sport=[&](double speed,double angle,double spin){
        jd::TractionControl tc;
        tc.enabled=true;
        const double locked[]={0.,0.,-.8,-.8},sliding[]={0.,0.,spin,spin};
        const double omega[]={0.,0.,16.,16.};
        tc.driveScale(1,0.,13.,0.,0.,.2,6.,locked,omega,load,.1,1.);
        return tc.driveScale(1,1.,speed,0.,0.,angle,6.,sliding,omega,load,dt);
    };
    for(double angle:{.035,.12,.19,.38})check(angle,[&](double x){return sport(13.,x,.74);});
    for(double speed:{2.,11.,15.,23.})check(speed,[&](double x){return sport(x,.3,.72);});
    for(double spin:{.70,1.10})check(spin,[&](double x){return sport(13.,.3,x);});
    assert(probe(.75,3.,0.,.8)>probe(.05,3.,0.,.8));
    assert(probe(.75,13.,.16,.50)==probe(.05,13.,.16,.50));
    assert(probe(.75,30.,.16,.50)==probe(.05,30.,.16,.50));
    std::printf("TC drive scale: hold time, speed, lateral and longitudinal slip, throttle and wheel speed joins, max one-sided slope difference %.2g PASS\n",worst);
}

void tractionControl(){
    for(int index:{0,1,9})for(double grip:{1.,.64})for(bool reverse:{false,true}){
        Sim manual,controlled;
        manual.reset(0.,0.,0.,index);
        manual.surfaceGrip=grip;
        controlled=manual;
        controlled.tc.enabled=true;
        const double direction=reverse?-1.:1.;
        auto slip=[&](const Sim& c){
            const auto overspeed=[&](int i){return std::max(0.,direction*c.slip[i]);};
            const double front=c.setup.frontDrive;
            return .5*(front*(overspeed(0)+overspeed(1))+(1.-front)*(overspeed(2)+overspeed(3)));
        };
        double before=0.,after=0.,trim=0.;
        for(int i=0;i<480;++i){
            const Input input{1.,0.,0.,0.,reverse};
            manual.step(input,dt);
            controlled.step(input,dt);
            before+=slip(manual)*dt;
            after+=slip(controlled)*dt;
            trim=std::max(trim,controlled.tc.reduction);
            assert(controlled.throttle==1. && controlled.brake==0. && controlled.steer==0.);
            for(int wheel=0;wheel<4;++wheel)
                assert(controlled.brakeNm[wheel]==0. && controlled.escBrakeNm[wheel]==0.);
            if(index==0 && grip==1. && !reverse && i==29){
                std::printf("TC E46 dry launch at 0.25 s: slip %.3f, reduction %.1f%%\n",
                    slip(controlled),controlled.tc.reduction*100.);
                assert(slip(controlled)>1. && controlled.tc.reduction<.45);
            }
        }
        std::printf("TC car %d grip %.2f %s: slip integral %.3f -> %.3f, peak trim %.1f%%\n",
            index,grip,reverse?"R":"D",before,after,trim*100.);
        assert(trim<=.94 && direction*controlled.u>3.);
        if(before>1.)assert(after<before*.8 && trim>.10);
        else assert(after<=before+.1);
        controlled.tc.enabled=false;
        controlled.step({1.,0.,0.,0.,reverse},dt);
        assert(controlled.tc.reduction==0.);
    }
}

void tractionDirection(){
    jd::TractionControl forward,reverse;
    forward.enabled=reverse.enabled=true;
    const double forwardSlip[]={0.,0.,.64,.39},reverseSlip[]={0.,0.,-.64,-.39};
    const double forwardSpin[]={12.,13.,17.,18.},reverseSpin[]={-12.,-13.,-17.,-18.};
    const double load[]={2700.,3400.,2800.,3200.};
    for(int i=0;i<80;++i){
        const double f=forward.driveScale(1,1.,12.,0.,0.,.06,2.,forwardSlip,forwardSpin,load,dt);
        const double r=reverse.driveScale(-1,1.,12.,0.,0.,.06,2.,reverseSlip,reverseSpin,load,dt);
        assert(f==r);
    }
    assert(forward.reduction>0. && reverse.reduction>0.);
    assert(reverse.driveScale(-1,1.,12.,0.,0.,.06,2.,forwardSlip,forwardSpin,load,dt)==1.);
    std::puts("TC matched wheel states are symmetric in D/R; opposite rolling wheels do not cut torque");
}

void tractionHold(){
    const double load[]={3000.,3000.,3000.,3000.};
    auto step=[&](jd::TractionControl& tc,int gear,double gas,double spin,double speed=3.,
                  double angle=0.,double hand=0.,double elapsed=dt){
        const double sign=gear<0?-1.:1.;
        const double slip[]={0.,0.,sign*spin,sign*spin},omega[]={0.,0.,sign*40.,sign*40.};
        return tc.driveScale(gear,gas,speed,0.,0.,angle,0.,slip,omega,load,elapsed,hand);
    };
    jd::TractionControl start;
    start.enabled=true;
    auto held=start;
    for(int i=0;i<90;++i)assert(step(held,1,1.,0.)==1.);
    const double fresh=step(start,1,1.,.69);
    assert(fresh<1.);
    auto shifted=held,reversed=held,lifted=held,disabled=held;
    assert(step(shifted,2,1.,.69)==1.);
    assert(step(reversed,-1,1.,.69)==fresh);
    assert(step(lifted,1,0.,0.)==1. && step(lifted,1,1.,.69)==fresh);
    disabled.enabled=false;
    assert(step(disabled,1,1.,.69)==1.);
    disabled.enabled=true;
    assert(step(disabled,1,1.,.69)==fresh);
    assert(step(held,1,0.,0.,3.,0.,0.,0.)==1.);
    // A long pull alone cannot unlock powered oversteer. Require actual
    // rear-wheel braking and restore road control after grip returns.
    auto turn=[&](jd::TractionControl& tc){return step(tc,1,1.,.38,13.,.25);};
    auto rolling=held,locked=held,braked=held;
    for(int i=0;i<15;++i){
        step(rolling,1,0.,0.,13.,.25,1.);
        step(locked,1,0.,-.75,13.,.25);
        step(braked,1,0.,-.75,13.,.25,1.);
    }
    auto recovered=braked;
    for(int i=0;i<90;++i)step(recovered,1,0.,0.,13.);
    const double normal=turn(held);
    assert(normal<1. && turn(rolling)==normal && turn(locked)==normal && turn(recovered)==normal);
    assert(turn(braked)==1.);
    for(int i=0;i<30;++i)step(braked,1,1.,1.2,13.,.25);
    assert(braked.reduction>.5);
    std::puts("TC launch history, grip turn, handbrake with and without lock, grip recovery and overspin protection PASS");
}

void highSpeedTraction(){
    for(int index:{0,1,9,10}){
        Sim entry;
        entry.reset(0.,0.,0.,index);
        entry.u=120./3.6;
        const auto& chassis=entry.setup;
        double wheelRate=entry.u/chassis.radius*chassis.finalDrive*9.549296586;
        while(entry.gear<chassis.gearCount && chassis.gears[entry.gear-1]*wheelRate>.88*chassis.redline)
            ++entry.gear;
        for(double& wheel:entry.omega)wheel=entry.u/chassis.radius;
        ticks(entry,{1.},42);
        Sim manual=entry,controlled=entry;
        controlled.tc.enabled=true;
        double manualSlip=0.,controlledSlip=0.;
        int consecutive=0,longest=0;
        auto worstSlip=[&](const Sim& car){
            double worst=0.;
            for(int i=0;i<4;++i)
                if(i<2?chassis.frontDrive>0.:chassis.frontDrive<1.)worst=std::max(worst,car.slip[i]);
            return worst;
        };
        constexpr int settling=60,steps=360;
        for(int i=0;i<steps;++i){
            for(auto* car:{&manual,&controlled}){
                car->surfaceGrip+=(.32-car->surfaceGrip)*(1.-std::exp(-25.*dt));
                car->step({1.},dt);
            }
            assert(controlled.throttle==1. && controlled.brake==0. && controlled.steer==0.);
            if(i<settling)continue;
            const double slip=worstSlip(controlled);
            manualSlip+=worstSlip(manual);
            controlledSlip+=slip;
            consecutive=slip>.15?consecutive+1:0;
            longest=std::max(longest,consecutive);
        }
        manualSlip/=steps-settling;
        controlledSlip/=steps-settling;
        std::printf("120 km/h full throttle, grip .32, car %d: uncontrolled %.3f, TC %.3f, consecutive >15%% %.3f s\n",
            index,manualSlip,controlledSlip,longest*dt);
        assert(manualSlip>.15 && controlledSlip<.10 && longest*dt<.05 && controlled.u>entry.u);
    }
}

void lowSpeedTurnTraction(){
    for(double side:{-1.,1.}){
        Sim car=cruise(40.);
        car.gear=2;
        car.tc.enabled=true;
        ticks(car,{.2,0.,side*.30},30);
        double peakSlip=0.;
        for(int i=0;i<120;++i){
            car.step({.6,0.,side*.30},dt);
            peakSlip=std::max({peakSlip,car.slip[2],car.slip[3]});
            assert(car.throttle==.6 && car.tc.reduction==0.);
        }
        assert(peakSlip>.02 && peakSlip<.10);
        std::printf("40 km/h light powered turn: peak driven-wheel slip %.1f%% without torque cut\n",peakSlip*100.);
    }
}

// Compare sustained bends with a shorter full-key turn. Start under
// power so the controller inherits wheelspin and the actual shift history.
void poweredBends(){
    for(int model=0;model<Sim::count();++model){
        Sim entry;
        entry.reset(0.,0.,0.,model);
        entry.absEnabled=entry.tc.enabled=true;
        for(int i=0;i<1200 && entry.u*3.6<60.;++i)entry.step(Input::keys(true),dt);
        assert(entry.u*3.6>=60.);
        for(bool key:{false,true}){
            if(key && model!=0)continue;
            const int duration=key?90:180;
            Sim left=entry,right=entry;
            double trim=0.,spin=0.,peakBeta=0.,peakSlip=0.;
            for(int tick=0;tick<duration;++tick){
                auto input=key?Input::keys(true,1.):Input{1.,0.,.65,0.,false,true};
                right.step(input,dt);
                input.steer=-input.steer;
                left.step(input,dt);
                assert(std::abs(right.r+left.r)<1.e-7 && std::abs(right.tc.reduction-left.tc.reduction)<1.e-7);
                assert(right.throttle==1. && right.brake==0. && right.handbrake==0. && right.steer>0.);
                double slip=0.,weight=0.;
                for(int i=0;i<4;++i){
                    if(i<2?right.setup.frontDrive==0.:right.setup.frontDrive==1.)continue;
                    weight+=right.load[i];
                    slip+=right.load[i]*right.slip[i];
                }
                trim+=right.tc.reduction/duration;
                spin+=slip/weight/duration;
                peakSlip=std::max(peakSlip,.5*(right.slip[2]+right.slip[3]));
                peakBeta=std::max(peakBeta,std::abs(right.beta)*deg);
            }
            std::printf("TC powered bend car %2d from 60 km/h, %s: mean trim %.2f%%, load-weighted slip %.2f%%, "
                        "peak sideslip %.2f deg, exit %.2f km/h\n",model,key?"key 750 ms":"65% stick 1500 ms",
                        trim*100.,spin*100.,peakBeta,3.6*right.u);
            if(key){
                assert(peakSlip>.09 && peakSlip<.14 && peakBeta>4. && peakBeta<7. && trim<.56);
            }else{
                assert(right.u>entry.u && peakBeta<4. && spin>0. && spin<.085);
                if(model==0 || model==9)assert(trim<.40 && spin>.05);
                if(model==1)assert(trim<.08);
            }
            double peakRelease=0.,opposite=0.;
            int lastRotation=0;
            for(int i=0;i<270;++i){
                right.step(key?Input::keys(false):Input{},dt);
                peakRelease=std::max(peakRelease,std::abs(right.beta)*deg);
                opposite=std::max(opposite,-right.r*deg);
                if(std::abs(right.r)*deg>1.)lastRotation=i+1;
            }
            assert(right.tc.reduction==0. && std::abs(right.beta)<.01 && std::abs(right.r)<.02);
            if(key){
                assert(peakRelease<8. && opposite<2. && (lastRotation+1)*dt<.85);
                std::printf("TC E46 key release: peak sideslip %.2f deg, opposite yaw %.2f deg/s, "
                            "yaw below 1 deg/s after %.3f s PASS\n",peakRelease,opposite,(lastRotation+1)*dt);
            }
        }
    }
}

void reverseSpin(){
    // A fast reverse turn can carry the car forward while the driver
    // stays in R. A wheel crossing zero must not toggle a full torque cut.
    double worst=0.;
    int runs=0;
    for(int model=0;model<Sim::count();++model)for(double speed:{35.,40.})for(double side:{-1.,1.}){
        Sim car;
        car.reset(0.,0.,0.,model);
        car.absEnabled=car.tc.enabled=true;
        for(int i=0;i<1200 && -car.u*3.6<speed;++i)car.step({1.,0.,0.,0.,true},dt);
        assert(-car.u*3.6>=speed);
        double peak=0.;
        for(int i=0;i<180;++i){
            const double before=car.tc.reduction;
            car.step({1.,0.,side,0.,true},dt);
            assert(car.gear<0 && car.throttle==1. && car.brake==0.);
            peak=std::max(peak,std::abs(car.tc.reduction-before));
        }
        assert(car.u>0. && peak<.16);
        if(model==0 && side>0.)std::printf("TC reverse spin E46 from %.0f km/h: peak step %.2f pp\n",speed,100.*peak);
        worst=std::max(worst,peak);
        ++runs;
    }
    std::printf("TC reverse spin: %d runs, maximum single-step torque cut change %.2f pp PASS\n",runs,worst*100.);
}

void cornerShifts(){
    // Use the physical rack so a new keyboard or stick curve cannot hide a
    // gearbox regression. Both runs accelerate from rest on the same tyres.
    auto launch=[](double gas,double rack){
        Sim car;
        car.reset(0.,0.,0.);
        for(int i=0;i<900 && car.u<44./3.6;++i)car.stepControls({gas,0.,rack},dt);
        assert(car.u>=44./3.6 && car.gear==1 && car.shift==0.);
        return car;
    };
    // Lateral load alone must not prevent a normal part-throttle upshift.
    for(double rack:{0.,-.10,.10}){
        auto car=launch(.42,rack);
        assert(std::abs(car.rearSlip)<.06 && (rack==0. || std::abs(car.ay)>3.));
        for(int i=0;i<60;++i)car.stepControls({.20,0.,rack},dt);
        assert(car.gear==2 && car.shift==0. && std::abs(car.beta)<.06);
    }
    for(double side:{-1.,1.}){
        auto car=launch(1.,0.);
        for(int i=0;i<120 && side*car.rearSlip<.24;++i)car.stepControls({1.,0.,side*.20},dt);
        const double counter=-side*.09;
        for(int i=0;i<18;++i)car.stepControls({1.,0.,counter},dt);
        assert(side*car.rearSlip>.20 && side*car.ay>4. && car.gear==1);
        // Lifting to 60% with the rear wheels spinning used to shift into
        // second on the very first step and interrupt power for 167 ms.
        double minSlip=1.,minThrust=1.e6;
        for(int i=0;i<36;++i){
            car.stepControls({.60,0.,counter},dt);
            minSlip=std::min(minSlip,.5*(car.slip[2]+car.slip[3]));
            minThrust=std::min(minThrust,car.tireN[2]+car.tireN[3]);
            assert(car.gear==1 && car.shift==0. && car.throttle==.60);
        }
        assert(minSlip>.12 && minThrust>1000.);
        std::printf("E46 part lift %s: first gear, min rear slip %.3f, min thrust %.0f N\n",
                    side<0.?"left":"right",minSlip,minThrust);
    }
    std::puts("E46 part lift: straight and grip bends shift 1->2, powered slides hold 1 PASS");
}

void stabilityControl(){
    for(double direction:{-1.,1.})for(double side:{-1.,1.}){
        Sim initial=cruise(direction*79.2);
        initial.gear=direction<0.?-1:3;
        initial.v=-side*direction*5.5;
        initial.r=side*60./deg;
        initial.frontSlip=side*direction*.17;
        initial.rearSlip=side*direction*.26;
        Sim manual=initial,controlled=initial;
        controlled.escEnabled=true;
        int first=-1;
        double peak=0.;
        const Input input{0.,0.,0.,0.,direction<0.};
        for(int i=0;i<60;++i){
            manual.step(input,dt);
            controlled.step(input,dt);
            int actuated=0;
            for(int wheel=0;wheel<4;++wheel){
                assert(controlled.brakeNm[wheel]==0.);
                const double used=controlled.escBrakeNm[wheel];
                if(used>0.){
                    if(first<0)first=wheel;
                    peak=std::max(peak,used);
                    ++actuated;
                }
            }
            assert(actuated<=1 && controlled.throttle==0. && controlled.steer==0. && controlled.brake==0.);
        }
        const int outside=side*direction>0.?0:1;
        std::printf("ESC %s %s: first wheel %d, peak %.1f N m, yaw %.2f -> %.2f deg/s\n",
            direction<0.?"R":"D",side<0.?"left":"right",first,peak,side*manual.r*deg,side*controlled.r*deg);
        assert(first==outside && peak>100. && std::abs(controlled.r)<std::abs(manual.r));
        initial.escEnabled=true;
        initial.step({0.,1.,0.,0.,direction<0.},dt);
        for(int wheel=0;wheel<4;++wheel)
            assert(initial.escBrakeNm[wheel]==0. && initial.brakeNm[wheel]>0.);
    }
}

void donut(){
    for(bool tc:{false,true})for(bool pad:{false,true})for(double side:{-1.,1.}){
        Sim car;
        car.tc.enabled=tc;
        double swept=0.,longest=0.;
        for(int i=0;i<1800;++i){
            const double previousYaw=car.yaw;
            car.step(pad?Input{1.,0.,side,0.,false,true}:Input::keys(true,side),dt);
            assert(car.gear>0 && car.brake==0. && car.throttle>0. && (i<23 || car.throttle==1.));
            for(double torque:car.brakeNm)assert(torque==0.);
            if(std::hypot(car.u,car.v)<44./3.6 && -side*car.beta>.40 &&
               side*car.r>.70 && .5*(car.slip[2]+car.slip[3])>.23){
                swept+=side*(car.yaw-previousYaw)*deg;
                longest=std::max(longest,swept);
            }else swept=0.;
        }
        std::printf("E46 donut %-4s %-5s TC %-5s: %.1f consecutive degrees of powered oversteer\n",
            pad?"pad":"keys",side<0.?"left":"right",tc?"sport":"off",longest);
        assert(car.tc.enabled==tc && (tc?longest==0.:longest>720.));
        if(tc)assert(car.tc.reduction>.1);
    }
}

void powerSlide(){
    std::puts("\nE46, sustained analogue drift and fixed keyboard recovery, no handbrake");
    for(bool pad:{false,true})for(double side:{-1.,1.}){
        Sim car;
        const double entry=(pad?44.:55.)/3.6;
        for(int i=0;i<900 && car.u<entry;++i)car.step({1.},dt);
        const int turnIn=pad?70:64;
        const int exit=turnIn+(pad?420:39);
        int duration=0,longest=0,reversals=0,yawSign=1;
        double peakSide=0.,opposite=0.;
        for(int tick=0;tick<exit+480;++tick){
            double turn=1.;
            if(tick>=exit)turn=0.;
            else if(tick>=turnIn)
                turn=pad?std::clamp(-.48+2.*(side*car.beta+.26)-.25*(side*car.r-.29),-1.,1.):-1.;
            car.step({tick<exit?1.:0.,0.,side*turn,0.,false,pad},dt);
            const double slide=-side*car.beta*deg;
            if(slide>=10. && slide<=28. && car.u>10. && side*car.r>.1 &&
               side*car.r<1.25 && side*car.steer<-.01745 && .5*(car.slip[2]+car.slip[3])>.12)
                longest=std::max(longest,++duration);
            else duration=0;
            peakSide=std::max(peakSide,std::abs(slide));
            if(tick>=exit){
                assert(car.steer==0.);
                const double yaw=side*car.r*deg;
                opposite=std::min(opposite,yaw);
                const int next=yaw>3.?1:yaw<-3.?-1:0;
                if(next && next!=yawSign){++reversals;yawSign=next;}
            }
        }
        std::printf("%s %s  slide %.3f s  peak beta %.2f deg  reverse yaw %.2f deg/s  large reversals %d  exit beta %.2f deg\n",
            pad?"pad":"keys",side<0.?"left":"right",longest*dt,peakSide,opposite,reversals,car.beta*deg);
        assert(longest*dt>(pad?3.:.18) && peakSide>13. && peakSide<34.);
        assert(opposite>(pad?-7.:-3.) && reversals<=(pad?1:0) && std::abs(car.beta)*deg<1.);
    }
}

void deepKeyRecovery(){
    // Keep the earlier 68/35 timing as a separate, deeper slide. This
    // case checks a late correction and the car's free motion on release.
    for(double side:{-1.,1.}){
        Sim car;
        for(int i=0;i<900 && car.u<55./3.6;++i)car.step({1.},dt);
        ticks(car,{1.,0.,side},68);
        const double before=side*car.r*deg;
        double peakSlide=0.,opposite=0.,releaseYaw=0.;
        int settledAfter=0;
        for(int i=0;i<35+480;++i){
            car.step(i<35?Input{1.,0.,-side}:Input{},dt);
            const double yaw=side*car.r*deg;
            peakSlide=std::max(peakSlide,-side*car.beta*deg);
            opposite=std::min(opposite,yaw);
            if(i<35){
                assert(side*car.steer<0.);
                releaseYaw=yaw;
            }else{
                assert(car.steer==0.);
                // Use the last excursion, not the first zero crossing.
                if(std::abs(yaw)>3. || std::abs(car.beta)*deg>1.)settledAfter=i-35+1;
            }
        }
        std::printf("E46 68/35 keys %s: yaw %.2f -> %.2f deg/s, peak beta %.2f deg, opposite yaw %.2f deg/s, settled in %.3f s\n",
                    side<0.?"left":"right",before,releaseYaw,peakSlide,opposite,settledAfter*dt);
        assert(before>40. && releaseYaw<.5*before && peakSlide>18. && peakSlide<34.);
        assert(opposite>-3. && settledAfter*dt<3.);
    }
}

void lowSpeedRecovery(){
    Sim car=cruise(6.);
    car.r=35./deg;
    double reverse=0., returnYaw=0.;
    for(int i=0;i<240;++i){
        car.step({},dt);
        reverse=std::min(reverse,car.r*deg);
        if(reverse<0.)returnYaw=std::max(returnYaw,car.r*deg);
    }
    std::printf("E46 6 km/h free yaw decay: %.2f deg/s opposite peak, %.2f deg/s re-crossing\n",reverse,returnYaw);
    assert(reverse>-8. && returnYaw<3. && std::abs(car.r)*deg<.1);
}

// Verify forces and angle changes at simulation frequency, including the
// transitions between braking, rotation, opposite lock and centering.
struct Continuity {
    double rackStep=0.,driveStep=0.,gasStep=0.,brakeStep=0.,maxGrip=0.;
    void drive(Sim& c,Input input) {
        const Sim before=c;
        c.step(input,dt);
        // The physical model has no idea whether a keyboard or a stick
        // supplied these road-wheel angles. Replay them directly as a cross-check.
        Sim physical=before;
        physical.stepControls({input.throttle,input.brake,c.steer,input.handbrake,input.reverse},dt);
        assert(c.u==physical.u && c.v==physical.v && c.r==physical.r && c.yaw==physical.yaw);
        assert(c.throttle==input.throttle && c.brake==input.brake);
        verify(c,before);
    }
    void driveRack(Sim& c,jd::Controls command){
        const Sim before=c;
        c.stepControls(command,dt);
        verify(c,before);
    }
    void verify(const Sim& c,const Sim& before){
        const auto& p=c.setup;
        const double normal=p.mass*9.80665*std::sqrt(1.-c.grade*c.grade)
            +.6125*(before.u*before.u+before.v*before.v)*p.downArea;
        double sum=0.;
        for(int i=0;i<4;++i){
            sum+=c.load[i];
            const double combined=std::hypot(c.tireN[i],c.lateralN[i]);
            assert(c.load[i]>=0. && combined<=c.frictionN[i]+.15);
            maxGrip=std::max(maxGrip,combined/std::max(1.,c.frictionN[i]));
        }
        assert(std::abs(sum-normal)<1e-6);
        rackStep=std::max(rackStep,deg*std::abs(c.steer-before.steer));
        gasStep=std::max(gasStep,std::abs(c.throttle-before.throttle));
        brakeStep=std::max(brakeStep,std::abs(c.brake-before.brake));
        const double efficiency=p.frontDrive>0. && p.frontDrive<1.?.864:.906;
        const double full=p.peakTorque*p.gears[0]*p.finalDrive*efficiency;
        driveStep=std::max(driveStep,std::abs(c.shaftNm-before.shaftNm)/full);
        assert(driveStep<.21 && std::abs(c.steer)<=p.maxSteer);
    }
};

void axleBalance(Continuity& check){
    std::puts("\nFixed rack, 0.35 s pedal step.");
    std::puts("car    pedal     deg    front_N   rear_N    F_Fy_N    R_Fy_N  front_slip  rear_slip  yaw_deg/s  beta_deg");
    for(int index:{0,9}){
        Sim entry;entry.reset(0,0,0,index);
        entry.u=66./3.6;entry.gear=2;
        for(double& w:entry.omega)w=entry.u/entry.setup.radius;
        // Reuse the measured entry angles of the original 66 km/h test.
        // Isolate axle balance from the device-specific steering envelope.
        const double rack=(index==0?4.82:4.94)/deg;
        for(int i=0;i<360;++i)check.driveRack(entry,{std::clamp(.12+.55*(66./3.6-entry.u),0.,1.),0.,rack});
        auto pedal=[&](const char* label,double throttle,double brake){
            Sim c=entry;
            for(int i=0;i<42;++i){
                check.driveRack(c,{throttle,brake,rack});
                assert(std::abs(c.steer-entry.steer)<1e-6);
            }
            std::printf("%s    %-6s   %.2f    %7.1f  %7.1f  %8.1f  %8.1f   %7.2f     %7.2f    %7.2f   %7.2f\n",
                index?"FK8":"E46",label,c.steer*deg,c.load[0]+c.load[1],c.load[2]+c.load[3],
                c.lateralN[0]+c.lateralN[1],c.lateralN[2]+c.lateralN[3],
                c.frontSlip*deg,c.rearSlip*deg,c.r*deg,c.beta*deg);
            return c;
        };
        const Sim keep=pedal("cruise",.18,0.);
        const Sim gas=pedal("WOT",1.,0.);
        const Sim trail=pedal("27% B",0.,.27);
        const Sim heavy=pedal("65% B",0.,.65);
        auto front=[](const Sim& c){return c.load[0]+c.load[1];};
        assert(front(gas)+600.<front(keep) && front(keep)+750.<front(trail) && front(trail)<front(heavy));
        assert(gas.pitch>0. && trail.pitch<0. && heavy.pitch<trail.pitch);
        assert(trail.r>keep.r*1.12 && heavy.r<keep.r*.93 && heavy.ay<trail.ay);
        if(index==0)assert(gas.r>keep.r*1.2 && gas.rearSlip>keep.rearSlip*1.4);
        else assert(gas.r<keep.r*.78 && gas.ay<keep.ay && gas.frontSlip>gas.rearSlip*1.8);
    }
}

void manualSteering(){
    for(bool pad:{false,true})for(double speed:{-28.8,0.,30.,54.,80.,140.}){
        for(double rack:{-.12,0.,.12})for(double turn:{-1.,0.,1.}){
            const auto plain=jd::SteeringInput::sample(speed/3.6,0.,0.,turn,pad);
            Sim sliding=cruise(speed);
            sliding.steer=rack;
            sliding.v=-.35*sliding.u;
            const double front=sliding.v;
            // The first fixed step is a tap, including a change of sign.
            const double tap=pad || turn==0.?0.:1.;
            const auto want=jd::SteeringInput::sample(sliding.u,sliding.v,front,turn,pad,tap);
            sliding.step({.8,0.,turn,0.,speed<0.,pad},dt);
            assert(sliding.steer==want.rack && sliding.steerLimit==want.limit);
            if(turn==0.)assert(sliding.steer==0.);
            else assert(sliding.steer*turn>0. && std::abs(sliding.steer)<=jd::steering::roadLock);
            const auto mirror=jd::SteeringInput::sample(speed/3.6,front,front,-turn,pad,tap);
            assert(want.rack==-mirror.rack && want.limit==mirror.limit);
            if(std::abs(speed)>=54. && turn!=0.)assert(std::abs(sliding.steer)>std::abs(plain.rack));
        }
    }
    std::puts("Manual rack: immediate neutral and direction, speed and sideslip envelope, both input types PASS");
}

void smoothness(){
    Continuity check;
    axleBalance(check);
    manualSteering();
    for(bool pad:{false,true}){
        Sim c;
        for(int i=0;i<960;++i)check.drive(c,{1.,0.,1.,0.,false,pad});
        for(int index=0;index<Sim::count();++index){
            c.reset(0,0,0,index);
            for(int i=0;i<1800 && c.u<100./3.6;++i)check.drive(c,{1.,0.,0.,0.,false,pad});
            for(int i=0;i<800 && c.u>0.;++i)check.drive(c,{0.,1.,0.,0.,false,pad});
            assert(c.u==0.);
            for(int i=0;i<240;++i)check.drive(c,{i<160?1.:0.,1.,0.,0.,false,pad});
        }
    }
    std::printf("Max per 120 Hz step: rack %.3f deg, shaft %.3f of first-gear rating, throttle %.3f, brake %.3f. Max tyre utilisation %.5f\n",
        check.rackStep,check.driveStep,check.gasStep,check.brakeStep,check.maxGrip);
}

void contactDamage(){
    jd::Damage d;
    for(double dv:{0.,.1,1.,2.2}){
        assert(d.impact(.6,1.,dv,1350.,40.)==0.);
        d.advance(dt,1.,1.,30.);
    }
    assert(d.health==100. && d.power==1. && d.temperature==0.);
    const double first=d.impact(.6,1.,10.);
    for(int k=0;k<120;++k){
        d.advance(dt,0.,0.,0.);
        assert(d.impact(.58,.97,10.)==0.);
    }
    const double extra=d.impact(.6,1.,15.);
    jd::Damage single;
    assert(first>0. && extra>0. && std::abs(first+extra-single.impact(.6,1.,15.))<1.e-10);
    assert(std::abs(d.wheel[1]-single.wheel[1])<1.e-10);
    assert(std::abs(d.impact(.6,-1.,10.)-first)<1.e-10);
    for(int k=0;k<37;++k)d.advance(dt,0.,0.,0.);
    assert(std::abs(d.impact(.6,1.,10.)-first)<1.e-10);
    jd::Damage scrape,fast;
    const double glancing=scrape.impact(.6,1.,10.,1350.,20.);
    assert(glancing>first && glancing<1.25*first);
    assert(fast.impact(.6,1.,10.,1350.,70.)==glancing);
    std::printf("\nContact loss: delta-v 10 m/s %.2f, peak to 15 m/s +%.2f, 10 m/s with capped scrape %.2f\n",
        first,extra,glancing);
}

// Establish the same rolling state after each impact. Isolate mechanical
// changes from the initial collision impulse, rotation and body displacement.
void wheelDamage(){
    std::puts("E46 from 80 km/h, delta-v 15 m/s at wheel. Separate 1.50 s straight run and full stop");
    std::puts("hit     health  wheel  toe_deg  grip  brake  steer   lateral_m  stop_m  stop_yaw_deg");
    double healthy=0.,right=0.,yaw=0.;
    for(int corner:{-1,1,0,3,2}){
        const bool front=corner<2;
        const double sign=corner%2?1.:-1.;
        Sim c;c.reset(0,0,0);
        auto& d=c.damage;
        if(corner>=0)d.impact(front?.60:-.64,sign,15.,c.setup.mass);
        ticks(c,{0.,1.},120);ticks(c,{},36);
        c.u=80./3.6;c.gear=2;
        for(double& w:c.omega)w=c.u/c.setup.radius;
        Sim b=c;
        ticks(c,{.14},180);
        double path=0.;
        for(int j=0;j<900 && b.u>0.;++j){
            const double x=b.x,y=b.y;
            b.step({0.,1.},dt);
            path+=std::hypot(b.x-x,b.y-y);
        }
        assert(b.u==0.);
        const int idx=std::max(corner,0);
        const char* label[]={"none","FL","FR","RL","RR"};
        std::printf("%-4s   %6.2f   %.2f    %5.2f   %.2f   %.2f   %.2f      %6.3f   %5.2f        %6.3f\n",
            label[corner+1],d.health,d.wheel[idx],deg*d.toe[idx],d.grip[idx],d.brakes[idx],d.steering[idx],c.y,path,b.yaw*deg);
        if(corner<0){
            assert(c.y==0. && b.yaw==0. && path>20.);
            healthy=path;continue;
        }
        assert(d.wheel[idx]>.5 && d.wheel[idx^1]<.05 && d.grip[idx]<.8 && d.brakes[idx]<.71);
        assert(sign*d.toe[idx]*(front?1.:-1.)>.009);
        if(front)assert(d.steering[idx]<.91);
        assert(sign*c.y>(front?.75:.35) && sign*b.yaw*deg<-.3 && path>healthy+.5);
        if(sign>0.){right=c.y;yaw=b.yaw;}
        else assert(std::abs(right+c.y)<1.e-6 && std::abs(yaw+b.yaw)<1.e-6);
    }
}

void engineDamage(){
    std::puts("E46 centre front hit, stationary restart");
    std::puts("delta_v_m/s  health   engine  cooling  torque_factor_at_100  0-100_s");
    int previous=0;
    for(double dv:{0.,10.,15.,20.}){
        Sim c;c.reset(0,0,0);
        auto& d=c.damage;
        d.impact(1.,0.,dv,c.setup.mass);
        ticks(c,{0.,1.},120);ticks(c,{},60);
        int t=0;
        while(c.u<100./3.6 && t<1800){c.step({1.},dt);++t;}
        assert(t<1800 && t>previous && std::abs(c.y)<1.e-8);
        previous=t;
        std::printf("%10.1f   %6.2f     %.2f     %.2f                %.3f      %.3f\n",
            dv,d.health,d.engine,d.cooling,d.power,t*dt);
    }
    jd::Damage radiator;radiator.impact(1.,0.,17.);
    for(int i=0;i<240;++i)radiator.advance(dt,0.,.2,28.);
    const double cold=radiator.power;
    for(int i=0;i<1200;++i)radiator.advance(dt,1.,.95,28.);
    const double hot=radiator.power,peak=radiator.temperature;
    for(int i=0;i<1200;++i)radiator.advance(dt,0.,.2,28.);
    assert(peak>radiator.temperature && hot+.05<cold && radiator.power>hot+.05);
    std::printf("Delta-v 17 m/s, torque factor after idle, 10 s load, 10 s lift: %.3f -> %.3f -> %.3f\n",
        cold,hot,radiator.power);
    double low=1.e6,high=0.;
    for(int i=0;i<Sim::count();++i){
        Sim c;c.reset(0,0,0,i);
        auto& d=c.damage;
        using Layout=jd::Damage::Layout;
        const auto layout=i==2?Layout::Rear:i==5 || i==8 || i==11?Layout::Mid:Layout::Front;
        assert(d.layout==layout);
        auto front=d,rear=d;
        front.impact(1.,0.,15.,c.setup.mass);rear.impact(-1.,0.,15.,c.setup.mass);
        assert((front.engine>rear.engine)==(layout==Layout::Front));
        assert((rear.cooling>front.cooling)==(layout==Layout::Rear));
        d.impact(1.,0.,50.,c.setup.mass);
        assert(d.health==0. && d.power==1.);
        for(int j=0;j<240;++j){
            const auto before=d;
            c.step({0.,1.},dt);
            assert(d.power>=.25 && d.power<=before.power && before.power-d.power<.024);
            for(int w=0;w<4;++w){
                assert(std::abs(d.toe[w]-before.toe[w])<.0017 && std::abs(d.toe[w])<=.035);
                assert(d.grip[w]>=.60 && d.brakes[w]>=.41 && d.steering[w]>=.81);
            }
        }
        ticks(c,{},90);ticks(c,{1.},720);
        assert(d.power<.251 && c.u>4. && std::abs(c.y)<1.e-7);
        low=std::min(low,c.u*3.6);high=std::max(high,c.u*3.6);
        ticks(c,{0.,1.},900);
        assert(c.u==0.);
        d.repair();
        assert(d.layout==layout && d.health==100. && d.engine==0. && d.cooling==0. && d.power==1. && d.temperature==0.);
        for(int w=0;w<4;++w)
            assert(d.wheel[w]==0. && d.toe[w]==0. && d.grip[w]==1. && d.brakes[w]==1. && d.steering[w]==1.);
        assert(d.impact(1.,0.,15.,c.setup.mass)>0. && d.engine==front.engine);
    }
    std::printf("All %d cars at zero health, 6 s launch %.1f-%.1f km/h, full stop and repair PASS\n",Sim::count(),low,high);
}

int main(){
    std::puts("# 120 Hz portable C++ / simulated inputs / dry flat road");
    std::puts("car                            0-100_s   100-0_m  peak_ax   min_ax  max_pitch_deg  min_pitch_deg");
    for(int i=0;i<Sim::count();++i){
        Sim s; s.reset(0,0,0,i);
        int t=0;
        double peak=0,minimum=0,peakPitch=0,minPitch=0;
        while(s.u<100./3.6 && t++<1800){
            s.step({1},dt);
            peak=std::max(peak,s.ax);peakPitch=std::max(peakPitch,s.pitch);
        }
        double start=s.x;
        for(int j=0;j<1000 && s.u>0.;++j){
            s.step({0,1},dt);
            minimum=std::min(minimum,s.ax);minPitch=std::min(minPitch,s.pitch);
        }
        std::printf("%-30s %6.3f  %7.2f %8.2f %8.2f %11.2f %14.2f\n",
            Sim::name(i),t*dt,s.x-start,peak,minimum,peakPitch*deg,minPitch*deg);
        assert(t<1800 && t>=240 && s.u==0 && s.x-start>24 && s.x-start<60 && s.y==0);
        assert(peakPitch>0 && minPitch<0);
        ticks(s,{.6,0,.5,0,true},220);
        assert(s.u<-.5 && s.gear==-1 && s.yaw<0.);
        ticks(s,{.7},550);assert(s.u>5. && s.gear>0);
    }
    std::puts("\ninput    kph  max_deg   @.1s_deg   @.5s_deg  center_1s_deg   beta_deg   yaw_deg_s   ax_m/s2  ay_m/s2");
    for(int pad:{0,1}){
        double previous=1.;
        for(double kph:{30.,80.,140.}){
            Sim s=cruise(kph);
            Input in{.18,0,1,0,false,bool(pad)};
            ticks(s,in,12);
            double early=s.steer,limit=s.steerLimit;
            assert(early<previous && early>0.);previous=early;
            ticks(s,in,48);
            Sim center=s;ticks(center,{},120);
            std::printf("%-6s %5.0f %8.2f %10.2f %10.2f %14.3f %10.2f %10.2f %9.2f %8.2f\n",pad?"pad":"keys",kph,
                limit*deg,early*deg,s.steer*deg,center.steer*deg,s.beta*deg,s.r*deg,s.ax,s.ay);
            assert(std::abs(center.steer)<.015);
            assert(s.load[0]>s.load[1] && s.load[2]>s.load[3] && s.roll>0);
        }
    }
    Sim s=cruise(55);
    std::puts("\nsteady circle / lift / exit      kph   radius_m  beta_deg yaw_deg_s   ax_m/s2   ay_m/s2  front_load_N");
    auto print=[&](const char* label){
        std::printf("%-27s %8.2f %9.2f %9.3f %9.2f %9.2f %9.2f %11.2f\n",label,3.6*s.u,s.u/s.r,s.beta*deg,s.r*deg,s.ax,s.ay,s.load[0]+s.load[1]);
    };
    for(int k=0;k<1200;++k)s.step({std::clamp(.138+.35*(55./3.6-s.u),0.,1.),0,.37},dt);
    print("circle 10s");assert(s.ay>3 && s.ay<12 && std::abs(s.beta)<.2);
    double before=s.load[0]+s.load[1];
    ticks(s,{0,0,.44},90);print("lift turn .75s");assert(s.load[0]+s.load[1]>before && s.ax<0);
    ticks(s,{.88,0,.13},240);print("exit 2s");assert(s.ax>0 && s.u>55./3.6);
    s=cruise(70);
    double maxR=0,minR=0,peakBeta=0;
    for(int k=0;k<960;++k){
        s.step({.235,0,.54*std::sin(k*dt*3.14159265359)},dt);
        maxR=std::max(maxR,s.r);minR=std::min(minR,s.r);peakBeta=std::max(peakBeta,std::abs(s.beta));
    }
    std::printf("\nslalom 4x2s min/max yaw rate %.2f / %.2f deg/s, peak |beta| %.3f deg\n",minR*deg,maxR*deg,peakBeta*deg);
    assert(maxR>.2 && minR<-.2 && peakBeta<.30);
    s=playback(60);
    for(int fps:{24,30,60,90,120,144}){
        Sim test=playback(fps);
        double d=std::hypot(test.x-s.x,test.y-s.y);
        std::printf("fixed input tick replay %3d FPS simulator  x=%8.3f  y=%8.3f  delta=%.9f m\n",fps,test.x,test.y,d);
        assert(d<1e-8);
    }
    Sim free=cruise(80);
    ticks(free,{1.,0,.85,1.},60);
    for(double pressure:free.brakeNm)assert(pressure==0.);
    Sim dead=cruise(30);
    ticks(dead,{0,0,.078,0,false,true},23);assert(dead.steer==0);
    brakeCheck();
    antiLockBrakes();
    brakeCurveConsistency();
    directPedals();
    keyboardThrottle();
    gripEntry();
    tractionLaunch();
    tractionContinuity();
    tractionControl();
    tractionDirection();
    tractionHold();
    highSpeedTraction();
    lowSpeedTurnTraction();
    poweredBends();
    reverseSpin();
    cornerShifts();
    stabilityControl();
    donut();
    powerSlide();
    deepKeyRecovery();
    lowSpeedRecovery();
    smoothness();
    contactDamage();
    wheelDamage();
    engineDamage();
    tractionWheelBrake();
    std::puts("PASS");
}
