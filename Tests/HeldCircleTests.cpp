#include "DriftRadii.h"
#include "KeyCircleReplay.h"
#include "Roads.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>

namespace {
constexpr double dt=1./120.,turn=2.*std::numbers::pi,radius=54.;
constexpr int normalEntry=108,firstEntry=93,lastEntry=129;

struct Scenario {
    const char* label;
    bool drift=true,tc=false;
    int entry=normalEntry;
    double stickPulse=0.,pedalPulse=0.;
};

// All commands depend only on the clock. Even the full-throttle launch
// has a fixed duration. No feedback from the car, pad or steering map.
jd::Input command(const Scenario& test,double side,int step){
    if(step<0)return {1.,0.,0.,0.,false,true};
    const double ramp=std::min((step+1)/18.,1.);
    if(!test.drift)return {.17,0.,side*.67*ramp,0.,false,true};
    const int since=step-test.entry;
    if(since<0)return {.45,0.,side*ramp,0.,false,true};
    const bool pulse=since>=1200 && since<1224;
    const double pedal=std::lerp(.45,.34,std::clamp((since-240)/60.,0.,1.));
    const double stick=std::lerp(1.,-.70,std::min((since+1)/24.,1.));
    return {pedal+(pulse?test.pedalPulse:0.),0.,side*(stick-(pulse?test.stickPulse:0.)),0.,false,true};
}

struct Range {
    double low=1.e9,high=-1.e9;
    void add(double value){
        low=std::min(low,value);
        high=std::max(high,value);
    }
};

bool run(const Scenario& test,double side){
    jd::Sim car;
    car.reset(jd::driftPad.x-38.,jd::driftPad.y-side*56.,0.);
    car.absEnabled=true;
    car.tc.enabled=test.tc;
    const int launch=test.drift?482:(test.tc?427:455);
    const int start=test.drift?test.entry:0;
    const int duration=test.drift?35:42;
    const double target=test.drift?70.:(test.tc?68.:66.);
    const double tolerance=test.drift && test.entry!=normalEntry?6.:3.;
    double entrySpeed=0.,previous=0.,laps=0.;
    Range distance,speed,slide,rear,pedal;
    bool valid=true;
    for(int step=-launch;step<start+duration*120;++step){
        if(step==0)entrySpeed=car.u*3.6;
        const auto input=command(test,side,step);
        car.step(input,dt);
        valid&=car.absEnabled && !car.escEnabled && car.tc.enabled==test.tc &&
                car.throttle==input.throttle && car.brake==0. && car.handbrake==0.;
        const double x=car.x-jd::driftPad.x,y=car.y-jd::driftPad.y;
        const double angle=std::atan2(y,x);
        // Count motion around the painted centre, never rotation in place.
        const double arc=side*std::remainder(angle-previous,turn);
        previous=angle;
        if(step<start+120)continue;
        laps+=arc/turn;
        const double beta=-side*car.beta*360./turn;
        const double slip=.5*(car.slip[2]+car.slip[3]);
        const double metres=std::hypot(x,y);
        distance.add(metres);
        speed.add(3.6*std::hypot(car.u,car.v));
        slide.add(std::abs(beta));
        rear.add(100.*slip);
        pedal.add(100.*car.throttle);
        valid&=arc>0. && car.u>0. && side*car.r>0. && car.shaftNm>0. &&
                std::abs(metres-radius)<tolerance;
        if(test.drift)
            valid&=side*car.steer<0. && beta>=10. && beta<22. && slip>.07;
        else
            valid&=side*car.steer>0. && std::abs(beta)<3. && std::abs(slip)<.05;
    }
    const bool pass=valid && std::abs(entrySpeed-target)<.2 && laps>=2. && speed.low>65.;
    std::printf("%-3s %-16s %3d %6.2f %6.3f %5.1f-%4.1f %5.2f-%5.2f %5.2f-%5.2f %5.2f-%5.2f %5.2f-%5.2f %s\n",
        side>0.?"CW":"CCW",test.label,start,entrySpeed,laps,pedal.low,pedal.high,
        speed.low,speed.high,distance.low,distance.high,slide.low,slide.high,rear.low,rear.high,
        pass?"PASS":"FAIL");
    return pass;
}

bool keyboard(double side,int interval,bool tc,int hand,int gas){
    jd::KeyCircleReplay run;
    run.side=side;run.tc=tc;
    run.handTicks=hand;run.steerPeriod=interval;run.gasTicks=gas;run.gasPeriod=gas==10?24:30;
    jd::Sim car;
    car.reset(run.start().x,run.start().y,0.);
    car.absEnabled=true;
    car.tc.enabled=tc;
    while(run.steps<run.finish){
        const auto keys=run.input();
        car.step(keys,dt);
        run.observe(car,keys);
    }
    const bool pass=run.passed() && (!tc || run.trim.high>0.);
    std::printf("%s TC %s HB %2d opposite 18/%d W %d/%d, %.3f laps, speed %.2f..%.2f km/h, "
                "radius %.2f..%.2f m, sideslip %.2f..%.2f deg, rear slip %.2f..%.2f%%, "
                "pedal %.1f..%.1f%% mean %.1f%%, powered release ticks %d, peak trim %.1f%% %s\n",
                side>0.?"CW":"CCW",tc?"on":"off",hand,interval,gas,run.gasPeriod,run.laps,
                run.speed.low,run.speed.high,run.radius.low,run.radius.high,run.slide.low,run.slide.high,
                run.rear.low,run.rear.high,run.pedal.low,run.pedal.high,run.pedalSum/(run.finish-run.score),
                run.releases,run.trim.high,pass?"PASS":"FAIL");
    return pass;
}
}

