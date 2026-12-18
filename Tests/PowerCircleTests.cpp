#include "PowerCircleReplay.h"
#include <cstdio>

namespace {
struct Scenario {
    const char* label;
    double offset=0.,grip=1.,stickPulse=0.,gasPulse=0.;
    int levels=0,hold=1;
    bool tc=false;
};

bool run(const Scenario& scenario,bool drift){
    jd::Sim car;
    jd::PowerCircleReplay circle;
    car.reset(jd::driftPad.x,jd::driftPad.y-circle.radius+scenario.offset,0.);
    car.absEnabled=true;
    car.tc.enabled=scenario.tc;
    car.surfaceGrip=scenario.grip;
    jd::Input held{};
    // The scored laps begin at t = 12 s. In the coarse-input tests, hold
    // each command longer as well as quantising both stick and trigger.
    while(circle.laps<2. && circle.time<65.){
        const auto request=circle.input(car,drift);
        if(circle.time<12. || circle.steps%(circle.period*scenario.hold)==0)held=request;
        auto cmd=held;
        if(scenario.levels){
            const double n=scenario.levels;
            cmd.steer=std::round(cmd.steer*n)/n;
            cmd.throttle=std::round(cmd.throttle*n)/n;
        }
        // Let an inaccurate mid-corner command stand for 1/6 s. Only
        // perturb the player's controls, never the vehicle's state.
        if(circle.steps>=2600 && circle.steps<2620){
            cmd.steer+=scenario.stickPulse;
            cmd.throttle+=scenario.gasPulse;
        }
        if(!cmd.gamepad || cmd.handbrake!=0. || cmd.brake!=0. || cmd.reverse ||
           std::abs(cmd.steer)>1. || cmd.throttle<0. || cmd.throttle>1.)return false;
        car.step(cmd,1./120.);
        circle.observe(car,drift);
        if(!circle.valid || circle.maxError>3.)break;
    }
    const bool pass=circle.passed(drift);
    std::printf("%-5s %-17s %6.3f %6.3f %5.2f %5.2f %5.2f %5.2f %5.2f %5.2f %5.2f %5.2f %5.2f %s\n",
        drift?"drift":"grip",scenario.label,circle.laps,circle.time,circle.maxError,
        circle.minSpeed,circle.maxSpeed,circle.minSlide,circle.maxSlide,
        circle.minRearSlip*100.,circle.maxRearSlip*100.,circle.minPedal*100.,circle.maxPedal*100.,
        pass?"PASS":"FAIL");
    return pass;
}

// A second, keyboard-only route. Accelerate along the tangent to the
// western 24 m yellow circle, tap into the bend, then pulse opposite
// lock as needed. TC on requires a handbrake initiation.
bool keyCircle(bool tc,double side,int interval,int entryLength,int jitter=0){
    constexpr double radius=24.,dt=1./120.;
    constexpr jd::Node centre{jd::driftPad.x-radius,jd::driftPad.y};
    jd::Sim car;
    car.reset(centre.x-(tc?15.4:18.),centre.y-side*(tc?23.9:25.7),0.);
    car.absEnabled=true;
    car.tc.enabled=tc;
    auto keys=jd::Input::keys(true);
    int entry=-1,pulses=0,next=-1,reads=0;
    double previous=0.,laps=0.,error=0.,minSlide=180.,maxSlide=0.,slow=1000.,fast=0.;
    bool valid=true;
    for(int step=0;step<3600 && laps<2.;++step){
        if(entry<0 && car.u>=44./3.6){
            entry=step;
            keys.steer=side;
            next=entry+entryLength;
        }
        if(step==next){
            // Reassess at human input intervals, including late and early taps.
            constexpr int offset[]={1,-1,0,1,0,-1,-1,1};
            next+=interval+jitter*offset[reads++%8];
            const double yawTarget=.60+2.8*(.40+side*car.beta);
            const bool wasPressed=keys.steer==-side;
            keys.steer=side*car.r>yawTarget?-side:0.;
            if(keys.steer==-side && !wasPressed)++pulses;
        }
        keys.handbrake=tc && entry>=0 && step-entry<12?1.:0.;
        car.step(keys,dt);
        const double x=car.x-centre.x,y=car.y-centre.y;
        const double angle=std::atan2(y,x);
        if(step>=480){
            const double slide=-side*car.beta*360./jd::PowerCircleReplay::turn;
            const double arc=side*std::remainder(angle-previous,jd::PowerCircleReplay::turn);
            const double speed=std::hypot(car.u,car.v)*3.6;
            laps+=arc/jd::PowerCircleReplay::turn;
            minSlide=std::min(minSlide,slide);maxSlide=std::max(maxSlide,slide);
            slow=std::min(slow,speed);fast=std::max(fast,speed);
            error=std::max(error,std::abs(std::hypot(x,y)-radius));
            valid&=car.tc.enabled==tc && arc>0. && car.u>0. && side*car.r>0. && car.gear==1 &&
                    car.throttle==1. && car.brake==0. && car.handbrake==0. &&
                    (car.slip[2]+car.slip[3])*.5>.10 &&
                    (keys.steer==0. ? car.steer==0. : side*car.steer<0.);
        }
        previous=angle;
    }
    const bool pass=valid && laps>=2. && error<2. && minSlide>12. && maxSlide<27. && pulses>5;
    std::printf("Keys %s TC %s 24 m circle, W held, turn %d, tap %d +/- %d ticks: %d pulses, %.3f laps, max radial error %.2f m, %.2f-%.2f km/h, sideslip %.2f-%.2f deg %s\n",
        side>0.?"CW":"CCW",tc?"on":"off",entryLength,interval,jitter,pulses,laps,error,slow,fast,minSlide,maxSlide,pass?"PASS":"FAIL");
    return pass;
}

}

