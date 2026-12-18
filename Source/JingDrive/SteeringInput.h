#pragma once
#include "SteeringGeometry.h"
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
    // Give a sliding rear axle a finer response than a normal turn-in.
    // Powered wheelspin lowers the lateral slip needed to open this range.
    static double rearSlide(double rearAngle,double rearSpin){
        const double lateral=std::abs(rearAngle);
        return std::lerp(blend((lateral-.065)/.065),blend((lateral-.018)/.04),
                         blend((std::abs(rearSpin)-.02)/.06));
    }

    static constexpr double stickDeadZone=.085;
    struct Keys {
        int last=0;
        double held=0.,slideAtPress=0.;
        bool wasGamepad=false;
        double update(double steer,bool gamepad,double dt,double slide=0.){
            if(std::abs(steer)<=(gamepad?stickDeadZone:0.)){*this={};return 0.;}
            const int side=steer>0.?1:-1;
            // Sample once per key press or stick deflection. A held
            // turn-in must not shrink as it starts the drift.
            if(side!=last || gamepad!=wasGamepad){
                slideAtPress=slide;
                held=0.;
            }
            held+=dt;
            last=side;
            wasGamepad=gamepad;
            return gamepad?0.:1.-blend((held-.16)/.06);
        }
        double correction()const{return slideAtPress*(1.-blend((held-.16)/.18));}
    };
    static Request sample(double longitudinalSpeed,double lateralSpeed,double frontLateralSpeed,
                          double stick,bool gamepad,double tap=0.,double maxLock=steering::driftLock,
                          double correction=0.) {
        stick=std::clamp(stick,-1.,1.);
        const double axis=std::abs(stick);
        const double small=gamepad?1.-blend((axis-.35)/.25):tap;
        if(gamepad){
            const double z=positive((axis-stickDeadZone)/(1.-stickDeadZone),.012);
            stick=std::copysign(z*(.46+.54*z),stick);
        }
        const double speedSquared=longitudinalSpeed*longitudinalSpeed+lateralSpeed*lateralSpeed;
        const double roadBudget=.011+.573/(1.+speedSquared*(.0125+.000004*speedSquared));
        const double forward=std::hypot(longitudinalSpeed,1.5);
        const double frontAngle=std::atan2(frontLateralSpeed,forward);
        const double travelAngle=frontAngle*longitudinalSpeed/forward;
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
        // At motorway speeds the geometric steering angle alone is tiny.
        // A loaded tyre also needs a slip angle to generate lateral force.
        // Reserve that travel for sustained input, leaving short taps alone.
        const double sweep=blend((speedSquared-21.*21.)/(39.*39.-21.*21.));
        const double base=roadBudget*(1.-(.24+(gamepad?.10:.41)*highway)*trim+turn)
            +.032*sweep*(1.-small)*(1.-slide);
        const double reach=slip*blend(slip/.06);
        const double moving=blend((longitudinalSpeed*longitudinalSpeed-6.*6.)/(10.5*10.5-6.*6.));
        // Sliding sideways can bring longitudinal speed almost to zero
        // without slowing the car. Open the low-speed envelope again
        // between 23.5 and 31 degrees of body slip. Use ground speed for
        // this gate so a walking-pace turn keeps its original response.
        const double bodyAngle=std::abs(std::atan2(lateralSpeed,forward));
        const double rolling=blend((speedSquared-5.25*5.25)/(6.5*6.5-5.25*5.25));
        const double severe=blend((bodyAngle-.41)/.13)*rolling;
        const double lowSpeed=std::lerp(base,steering::roadLock,severe);
        const double rotation=frontLateralSpeed-lateralSpeed;
        // Phase out the tight-circle tap reduction around 55-63 km/h.
        // Use the front axle's velocity relative to the centre of mass
        // to give a fast rotation more steering travel on both sides.
        const double roadSpeed=blend((speedSquared-15.25*15.25)/(17.5*17.5-15.25*15.25));
        const double rapid=blend((std::abs(rotation)-1.)/.55);
        const double extra=roadSpeed*blend((slip-.10)/.075);
        const double speedGain=blend((speedSquared-23.*23.)/(29.*29.-23.*23.));
        const double effort=gamepad?blend((axis-.70)/.20):1.;
        const double margin=.018*slide+.040*extra*rapid*std::lerp(effort,1.,speedGain);
        const double ordinary=std::lerp(lowSpeed,std::hypot(base,reach)+margin,moving);
        // At large sideslip the front axle can travel beyond road lock
        // while the tyres are still unloading. Open both sides of the
        // rack from 28 to 40 degrees, including when almost broadside.
        // The driver still chooses the direction and when to release.
        const double depth=blend((bodyAngle-.49)/.20)*rolling;
        const double reserve=positive(std::abs(frontAngle),.01)+.08+.016*rapid;
        const double desired=ordinary+depth*positive(reserve-ordinary,.02);
        const double cap=std::lerp(steering::roadLock,maxLock,depth);
        const double limit=desired<=cap-.01?desired:cap-positive(cap-desired,.01);
        // Sample the absolute travel angle slightly behind the centre of
        // mass. The response is symmetric, including direct reversals.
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
            // Bring upper stick travel closer to the front axle's heading.
            // At speed progressively retain this range further into the
            // middle of the stick. Preserve neutral and both full locks.
            const double threshold=std::lerp(.75,.38,std::lerp(speedGain,1.,rapid));
            const double pull=std::lerp(extra*blend((axis-threshold)/(.88-threshold)),1.,depth);
            stick+=std::lerp(gain,.97,pull)*stick*(1.-std::abs(stick));
            stick+=.6*depth*stick*(1.-std::abs(stick));
        }else{
            // A brief key press used to spend the whole slide at full
            // lock. Give short presses a usable range in tight bends.
            // A held key, fast yaw or severe slide restores full travel.
            const double cornerSpeed=blend((speedSquared-8.*8.)/(12.*12.-8.*8.))*
                (1.-roadSpeed);
            const double settled=1.-blend((std::abs(rotation)-.20)/.95);
            const double reduction=.41-.18*std::tanh(14.*(bodySlip-.38));
            stick*=1.-tap*slide*cornerSpeed*settled*reduction*(1.-severe);
        }
        // A short reversal across a shallow drift can saturate the front
        // tyres before the driver can release. Retain the sign, zero and
        // full sustained travel. A tight donut needs more body slip for
        // the same turn radius, so extend the fine range at lower speeds.
        const double crawl=1.-blend((speedSquared-7.*7.)/(11.*11.-7.*7.));
        const double shallow=1.-blend((bodySlip-.11-.16*crawl)/(.08+.07*crawl));
        const double local=blend((speedSquared-1.5*1.5)/(4.*4.-1.5*1.5))*
            (1.-blend((speedSquared-16.5*16.5)/(19.*19.-16.5*16.5)));
        const double trimAmount=gamepad?.79*(1.-blend((axis-.72)/.28)):.90;
        stick*=1.-trimAmount*correction*shallow*local;
        return {stick*limit,limit};
    }
};
}
