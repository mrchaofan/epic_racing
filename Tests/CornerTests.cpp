#include "DriveSim.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
constexpr double dt=1./120.,deg=57.295779513;
struct Corner {
    int speed,turn,handbrake,keyHold,padHold;
    double slip;
};

// Times in physics ticks. The driver has no feedback from the car after
// turn-in. Use handbrake entries with TC on and power entries with TC off.
constexpr Corner corners[]={
    {45,122,18,40,42,40.},
    {50,125,18,33,34,40.},
    {60,109,18,32,34,40.},
    {60,118,18,54,82,45.},
    {60, 96, 0,79,81,40.},
    {65, 98, 0,43,49,40.}
};

bool run(Corner test,bool pad,double side,int offset){
    jd::Sim car;
    car.reset(0.,0.,0.,0);
    car.absEnabled=true;
    car.tc.enabled=test.handbrake>0;
    car.escEnabled=false;
    for(int i=0;i<1200 && car.u*3.6<test.speed;++i)
        car.step({1.,0.,0.,0.,false,pad,!pad},dt);
    if(car.u*3.6<test.speed)return false;
    for(int i=0;i<test.turn;++i)
        car.step({1.,0.,side,i<test.handbrake?1.:0.,false,pad,!pad},dt);

    // Keep the loaded tyres, wheel speeds and pedal travel from the entry.
    const double start=-side*car.beta*deg,yawRate=side*car.r*deg;
    const int hold=(pad?test.padHold:test.keyHold)+offset;
    int correcting=0;
    double peak=start,early=0.,rack=0.;
    bool controls=true;
    for(int tick=0;tick<390;++tick){
        const double steer=tick<hold?-side*(pad?.8:1.):0.;
        car.step({0.,0.,steer,0.,false,pad,!pad},dt);
        controls&=car.brake==0. && car.handbrake==0. &&
            (steer==0.?car.steer==0.:steer*car.steer>0.);
        if(!tick)rack=-side*car.steer*deg;
        if(tick<24 && side*(car.lateralN[0]+car.lateralN[1])<0.)++correcting;
        if(tick==23)early=side*car.r*deg;
        peak=std::max(peak,std::abs(std::atan2(car.v,car.u))*deg);
    }

    // A brief reversal of front force can still end in a spin. Require a
    // forward exit along the cross street, checking actual ground velocity
    // as well as body heading (reported beta folds over in reverse).
    const double nose=side*car.yaw*deg;
    const double course=side*(car.yaw+std::atan2(car.v,car.u))*deg;
    const bool ok=controls && std::abs(start-test.slip)<2. && yawRate>75. &&
        correcting>=12 && std::abs(early)<.55*yawRate && peak<68. &&
        std::abs(nose-90.)<10. && std::abs(course-90.)<10. &&
        car.u*3.6>15. && std::abs(car.beta)*deg<2. && std::abs(car.r)*deg<3.;
    if((side>0. && !offset) || !ok)
        std::printf("%s %s %s %d %3d %2d %2d %5.2f %5.2f %2d %6.2f %6.2f %5.2f %6.2f %6.2f %6.2f %5.2f\n",
            ok?"PASS":"FAIL",side>0.?"R":"L",pad?"pad":"key",test.speed,test.turn,
            test.handbrake,hold,start,rack,correcting,yawRate,early,peak,nose,course,car.u*3.6,side*car.r*deg);
    return ok;
}
}

int main(){
    std::puts("E46 90 deg corner, 120 Hz, ABS on, ESC off. TC on with handbrake, off without.");
    std::puts("Lift and countersteer with the opposite key or 80% stick. Both sides, five adjacent hold times.");
    std::puts("Nominal right turns and failures. F counts ticks with opposing front lateral force in the first 24 ticks.");
    std::puts("Angles in degrees, yaw rates in deg/s. Turn, handbrake and hold in ticks. Exit at 3.25 s after reversal.");
    std::puts("run   input km/h turn HB hold slip rack F yaw0 yaw200ms peak exit_nose course km/h yaw");
    int total=0,passed=0;
    for(auto corner:corners)for(bool pad:{false,true})for(double side:{-1.,1.})
        for(int offset=-2;offset<=2;++offset){
            ++total;
            if(run(corner,pad,side,offset))++passed;
        }
    std::printf("%d/%d corner exits passed\n",passed,total);
    return passed==total?0:1;
}
