#pragma once
#include "DriveSim.h"
#include "Roads.h"
#include <algorithm>
#include <cmath>

namespace jd {
// QA only. Turn at 44 km/h, then use two independent key rhythms. Only
// scoring reads the collision-resolved position on the painted 24 m ring.
struct KeyCircleReplay {
    static constexpr Node centre{driftPad.x-24.,driftPad.y};
    static constexpr int score=4*120,finish=30*120;
    bool tc=true;
    double side=1.;
    int handTicks=12,steerPeriod=126,gasTicks=14,gasPeriod=30;
    int steps=0,entry=-1,releases=0;
    double previous=0.,laps=0.,entrySpeed=0.,launchTrim=0.,entryTrim=0.,pedalSum=0.;
    struct Range {
        double low=1.e9,high=-1.e9;
        void add(double value){
            low=std::min(low,value);
            high=std::max(high,value);
        }
    };
    Range radius,speed,slide,rear,trim,pedal;
    bool valid=true;

    Node start() const{
        return {centre.x-(tc?15.5:18.),centre.y-side*(tc?24.4:25.3)};
    }
    Input input() const{
        if(entry<0)return Input::keys(true);
        const int since=steps-entry,turnIn=tc?28:36;
        const int sinceTap=since-turnIn-(tc?90:96);
        const bool opposite=sinceTap>=0 && sinceTap%steerPeriod<18;
        const bool gas=steps<score || (steps-score)%gasPeriod>=gasPeriod-gasTicks;
        auto keys=Input::keys(gas,since<turnIn?side:opposite?-side:0.);
        keys.handbrake=tc && since<handTicks?1.:0.;
        return keys;
    }
    void observe(const Sim& car,const Input& raw){
        const int tick=steps++;
        const double kmh=3.6*std::hypot(car.u,car.v);
        if(entry<0){
            launchTrim=std::max(launchTrim,car.tc.reduction);
            if(kmh>=44.){entry=steps;entrySpeed=kmh;}
        }else if(tick<score)entryTrim=std::max(entryTrim,car.tc.reduction);
        valid&=car.car==0 && car.tc.enabled==tc && !car.escEnabled && car.absEnabled &&
            car.damage.health==100. && !raw.gamepad && !raw.reverse && raw.keyboardThrottle &&
            car.brake==0. && car.handbrake==raw.handbrake && car.tc.reduction>=0. && car.tc.reduction<1. &&
            (tc || car.tc.reduction==0.) && (raw.steer==0.?car.steer==0.:raw.steer*car.steer>0.);
        const double x=car.x-centre.x,y=side*(car.y-centre.y);
        constexpr double turn=6.283185307179586;
        const double angle=std::atan2(y,x);
        const double arc=std::remainder(angle-previous,turn);
        previous=angle;
        if(tick<score)return;
        laps+=arc/turn;
        radius.add(std::hypot(x,y));
        speed.add(kmh);
        slide.add(-side*car.beta*360./turn);
        rear.add(50.*(car.slip[2]+car.slip[3]));
        trim.add(100.*car.tc.reduction);
        pedal.add(100.*car.throttle);
        pedalSum+=100.*car.throttle;
        if(raw.throttle==0. && car.throttle>0. && car.shaftNm>0.)++releases;
        valid&=arc>0. && side*car.r>0. && car.u>0. && car.gear==1 && car.handbrake==0.;
    }
    bool passed() const{
        return valid && steps==finish && (!tc || launchTrim>0.) && entrySpeed>=44. && entrySpeed<44.5 &&
            laps>=2. && radius.low>22. && radius.high<26. && releases>1000 && pedal.low>0. &&
            slide.low>12. && slide.high<27. && rear.low>10.;
    }
};
}
