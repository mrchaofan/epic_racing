#pragma once
#include "DriveSim.h"
#include "Roads.h"
#include <algorithm>
#include <cmath>

namespace jd {
// QA driver for the painted 54 m outer circle. Starts at the north point
// facing east. It can only move a virtual stick and trigger. The sim still
// owns the tyres, shifting, torque, yaw, speed and position at every step.
struct PowerCircleReplay {
    static constexpr double radius=54.,turn=6.283185307179586;
    static constexpr int period=10; // 12 Hz observations, 120 Hz physics
    double time=0.,laps=0.,maxError=0.,minSlide=180.,maxSlide=0.;
    double minSpeed=1000.,maxSpeed=0.,minRearSlip=1000.,maxRearSlip=0.;
    double minPedal=1.,maxPedal=0.;
    int steps=0;
    bool valid=true;
    Input input(const Sim& car,bool drift){
        if(steps%period)return held;
        const double x=car.x-driftPad.x,y=car.y-driftPad.y;
        const double speed=std::hypot(car.u,car.v);
        const double error=std::hypot(x,y)-radius;
        const double heading=std::remainder(car.yaw+car.beta-std::atan2(x,-y),turn);
        const double slide=-car.beta;
        // Accelerate at partial throttle on the line until third engages.
        const double cap=car.gear==1?.29:car.gear==2?.5:.65;
        double pedal=std::clamp(.18+((drift?22.1:20.)-speed)*.29,0.,cap);
        double rack=.0515+.000045*speed*speed-.46*heading+.022*error;
        if(drift && speed>21.2 && car.gear==3 && car.shift==0.)powerOn=true;
        if(powerOn){
            // Break rear grip with throttle alone, then catch the slide.
            // At 80 km/h the tangent rotates at ~0.41 rad/s. Balance
            // yaw with opposite lock, line and speed with the accelerator.
            if(slide>.14)catching=true;
            if(!catching){
                pedal=.82;
                rack=.085;
            }else{
                rack=.0985-slide+.30*(.26-slide)+.14*(.408-car.r)-.002*error-.10*heading;
                pedal=std::clamp(.47+.11*(22.1-speed)-.04*error+2.*heading,0.,1.);
            }
        }
        const double lateral=car.v+car.r*car.setup.wheelbase*(1.-car.setup.frontWeight);
        const double sign=std::copysign(1.,rack);
        double lo=0.,hi=1.;
        for(int i=0;i<16;++i){
            const double mid=.5*(lo+hi);
            const double cmd=SteeringInput::sample(car.u,car.v,lateral,sign*mid,true).rack;
            if(std::abs(cmd)<std::abs(rack))lo=mid;else hi=mid;
        }
        // Bounds on this test driver's thumb and finger movement only.
        constexpr double sample=period/120.;
        held={std::clamp(pedal,held.throttle-8.*sample,held.throttle+8.*sample),0.,
              std::clamp(sign*.5*(lo+hi),held.steer-10.*sample,held.steer+10.*sample),
              0.,false,true};
        return held;
    }

    void observe(const Sim& car,bool drift){
        time=++steps/120.;
        const double x=car.x-driftPad.x,y=car.y-driftPad.y;
        const double error=std::abs(std::hypot(x,y)-radius);
        maxError=std::max(maxError,error);
        valid&=std::isfinite(error) && car.brake==0. && car.handbrake==0. &&
            !car.escEnabled && (!drift || !car.tc.enabled) && car.damage.health==100.;
        const double azimuth=std::atan2(x,-y);
        // Score two consecutive revolutions after the run-up. Accumulate
        // the car's polar angle, never its yaw (spinning in place fails).
        if(time>12.){
            const double arc=std::remainder(azimuth-previous,turn);
            const double slide=std::abs(car.beta)*360./turn;
            const double rear=.5*(car.slip[2]+car.slip[3]);
            const double speed=3.6*std::hypot(car.u,car.v);
            laps+=arc/turn;
            minSlide=std::min(minSlide,slide);maxSlide=std::max(maxSlide,slide);
            minSpeed=std::min(minSpeed,speed);maxSpeed=std::max(maxSpeed,speed);
            minRearSlip=std::min(minRearSlip,rear);maxRearSlip=std::max(maxRearSlip,rear);
            minPedal=std::min(minPedal,car.throttle);maxPedal=std::max(maxPedal,car.throttle);
            valid&=arc>0. && car.u>0. && car.r>0. && car.throttle>0. && car.shaftNm>0.;
            if(drift)valid&=car.steer<0. && car.beta<0. && rear>.07;
            else valid&=car.steer>0. && std::abs(rear)<.05;
        }
        previous=azimuth;
    }
    bool passed(bool drift) const{
        return valid && laps>=2. && minSpeed>65. && maxError<3. &&
            (drift ? minSlide>=10. && maxSlide<22. : maxSlide<3.);
    }
private:
    bool powerOn=false,catching=false;
    double previous=0.;
    Input held{};
};
}
