#pragma once
#include <algorithm>
#include <cmath>

namespace jd {
// Driver-side input shaping. All angles are in radians, +Y is right.
struct SteeringInput {
    struct Request {
        double rack,limit;
    };
    static double blend(double x){
        x=std::clamp(x,0.,1.);
        return x*x*(3.-2.*x);
    }
    // C1 at both ends of a narrow shoulder, linear beyond it.
    static double positive(double x,double width){
        const double t=std::clamp(x/width,0.,1.);
        return x*t*(2.-t);
    }
    // A key has no analog travel. Treat the start of each press equally,
    // including a direct change of direction without a neutral frame.
    // Only measure the hold time. The current key always sets the sign.
    struct Keys {
        int last=0;
        double held=0.;
        double update(double steer,bool gamepad,double dt){
            if(gamepad || steer==0.){*this={};return 0.;}
            const int side=steer>0.?1:-1;
            held=side==last?held+dt:dt;
            last=side;
            return 1.-blend((held-.16)/.06);
        }
    };
    static Request sample(double longitudinalSpeed,double lateralSpeed,double frontLateralSpeed,
                          double stick,bool gamepad,double tap=0.) {
        stick=std::clamp(stick,-1.,1.);
        const double small=gamepad?1.-blend((std::abs(stick)-.35)/.25):tap;
        if(gamepad){
            const double z=positive((std::abs(stick)-.085)/.915,.012);
            stick=std::copysign(z*(.46+.54*z),stick);
        }
        constexpr double maxRack=.584;
        const double speedSquared=longitudinalSpeed*longitudinalSpeed+lateralSpeed*lateralSpeed;
        const double roadBudget=.011+.573/(1.+speedSquared*(.0125+.000004*speedSquared));
        const double forward=std::hypot(longitudinalSpeed,1.5);
        const double travelAngle=std::atan2(frontLateralSpeed,forward)*longitudinalSpeed/forward;
        // The range is identical left and right. Never add an angle in
        // the direction of travel. A slide opens up the rack progressively
        // so the driver can still reach and cross the front axle's heading.
        const double slip=std::abs(travelAngle);
        const double fast=blend((speedSquared-20.*20.)/(27.*27.-20.*20.));
        const double slide=blend((slip-.05)/.06);
        const double trim=small*fast*(1.-slide);
        // Give a held key or a deliberate stick movement more travel at
        // cornering speeds. Leave quick taps and small corrections alone.
        const double turnSpeed=blend((speedSquared-16.*16.)/(24.*24.-16.*16.))*
            (1.-blend((speedSquared-35.*35.)/(48.*48.-35.*35.)));
        const double turn=.25*turnSpeed*(1.-small)*(1.-slide);
        const double highway=blend((speedSquared-28.*28.)/(43.*43.-28.*28.));
        const double base=roadBudget*(1.-(.24+(gamepad?.10:.41)*highway)*trim+turn);
        const double reach=slip*blend(slip/.06);
        const double moving=blend((longitudinalSpeed*longitudinalSpeed-6.*6.)/(10.5*10.5-6.*6.));
        const double desired=std::lerp(base,std::hypot(base,reach)+.018*slide,moving);
        const double limit=desired<=maxRack-.01?desired:maxRack-positive(maxRack-desired,.01);
        // Sample the absolute travel angle slightly behind the centre of
        // mass. The response is symmetric, including direct reversals.
        const double rotation=frontLateralSpeed-lateralSpeed;
        const double bodySlip=std::abs(std::atan2(lateralSpeed-.45*rotation,forward));
        if(gamepad){
            // A fixed fraction of the front-axle envelope alone leaves
            // the tyres progressively more crossed as sideslip builds.
            const double active=moving*blend((bodySlip-.07)/.12)*
                (1.-blend((speedSquared-25.*25.)/(35.*35.-25.*25.)));
            // Tight, slower turns accept more slip before the response
            // becomes more direct. Both shoulders meet at slope 12.6.
            const double centre=std::lerp(.38,.25,blend((speedSquared-15.*15.)/(21.*21.-15.*15.)));
            const double span=bodySlip<centre?.48:.90;
            const double gain=active*span*std::tanh(12.6*(bodySlip-centre)/span);
            // Odd and strictly increasing for |gain| < 1. Preserve both
            // full locks and neutral. The driver alone supplies the sign.
            stick+=gain*stick*(1.-std::abs(stick));
        }else{
            // A brief key press used to spend the whole slide at full
            // lock. Give short presses a usable range in tight bends.
            // A held key or fast yaw restores full steering authority.
            const double cornerSpeed=blend((speedSquared-8.*8.)/(12.*12.-8.*8.))*
                (1.-blend((speedSquared-16.*16.)/(22.*22.-16.*16.)));
            const double settled=1.-blend((std::abs(rotation)-.20)/.95);
            const double reduction=.41-.18*std::tanh(14.*(bodySlip-.38));
            stick*=1.-tap*slide*cornerSpeed*settled*reduction;
        }
        return {stick*limit,limit};
    }
};
}
