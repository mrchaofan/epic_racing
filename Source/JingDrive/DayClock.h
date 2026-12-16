#pragma once
#include <algorithm>
#include <cmath>
namespace jd {
// X east, Y south. Fixed Beijing latitude and late-spring solar declination.
// Simulation hours never wrap internally, so a night-to-day seek crosses
// midnight without snapping the clock or turning the sun back through dusk.
struct DayClock {
    double hours=14.35, start=0, goal=0, age=0, duration=0, rate=1./60.;
    bool frozen=false;
    double local() const {return hours-24.*std::floor(hours/24.);}
    void skip(){
        if(duration>0.)return;
        start=hours;age=0;
        double t=local();
        goal=hours+std::fmod((t>=6. && t<18.6?21.25:12.75)-t+24.,24.);
        duration=std::clamp((goal-start)*1.23,6.,14.);
    }
    void tick(double dt){
        if(duration>0){
            age+=dt;
            double x=std::min(age/duration,1.);
            hours=start+(goal-start)*x*x*(3.-2.*x);
            if(age>=duration){duration=age=0.;hours=goal;}
        }else if(!frozen)hours+=dt*rate;
    }
    struct Light {double x,y,z,night,lamps,day;};
    Light light() const{
        constexpr double deg=3.14159265358979323846/180.;
        constexpr double latitude=39.9*deg,declination=10.*deg;
        const double a=(local()-12.)*15.*deg;
        const double r=std::cos(declination)*std::cos(a);
        const double z=std::sin(latitude)*std::sin(declination)+std::cos(latitude)*r;
        auto smooth=[](double x){x=std::clamp(x,0.,1.);return x*x*(3.-2.*x);};
        return {-std::cos(declination)*std::sin(a),std::sin(latitude)*r-std::cos(latitude)*std::sin(declination),
            z,smooth((.155-z)/.345),smooth((.16-z)/.22),smooth((z+.084)/.56)};
    }
};
}
