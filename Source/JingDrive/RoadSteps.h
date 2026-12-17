#pragma once

#include "DriveSim.h"
#include "Roads.h"
#include <array>

namespace jd {
// Dimensions in metres. The tyre rolls over the outside edge of the same
// top faces used by the pavement, kerb stones and rubber wheel stops.
struct RoadStep {
    double x,y,width,depth,top;
    double support(Node centre,double radius) const;
};

inline constexpr double kerbHeight=.14,kerbWidth=.23,stopHeight=.136;
std::array<RoadStep,5> pavementSteps(const Block& plot);
RoadStep artPavement(int column,int row);
RoadStep parkingStop(Node court,int side,int row);
double stepSupport(Node centre,double radius=0.);

using WheelSteps=std::array<double,4>;
WheelSteps wheelSteps(const Chassis& spec,Node centre,double yaw);

struct StepRide {
    double heave=0.,pitch=0.,roll=0.;
};
StepRide stepPose(const Chassis& spec,const WheelSteps& wheels);

struct StepSuspension {
    StepRide body{},rate{};
    WheelSteps wheels{};
    void place(const Chassis& spec,const WheelSteps& support);
    // Returns work taken from horizontal motion by the rising contact patches.
    double advance(Sim& car,const WheelSteps& support,double dt);
};
}
