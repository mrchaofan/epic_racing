#include "DriveSim.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>

namespace {
constexpr double dt=1./120.,deg=180./std::numbers::pi;
struct Entry {int speed,turn,straight;};

jd::Sim start(Entry e,double side){
    jd::Sim car;
    car.reset(0.,0.,0.);
    car.absEnabled=true;
    for(int i=0;i<900 && car.u*3.6<e.speed;++i)car.step(jd::Input::keys(true),dt);
    for(int i=0;i<e.turn+e.straight;++i)car.step(jd::Input::keys(true,i<e.turn?side:0.),dt);
    return car;
}

// Fork from the very same loaded tyres, gearbox, pedal and chassis state.
// A and D are mirrored. The stick cases still use W for a matched pedal.
struct Response {
    double opposite=0.,yawHalf=0.,yawOne=0.,spinHalf=0.,endYaw=0.,endSlip=0.;
    bool manual=true;
};
Response branch(jd::Sim car,double side,bool gas,int ticks,double axis){
    Response m;
    for(int i=1;i<=240;++i){
        auto in=jd::Input::keys(gas,i<=ticks?-side*axis:0.);
        in.gamepad=axis<1.;
        car.step(in,dt);
        m.manual&=(in.steer==0.?car.steer==0.:in.steer*car.steer>0.) &&
            car.brake==0. && car.handbrake==0. && !car.tc.enabled && !car.escEnabled;
        for(int j=0;j<4;++j){
            m.manual&=car.tcBrakeNm[j]==0. && car.escBrakeNm[j]==0. &&
                std::hypot(car.tireN[j],car.lateralN[j])<=car.frictionN[j]+.15;
        }
        const double yaw=side*car.r*deg;
        if(i<=60)m.opposite=std::max(m.opposite,-yaw);
        if(i==60){
            m.yawHalf=yaw;
            m.spinHalf=.5*(car.slip[2]+car.slip[3]);
        }
        if(i==120)m.yawOne=yaw;
    }
    m.endYaw=side*car.r*deg;
    m.endSlip=-side*car.beta*deg;
    return m;
}
}

int main(){
    constexpr Entry shallow[]={{0,114,24},{15,36,24},{30,22,12},{40,30,0},{45,30,0},{50,42,0}};
    constexpr Entry powered[]={{30,36,36},{35,36,48},{40,36,48},{40,36,72},{44,36,96}};
    int failures=0,count=0;
    std::puts("E46 120 Hz, ABS on, TC/ESC off. W to entry speed, W + turn, W alone. No handbrake.");
    std::puts("Both directions, 100/150/200 ms opposite taps with W held and released, max opposite yaw rate in first 500 ms.");
    std::puts("km/h turn ticks W ticks  actual km/h    input   deg/s");
    for(auto e:shallow)for(double axis:{1.,.60,.75}){
        double worst=0.,speed=0.;
        for(double side:{1.,-1.}){
            auto car=start(e,side);
            speed=std::hypot(car.u,car.v)*3.6;
            for(int ticks:{12,18,24})for(bool gas:{true,false}){
                const auto run=branch(car,side,gas,ticks,axis);
                worst=std::max(worst,run.opposite);
                ++count;
                if(!run.manual || run.opposite>10. || side*car.r*deg<15.)++failures;
            }
        }
        std::printf("%4d %10d %7d %11.2f %10s %7.2f\n",e.speed,e.turn,e.straight,speed,axis==1.?"key":axis==.60?"60% pad":"75% pad",worst);
    }
    std::puts("150 ms opposite key, then centre. Same turn and same tap for both pedals. Yaw in deg/s. Slip ratio in %.");
    std::puts("km/h turn ticks W ticks  entry yaw  yaw at 0.5s W/lift  rear spin W/lift  yaw at 1s W/lift  lift only, yaw at 2s");
    for(auto e:powered)for(double side:{1.,-1.}){
        const auto car=start(e,side);
        const auto gas=branch(car,side,true,18,1.);
        const auto lift=branch(car,side,false,18,1.);
        const auto neutral=branch(car,side,false,0,1.);
        const bool ok=gas.manual && lift.manual && neutral.manual && -side*car.beta*deg>10. &&
            gas.yawHalf>lift.yawHalf+10. && gas.yawOne>gas.yawHalf && gas.spinHalf>.12 &&
            std::abs(lift.spinHalf)<.08 && std::abs(lift.yawOne)<5. &&
            std::abs(lift.endSlip)<1. && std::abs(lift.endYaw)<2. &&
            std::abs(neutral.endSlip)<2. && std::abs(neutral.endYaw)<5.;
        if(!ok)++failures;
        ++count;
        if(side>0. || !ok)
            std::printf("%4d %10d %7d %10.2f %10.2f / %5.2f %10.2f / %5.2f %9.2f / %5.2f %12.2f %s\n",
                e.speed,e.turn,e.straight,side*car.r*deg,gas.yawHalf,lift.yawHalf,100.*gas.spinHalf,100.*lift.spinHalf,
                gas.yawOne,lift.yawOne,neutral.endYaw,ok?"PASS":"FAIL");
    }
    std::printf("%d/%d passed\n",count-failures,count);
    return failures?1:0;
}
