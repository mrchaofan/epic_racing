#pragma once
#include "DriveSim.h"
#include <algorithm>
#include <cmath>

namespace jd {
struct StabilityControl {
    struct Request {
        double moment=0.; // N·m about the vertical axis, positive to the right.
        bool front=false;
    };

    static Request plan(const Sim& car,double gravity) {
        const double speed=std::abs(car.u);
        if(!car.escEnabled || speed<=3.)return {};

        const auto smooth=[](double x){
            x=std::clamp(x,0.,1.);
            return x*x*(3.-2.*x);
        };
        const auto& chassis=car.setup;
        const double surface=std::clamp(car.surfaceGrip,.12,1.6);
        const double yawLimit=.91*gravity*chassis.mu*surface/speed;
        const double reference=std::clamp(car.u*std::tan(car.steer)/chassis.wheelbase,-yawLimit,yawLimit);
        const double yawError=reference-car.r;
        // The body heading must turn toward travel to reduce sideslip. The
        // required sign is reversed when the car is travelling backwards.
        const double travelBeta=std::atan2(car.v,speed)*std::copysign(1.,car.u);
        const double slideError=yawError+.95*travelBeta*smooth((std::abs(travelBeta)-.12)/.22);
        const bool oversteer=slideError*car.r<0. && (yawError*car.r<0. || travelBeta*car.r<0.);
        const double departure=oversteer ? std::max(std::abs(car.rearSlip),std::abs(travelBeta))-.075
            : std::abs(car.frontSlip)-std::max(.09,std::abs(car.rearSlip)+.025);
        const double slipGate=smooth(departure/(oversteer?.13:.09));
        const double error=oversteer?slideError:yawError;
        const double rateError=std::copysign(std::max(0.,std::abs(error)-(oversteer?.08:.12)),error);
        const double inertia=chassis.mass*chassis.yawK*chassis.yawK;
        return {inertia*std::clamp(4.*rateError,-3.,3.)*slipGate*smooth((speed-3.)/4.),oversteer};
    }
};
}
