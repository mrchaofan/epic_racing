#pragma once
#include "DriveSim.h"

namespace jd {
// Translate a single held direction key at the fixed input rate. The
// gearbox is the latch. Neither a spin nor rollback changes the request.
struct KeyboardDrive {
    int direction=0;
    double braking=0.,settled=0.;
    ThrottleInput reverseGas;

    void select(const Input& raw,bool brakeKey){
        const bool forward=raw.keyboardThrottle && raw.throttle>.5 && raw.brake==0.;
        const bool backward=brakeKey && raw.brake>.5 && raw.throttle==0.;
        const int next=raw.reverse?0:int(forward)-int(backward);
        if(next!=direction){*this={};direction=next;}
    }

    void apply(Input& input,const Sim& car,double dt){
        if(!direction)return;
        const bool reverse=direction<0;
        if(reverse!=(car.gear<0)){
            // Body speed and yaw must both settle. A little hysteresis
            // permits a pressure release on a grade without cycling.
            const double speed=std::hypot(car.u,car.v);
            const bool rolling=speed>.06 || std::abs(car.r)>.08;
            if(speed>.15 || std::abs(car.r)>.16)settled=0.;
            if(!rolling || settled>0.)settled+=dt;
            if((rolling || braking>0.) && settled<.075){
                braking+=dt;
                // S is a direct service brake. W in R progressively
                // depresses the same pedal. Ease off once stationary.
                const double pressure=reverse?1.:SteeringInput::blend(braking/.10);
                input.brake=pressure*(1.-SteeringInput::blend((settled-.025)/.05));
                input.throttle=0.;
                input.reverse=car.gear<0;
                input.keyboardThrottle=false;
                return;
            }
        }
        input.brake=0.;
        input.reverse=reverse;
        input.keyboardThrottle=!reverse;
        input.throttle=reverse?reverseGas.update(1.,true,false,dt):1.;
    }
};
}
