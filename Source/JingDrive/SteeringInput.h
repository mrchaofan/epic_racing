#pragma once
#include <algorithm>
#include <cmath>

namespace jd {
// Driver-side input shaping. All angles are in radians, +Y is right.
struct SteeringInput {
    struct Request {
        double rack,limit;
    };
    static Request sample(double longitudinalSpeed,double lateralSpeed,double frontLateralSpeed,
                          double stick,bool gamepad) {
        stick=std::clamp(stick,-1.,1.);
        if(gamepad){
            const double z=std::max(0.,(std::abs(stick)-.085)/.915);
            stick=std::copysign(z*(.46+.54*z),stick);
        }
        constexpr double maxRack=.584;
        const double speedSquared=longitudinalSpeed*longitudinalSpeed+lateralSpeed*lateralSpeed;
        const double roadBudget=.011+.573/(1.+speedSquared*(.0125+.000004*speedSquared));
        const double forward=std::hypot(longitudinalSpeed,1.5);
        const double travelAngle=std::atan2(frontLateralSpeed,forward)*longitudinalSpeed/forward;
        // Give the driver's countersteer enough travel to steer through the
        // front axle's direction of motion. The stick always sets the sign.
        const double extra=stick==0.?0.:std::max(0.,std::copysign(1.,stick)*travelAngle);
        const double limit=std::min(maxRack,roadBudget+extra);
        return {stick*limit,limit};
    }
};
}
