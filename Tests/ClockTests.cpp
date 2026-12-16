#include "DayClock.h"
#include <cassert>
#include <array>
#include <cstdio>
int main(){
    for(double hz: {24.,30.,59.94,60.,90.,120.,144.}){
        jd::DayClock day;
        day.hours=0;
        int dawn=0,dusk=0;
        double biggest=0;
        const auto step=[&](double dt){
            const auto old=day.light();
            day.tick(dt);
            const auto now=day.light();
            assert(now.lamps>=0 && now.lamps<=1 && now.night>=0 && now.night<=1);
            assert(std::abs(now.x*now.x+now.y*now.y+now.z*now.z-1.)<1.e-10);
            assert(std::abs(now.x-old.x)<.02 && std::abs(now.y-old.y)<.02);
            assert(std::abs(now.night-old.night)<.09);
            assert(std::abs(now.lamps-old.lamps)<.11);
            biggest=std::max(biggest,std::abs(now.lamps-old.lamps));
            if(old.night>=.5 && now.night<.5)++dawn;
            if(old.night<.5 && now.night>=.5)++dusk;
        };
        for(int i=0;i<int(hz*24.*60.);++i)step(1./hz);
        assert(dawn==1 && dusk==1 && day.hours>23.999 && day.hours<24.001);
        assert(day.light().night==1. && day.light().lamps==1.);
        day.hours=14.35;
        day.frozen=true;
        const auto finish=[&](){
            day.skip();
            for(int i=0;i<hz*16;i++)step(1./hz);
            assert(day.duration==0.);
        };
        finish();assert(std::abs(day.local()-21.25)<1.e-9);
        finish();assert(std::abs(day.local()-12.75)<1.e-9);
        assert(day.light().day==1. && day.light().lamps==0.);
        day.frozen=false;
        step(1./hz);assert(day.local()>12.75);
        std::printf("%6.2f Hz | 24 min loop + skip into night + skip through midnight + pause/resume | max lamp input delta %.5f PASS\n",hz,biggest);
    }
}
