#include "Driver.h"

void AJDDriver::AdvanceStepRide(jd::Node old,double yaw,double dt){
    if(Street.westDeck){
        StepCar=-1;
        StepSuspension={};
        return;
    }
    if(StepCar!=Car.car || jd::dist(old,StepPosition)>.01 || std::abs(jd::wrap(yaw-StepYaw))>.01){
        StepSuspension.place(Car.setup,jd::wheelSteps(Car.setup,old,yaw));
        StepCar=Car.car;
    }
    StepPosition={Car.x,Car.y};
    StepYaw=Car.yaw;
    const auto support=jd::wheelSteps(Car.setup,StepPosition,StepYaw);
    const double health=Car.damage.health;
    const double work=StepSuspension.advance(Car,support,dt);
    if(work>0.){
        // Work at the loaded tyre patches raises the car and damps the
        // compression. Nothing sends a rigid wall impulse into the bumper.
        const double energy=.5*Car.setup.mass*(Car.u*Car.u+Car.v*Car.v);
        if(energy>0.){
            const double remaining=std::sqrt(FMath::Max(0.,1.-work/energy));
            Car.u*=remaining;
            Car.v*=remaining;
        }
    }
    if(health-Car.damage.health>.035*jd::Damage::impactScale(jd::Damage::Owner::Player))
        DamageNotice=2.5;
}
