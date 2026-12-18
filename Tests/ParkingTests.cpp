#include "DriveSim.h"
#include <cassert>
#include <cmath>
#include <cstdio>

namespace {
jd::Sim park(double grade,double grip,double lever,double speed=0.){
    jd::Sim car;
    car.reset(0.,0.,0.);
    car.grade=grade;
    car.surfaceGrip=grip;
    car.u=speed;
    for(double& w:car.omega)w=speed/car.setup.radius;
    for(int i=0;i<360;++i){
        car.stepControls({0.,0.,0.,lever},1./120.);
        for(int j:{2,3})assert(std::abs(car.tireN[j])<=car.frictionN[j]+.1);
    }
    return car;
}
}

int main(){
    for(double sign:{-1.,1.}){
        for(double speed:{0.,-2.}){
            const auto car=park(sign*.08,1.,1.,sign*speed);
            assert(car.u==0. && car.tireN[0]==0. && car.tireN[1]==0.);
            assert(std::abs(car.tireN[2]+car.tireN[3]-car.grade*car.setup.mass*9.80665)<.01);
        }
        // Grip too low, then cable force just below the grade demand.
        assert(sign*park(sign*.08,.12,1.).x<-.2);
        assert(sign*park(sign*.17,1.,.135).x<-.05);
    }
    jd::Sim civic;
    civic.reset(0.,0.,0.,9);
    civic.tc.enabled=civic.absEnabled=true;
    for(int i=0;i<360;++i)civic.stepControls({.5,0.,0.,1.},1./120.);
    assert(civic.x==0. && civic.tireN[0]>1000. && std::abs(civic.ax)<1e-8);
    for(int i=0;i<360;++i)civic.stepControls({1.,0.,0.,1.},1./120.);
    assert(civic.x>1. && civic.omega[2]==0. && civic.omega[3]==0.);
    std::puts("Parking brake holds both slopes within grip and torque limits, front drive can overcome rear grip PASS");
}
