#include "KeyboardDrive.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
constexpr double dt=1./120.;

bool journey(int model,bool tc,double grade,double& fastestShift){
    jd::Sim car;
    car.reset(0.,0.,0.,model);
    car.absEnabled=true;
    car.tc.enabled=tc;
    car.grade=grade;
    jd::KeyboardDrive keys;
    // Approach at 43 km/h, hold S to 29 km/h backwards, then hold W.
    int changes=0;
    for(int leg=0;leg<3;++leg){
        const bool backing=leg==1;
        auto raw=jd::Input::keys(!backing);
        raw.brake=backing?1.:0.;
        for(int step=0;step<1200;++step){
            const double speed=std::hypot(car.u,car.v);
            const double brake=car.brake;
            const bool wasBacking=car.gear<0;
            keys.select(raw,backing);
            auto input=raw;
            keys.apply(input,car,dt);
            car.step(input,dt);
            if(car.brake*car.throttle!=0. || car.handbrake!=0.)return false;
            if(wasBacking && !backing && std::abs(car.brake-brake)>.26)return false;
            if(wasBacking!=(car.gear<0)){
                ++changes;
                fastestShift=std::max(fastestShift,speed);
                if(speed>.15 || car.brake!=0. || car.throttle>.07 || (car.gear<0)!=backing)return false;
            }
            if(backing?car.u< -8.:car.u>(leg==0?12.:8.))break;
            if(step==1199)return false;
        }
    }
    return changes==2;
}

// Sample physical keys once per render frame. The driver then reuses
// the mapped input across the fixed steps in that frame, including zero speed.
int rollingStop(int model,bool tc,bool abs,double grip,double grade,bool backing,
                int stepsPerFrame,double& fastestShift){
    jd::Sim car;
    car.reset(0.,0.,0.,model);
    car.tc.enabled=tc;
    car.absEnabled=abs;
    car.surfaceGrip=grip;
    car.grade=grade;
    car.gear=backing?-1:3;
    car.u=backing?-8.:100./3.6;
    for(auto& w:car.omega)w=car.u/car.setup.radius;
    jd::KeyboardDrive keys;
    jd::Input input;
    for(int i=0;i<1200;++i){
        if(i%stepsPerFrame==0){
            input=jd::Input::keys(backing);
            input.brake=backing?0.:1.;
            keys.select(input,!backing);
        }
        const double speed=std::hypot(car.u,car.v);
        keys.apply(input,car,dt);
        car.step(input,dt);
        if((car.gear<0)!=backing){
            fastestShift=std::max(fastestShift,speed);
            return speed<.01 && car.brake==0. && car.throttle>0.?i+1:-1;
        }
        if(car.throttle!=0.)return -1;
    }
    return -1;
}

// While backing up, overlap W with S, then release either key. Also
// exercise W with a partly depressed controller brake instead of S.
bool reverseOverlap(int model,int stepsPerFrame,bool keepS,double trigger){
    jd::Sim car;
    car.reset(0.,0.,0.,model);
    car.tc.enabled=car.absEnabled=true;
    car.gear=-1;
    car.u=-8.;
    for(auto& wheel:car.omega)wheel=car.u/car.setup.radius;
    jd::KeyboardDrive keys;
    jd::ThrottleInput gas;
    jd::Input input;
    for(int i=0;i<360;++i){
        const bool w=i>=10 && (i<20 || !keepS);
        const bool s=i<10 || (trigger==0. && (i<20 || keepS));
        if(i%stepsPerFrame==0){
            input=jd::Input::keys(w);
            input.brake=s?1.:trigger;
            input.reverse=w && s && car.gear<0; // Driver::Handle keeps the selected gear
            keys.select(input,s);
        }
        const double speed=std::hypot(car.u,car.v);
        keys.apply(input,car,dt);
        car.step(input,dt);
        if(s){
            if(car.gear>=0 || car.throttle!=gas.update(1.,true,false,dt) || car.brake!=double(w))return false;
            if(keepS && i==29)return true;
        }else if(car.gear<0){
            if(car.throttle!=0. || car.brake<trigger)return false;
            if(trigger==0. && speed>1. && car.brake!=1.)return false;
        }else{
            return speed<.01 && car.brake==trigger && car.throttle>0.;
        }
    }
    return false;
}

bool isolation(){
    jd::Sim car;
    car.reset(0.,0.,0.);
    jd::KeyboardDrive keys;
    // Zero longitudinal velocity during a slide and during a spin.
    for(int direction:{1,-1}){
        car.gear=direction;
        const bool s=direction>0;
        for(int step=0;step<120;++step){
            car.v=step<60?6.:0.;
            car.r=step<60?0.:.65;
            auto input=jd::Input::keys(!s);
            input.brake=s?1.:0.;
            keys.select(input,s);
            keys.apply(input,car,dt);
            if(input.reverse==s || input.brake<=0. || input.throttle>0.)return false;
        }
        jd::Input released;
        keys.select(released,false);
        keys.apply(released,car,dt);
        if(released.brake!=0. || released.throttle!=0.)return false;
    }
    for(auto raw:{jd::Input{.73,0.},jd::Input{0.,1.},jd::Input{.42,0.,0.,0.,true},
                  jd::Input{1.,1.,0.,0.,false,false,true}}){
        auto input=raw;
        keys.select(input,input.keyboardThrottle);
        keys.apply(input,car,dt);
        if(input.brake!=raw.brake || input.throttle!=raw.throttle || input.reverse!=raw.reverse)return false;
    }
    return true;
}
}

int main(){
    if(!isolation())return 1;
    for(int model=0;model<jd::Sim::count();++model)for(int steps:{1,2,5}){
        if(!reverseOverlap(model,steps,true,0.) || !reverseOverlap(model,steps,false,0.) ||
           !reverseOverlap(model,steps,false,.07)){
            std::printf("FAIL reverse pedal overlap %s steps/frame %d\n",jd::Sim::name(model),steps);
            return 1;
        }
    }
    std::puts("PASS reverse W+S pedal continuity, either key released, W with LT across the stop at 24/60/120 FPS");
    double fastestShift=0.;
    for(int model=0;model<jd::Sim::count();++model)for(bool tc:{false,true})for(double grade:{-.08,0.,.08}){
        if(!journey(model,tc,grade,fastestShift)){
            std::printf("FAIL %s TC %d grade %+.2f\n",jd::Sim::name(model),int(tc),grade);
            return 1;
        }
    }
    std::printf("PASS %d W/S/W runs, highest gear reversal speed %.4f m/s\n",jd::Sim::count()*6,fastestShift);
    int runs=0;
    for(int model=0;model<jd::Sim::count();++model)for(bool tc:{false,true})for(bool abs:{false,true})
        for(double grip:{.64,1.})for(double grade:{-.08,0.,.08})for(bool backing:{false,true}){
            int reference=0;
            for(int steps:{1,2,5}){
                const int ticks=rollingStop(model,tc,abs,grip,grade,backing,steps,fastestShift);
                if(ticks<0 || (reference && ticks!=reference)){
                    std::printf("FAIL %s TC %d ABS %d grip %.2f grade %+.2f R %d steps/frame %d, shift tick %d vs %d\n",
                        jd::Sim::name(model),int(tc),int(abs),grip,grade,int(backing),steps,ticks,reference);
                    return 1;
                }
                reference=ticks;
                ++runs;
            }
        }
    std::printf("PASS %d rolling stops from +100/-28.8 km/h, TC and ABS on/off, grip .64/1, grades -8/0/+8%%, identical shift ticks at 24/60/120 FPS, highest reversal speed %.5f m/s\n",runs,fastestShift);
}
