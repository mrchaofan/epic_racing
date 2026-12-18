#pragma once
#include <algorithm>
#include <cmath>

namespace jd::steering {
constexpr double roadLock=.584;
constexpr double parallelLock=50.*3.141592653589793/180.;
constexpr double driftLock=52.5*3.141592653589793/180.;

// Drift knuckles retain Ackermann at normal lock. Towards the stops the
// wheels approach parallel, keeping the inside tyre clear of the liner.
// The same linkage drives wheel forces, rendered hubs and tyre traces.
inline double wheelAngle(double rack,double wheelbase,double lateralOffset){
    const double t=std::clamp((std::abs(rack)-roadLock)/(parallelLock-roadLock),0.,1.);
    const double ackermann=1.-t*t*(3.-2.*t);
    const double tangent=std::tan(rack);
    return std::atan2(wheelbase*tangent,wheelbase-lateralOffset*tangent*ackermann);
}
}
