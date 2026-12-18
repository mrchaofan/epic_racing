#pragma once
#include <algorithm>
#include <cmath>

namespace jd {
// Virtual pedal for a binary accelerator. Integrate travel on the fixed
// physics clock, independently of the steering device and driving aids.
struct ThrottleInput {
    double travel=0.,elapsed=0.;
    bool pressed=false;

    double update(double value,bool keyboard,bool cancel,double dt){
        if(!keyboard || cancel){
            *this={};
            return value;
        }
        const bool down=value>.5;
        if(down!=pressed){pressed=down;elapsed=0.;}
        elapsed=std::min(.30,elapsed+dt);
        // A tap moves only part of the stroke. Each edge changes direction
        // immediately. A deliberate hold or lift goes to its end stop.
        const double t=std::clamp((elapsed-.10)/.12,0.,1.);
        const double push=t*t*(3.-2.*t);
        const double rate=pressed?7.-5.5*travel+4.*push:-.50-3.5*travel-6.*push;
        travel=std::clamp(travel+dt*rate,0.,1.);
        return travel;
    }
};
}