int main(){
    std::puts("E46 gamepad, 54 m white circle, 120 Hz. From rest facing east, 38 m west and 56 m north (CW) or south (CCW) of centre.");
    std::puts("Fixed inputs from launch. ABS on, ESC off, TC off except grip TC. Full throttle straight for 482 ticks (drift), 455 (grip), 427 (grip TC).");
    std::puts("Drift: 45% throttle, ramp stick to full turn in 18 ticks. After N ticks including ramp, cross to 70% opposite in 24 ticks and hold.");
    std::puts("From countersteer onset, hold 45% for 2 s then taper to 34% over 0.5 s. Pulses change opposite stick or throttle by 5 pp at 10 s for 0.2 s.");
    std::puts("Grip: 17% throttle, ramp stick to 67% into the turn over 18 ticks and hold. N=0 means no countersteer.");
    std::puts("Score 1-35 s after countersteer onset or 1-42 s after grip turn-in. Laps use position. Entry speed measured at turn-in in km/h.");
    std::puts("All scored samples require forward progress, positive drive torque and radial error <3 m (<6 m for off-nominal timing).");
    std::puts("Drift requires opposite lock, outward sideslip 10-22 deg and mean rear slip >7%. Grip requires sideslip <3 deg and absolute mean rear slip <5%.");
    std::puts("dir scenario           N  entry   laps  throttle %    speed km/h    radius m   |slip| deg  rear slip %");
    constexpr Scenario cases[]={
        {"grip",false},{"grip TC",false,true},
        {"drift stick +5",true,false,normalEntry,.05},{"drift stick -5",true,false,normalEntry,-.05},
        {"drift pedal +5",true,false,normalEntry,0.,.05},{"drift pedal -5",true,false,normalEntry,0.,-.05}
    };
    int failed=0;
    for(double side:{1.,-1.}){
        for(const auto& test:cases)failed+=!run(test,side);
        int passed=0;
        for(int step=firstEntry;step<=lastEntry;++step)
            passed+=run({step==normalEntry?"drift nominal":"drift timing",true,false,step},side);
        constexpr int count=lastEntry-firstEntry+1;
        failed+=count-passed;
        std::printf("%s drift timing %d/%d passed, N=%d..%d (%.3f..%.3f s), nominal N=%d.\n",
                    side>0.?"CW":"CCW",passed,count,firstEntry,lastEntry,firstEntry*dt,lastEntry*dt,normalEntry);
    }
    std::puts("Keyboard E46, 24 m circle. At 44 km/h turn for 28 ticks with TC and a handbrake tap, or 36 without either.");
    std::puts("Release direction for 90 ticks with TC or 96 without, then tap opposite. W held to 4 s then pulsed. Times in 120 Hz ticks.");
    std::puts("Score 4-30 s. ABS on, ESC off, first gear, 2 laps, radius 22-26 m, sideslip 12-27 deg, mean rear slip >10%.");
    for(double side:{1.,-1.})for(int gas:{10,12,14}){
        for(int interval:{124,126})for(int hand:{10,12,14,16})
            failed+=!keyboard(side,interval,true,hand,gas);
        for(int interval:{126,128})failed+=!keyboard(side,interval,false,0,gas);
    }
    failed+=!driftRadii();
    std::printf("%d failures\n",failed);
    return failed?1:0;
}