int main(){
    std::puts("Gamepad: E46 from rest, clockwise on the 54 m white circle. 120 Hz, ABS on, ESC off. TC off except TC-on case.");
    std::puts("Steering and throttle only at 12 Hz. After 12 s score two full laps by position around the pad.");
    std::puts("Maximum radial error in metres includes launch. Ranges over scored laps: km/h, absolute sideslip degrees, rear slip % and throttle %.");
    std::puts("Every drift sample must have opposite lock, positive yaw, negative sideslip (10-22 degrees), rear overspeed >7%, and drive torque.");
    std::puts("mode  scenario           laps   time error   min   max   min   max   min   max   min   max");
    constexpr Scenario cases[]={
        {"baseline"},{"start +1 m",1.},{"start -1 m",-1.},{"friction -3%",0.,.97},{"friction +3%",0.,1.03},
        {"stick +10 pp",0.,1.,.1},{"stick -10 pp",0.,1.,-.1},
        {"throttle +10 pp",0.,1.,0.,.1},{"throttle -10 pp",0.,1.,0.,-.1},
        {"5% steps, 4 Hz",0.,1.,0.,0.,20,3},{"10% steps, 6 Hz",0.,1.,0.,0.,10,2}
    };
    int failed=0;
    for(bool drift:{true,false})for(const auto& scenario:cases)failed+=!run(scenario,drift);
    failed+=!run({"TC on",0.,1.,0.,0.,0,1,true},false);
    std::puts("Keyboard: E46 from rest, ABS on, ESC off, TC off or TC on with a 100 ms handbrake tap. Score two laps after 4 s, including neutral intervals.");
    std::puts("Turn and tap times in ticks (12 ticks = 100 ms). Jitter changes both the input and observation timing.");
    for(bool tc:{false,true})for(double side:{-1.,1.}){
        // Include the original 100 ms pulse train through 192 ms.
        for(int taps=12;taps<=23;++taps)failed+=!keyCircle(tc,side,taps,tc?28:36);
        for(int entry:{tc?28:36,tc?30:42})for(int taps:{14,16,18})
            failed+=!keyCircle(tc,side,taps,entry,3);
    }
    std::printf("%d failures\n",failed);
    return failed?1:0;
}
