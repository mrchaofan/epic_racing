#pragma once
#include "DriveSim.h"
#include <algorithm>
#include <cmath>

namespace jd {
inline double cloudRamp(double x){
    x=std::clamp(x,0.,1.);
    return x*x*(3.-2.*x);
}
// Contact velocity in the wheel's own tangent frame. A spinning tyre can
// slide across the contact patch even when the car is stationary.
struct TyreEmission {
    double longitudinal, lateral, wheel, smoke, dust;
};
inline TyreEmission tyreEmission(const Sim& c,int i,bool loose) {
    const bool front=i<2;
    const double dx=c.setup.wheelbase*((front?1.:0.)-c.setup.frontWeight);
    const double dy=((i&1)?.5:-.5)*c.setup.track;
    const double rack=std::tan(c.steer);
    const double angle=front?std::atan2(c.setup.wheelbase*rack,c.setup.wheelbase-dy*rack):0.;
    const double u=c.u-c.r*dy,v=c.v+c.r*dx;
    const double along=u*std::cos(angle)+v*std::sin(angle);
    const double across=v*std::cos(angle)-u*std::sin(angle);
    const double belt=c.omega[i]*c.setup.radius;
    const double rub=std::abs(belt-along),scrub=std::abs(across);
    const double normal=c.load[i]/(c.setup.mass*2.4525);
    const double pressure=std::sqrt(std::clamp(normal,0.,1.32))*cloudRamp((normal-.05)/.21);
    const double speed=std::hypot(u,v);
    if(loose){
        const double rolling=.57*cloudRamp((speed-1.)/10.);
        const double digging=.85*cloudRamp((std::hypot(rub,scrub)-.85)/6.);
        return {along,across,belt,0.,std::min(1.,pressure*(rolling+digging))};
    }
    const double regular=std::hypot(along,1.5);
    // Require both substantial slip speed and loss of adhesion. Peak-grip
    // braking has appreciable relative speed at high road speeds.
    const double spin=cloudRamp((rub/regular-.149)/.24)*cloudRamp((rub-1.55)/6.8);
    const double drift=cloudRamp((std::atan2(scrub,regular)-.133)/.175)*cloudRamp((scrub-1.66)/4.7);
    const double transfer=std::max(spin,drift);
    return {along,across,belt,std::min(1.,transfer*pressure),0.};
}
}
