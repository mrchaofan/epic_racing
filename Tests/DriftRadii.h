#pragma once
#include "KeyCircleReplay.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>

// Score fixed centres, never instantaneous yaw or a circle fitted to the
// result. The test sends binary controls through the normal input layer.
inline bool driftRadii(){
    struct Rhythm {
        double metres,cx,cy;
        int neutral,opposite,steerPeriod,gas,gasPeriod;
    };
    constexpr Rhythm power[]={
        {17.5,23.44,26.84,72, 8, 86, 7,26},
        {20.7,20.95,23.86,96,13,131, 8,28},
        {26.5,16.49,25.72,96,25,180,24,36}
    };
    constexpr Rhythm handbrake[]={
        {16.2,-19.27,14.24,0, 8, 84, 8,28},
        {22.4,-18.31,11.67,0,12,120, 8,28},
        {26.4,-21.46,11.34,0,25,180,24,36}
    };
    struct Bounds {
        double low=1.e9,high=-1.e9;
        void add(double x){low=std::min(low,x);high=std::max(high,x);}
    };
    constexpr int hz=120;
    constexpr double revolution=2.*std::numbers::pi;
    bool passed=true;
    for(bool tc:{false,true}){
        std::puts(tc ?
            "TC on. Branch from the same moving 24 m drift at 15 s, no more handbrake. Score 10-40 s after changing inputs." :
            "TC off. W for 301 ticks, W + turn for 36, W alone for N. No handbrake. Score 4-94 s after turn-in.");
        std::puts("E46 keyboard, ABS on, ESC off. Opposite key at start of period, W at end, 120 Hz.");
        std::puts("dir  N  steer  gas     laps   radius m   speed km/h   pedal %     sideslip deg   rear slip %");
        for(double side:{1.,-1.}){
            jd::KeyCircleReplay run;
            run.side=side;
            jd::Sim start;
            start.reset(tc?run.start().x:0.,tc?run.start().y:0.,0.);
            start.tc.enabled=tc;
            start.absEnabled=true;
            if(tc){
                while(run.steps<15*hz){
                    const auto input=run.input();
                    start.step(input,1./hz);
                    run.observe(start,input);
                }
                passed&=run.valid && run.laps>1. && -side*start.beta>.25;
            }else{
                for(int i=0;i<301+36;++i)
                    start.step(jd::Input::keys(true,i<301?0.:side),1./hz);
            }
            // Exit from the same slide using only lift and one 150 ms
            // countersteer tap. No throttle, brakes or further corrections.
            if(tc){
                auto exitCar=start;
                for(int i=0;i<2*hz;++i)
                    exitCar.step(jd::Input::keys(false,i<18?-side:0.),1./hz);
                passed&=exitCar.u>0. && exitCar.throttle==0. && exitCar.tc.reduction==0. &&
                        std::abs(exitCar.beta)<.01 && std::abs(exitCar.r)<.02;
            }
            for(const auto& p:(tc?handbrake:power)){
                jd::Sim car=start;
                const double cx=p.cx+(tc?start.x:0.),cy=side*p.cy+(tc?start.y:0.);
                const int begin=tc?10*hz:4*hz-36;
                const int duration=tc?30*hz:90*hz;
                Bounds distance,speed,pedal,slide,rear;
                double previous=0.,laps=0.;
                bool valid=true;
                for(int step=0;step<begin+duration;++step){
                    const int tick=step-p.neutral;
                    const bool gas=tick<0 || tick%p.gasPeriod>=p.gasPeriod-p.gas;
                    const bool opposite=tick>=0 && tick%p.steerPeriod<p.opposite;
                    const double key=opposite?-side:0.;
                    car.step(jd::Input::keys(gas,key),1./hz);
                    valid&=car.brake==0. && car.handbrake==0. && car.tc.enabled==tc &&
                           (tc || car.tc.reduction==0.) && (key==0.?car.steer==0.:key*car.steer>0.);
                    const double x=car.x-cx,y=side*(car.y-cy);
                    const double angle=std::atan2(y,x);
                    const double arc=std::remainder(angle-previous,revolution);
                    previous=angle;
                    // The drift must also survive the transition itself.
                    const double beta=-side*car.beta*360./revolution;
                    const double slip=50.*(car.slip[2]+car.slip[3]);
                    if(tc || step>=begin)
                        valid&=car.u>0. && side*car.r>0. && beta>10. && beta<28. && slip>12.;
                    if(step<begin)continue;
                    valid&=arc>0.;
                    laps+=arc/revolution;
                    distance.add(std::hypot(x,y));
                    speed.add(3.6*std::hypot(car.u,car.v));
                    pedal.add(100.*car.throttle);
                    slide.add(beta);
                    rear.add(slip);
                }
                valid&=laps>=(tc?2.:8.) && distance.low>p.metres-.6 && distance.high<p.metres+.6 &&
                       pedal.low>0. && pedal.high-pedal.low>20. && slide.high<(tc?28.:22.);
                std::printf("%-3s %2d %2d/%3d %2d/%2d %6.3f  %5.2f-%5.2f  %5.2f-%5.2f  %5.1f-%5.1f  %5.2f-%5.2f  %5.2f-%5.2f %s\n",
                    side>0.?"CW":"CCW",p.neutral,p.opposite,p.steerPeriod,p.gas,p.gasPeriod,laps,
                    distance.low,distance.high,speed.low,speed.high,pedal.low,pedal.high,
                    slide.low,slide.high,rear.low,rear.high,valid?"PASS":"FAIL");
                passed&=valid;
            }
        }
    }
    return passed;
}
