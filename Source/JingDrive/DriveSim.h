#pragma once
#include "Damage.h"
#include "SteeringInput.h"
#include "ThrottleInput.h"
#include "TractionControl.h"
// Portable SI model. +X forward, +Y right, clockwise yaw in plan. FL,FR,RL,RR.
namespace jd {
struct Input {
    double throttle=0, brake=0, steer=0, handbrake=0;
    bool reverse=false, gamepad=false; // gamepad denotes steering only
    bool keyboardThrottle=false;
    static Input keys(bool gas,double steer=0.){
        return {gas?1.:0.,0.,steer,0.,false,false,true};
    }
};

// Physical controls at the vehicle boundary. Rack is a road-wheel angle
// in radians. No device, turn direction or road information is needed.
struct Controls {
    double throttle=0, brake=0, rack=0, handbrake=0;
    bool reverse=false;
};

struct Chassis {
    const char* label;
    double mass, wheelbase, track, radius, cgHeight, frontWeight, frontDrive, yawK;
    double peakTorque, torqueRPM, powerKW, powerRPM, redline, spool;
    double finalDrive, gears[10];
    int gearCount;
    double diff, mu, spring, damper, antiRoll, frontRoll, brakeBias, dragArea, downArea;
    double maxSteer=steering::driftLock;
};

struct Sim {
    Damage damage;
    SteeringInput::Keys steeringKeys;
    ThrottleInput gasKey;
    TractionControl tc;
    bool escEnabled=false;
    double escBrakeNm[4]{},tcBrakeNm[4]{};
    bool absEnabled=false;
    double absReleaseNm[4]{};
    double x=0, y=0, yaw=0, u=0, v=0, r=0;
    double rpm=900, steer=0, beta=0, frontSlip=0, rearSlip=0, pitch=0, roll=0;
    double load[4]{}, slip[4]{}, spin[4]{}, omega[4]{}, angle[4]{}, travel[4]{};
    double lateralN[4]{}, frictionN[4]{}, treadAngle[4]{};
    double shaftNm=0.,handbrake=0.,masterTravel=0.,rearClutch=1.;
    double brakeNm[4]{}, driveNm[4]{}, tireN[4]{};
    int gear=1, car=0;
    double surfaceGrip=1, grade=0, throttle=0, brake=0, steerLimit=0;
    double ax=0, ay=0, pitchRate=0, rollRate=0, boost=0, shift=0;
    static int count();
    static const Chassis& spec(int index);
    static const char* name(int index) {return spec(index).label;}
    static double wheelbase(int index) {return spec(index).wheelbase;}
    static double track(int index) {return spec(index).track;}
    static double radius(int index) {return spec(index).radius;}
    Chassis setup=spec(0);
    void reset(double px,double py,double heading,int index=0);
    void step(Input in,double dt);
    void stepControls(Controls in,double dt);
};
}
