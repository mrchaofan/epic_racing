#pragma once
#include "DriveSim.h"
#include "Street.h"

namespace jd {
// QA only. Drive the same two laps as the player, with a fixed right-hand
// line and no knowledge of other vehicles. Never change the car's state.
inline Input loopReplayInput(const Sim& car,const Street& street){
    if(!street.racing || street.countdown>0. || street.lapCount()<2)return {0.,1.};
    const int count=street.gatesPerLap();
    const Node p{car.x,car.y};
    auto centre=[&](int i){return place(street.course[(i+count)%count]);};
    auto lane=[&](int i){
        const Node q=centre(i);
        const double a=bearing(centre(i-1),q);
        const double heading=a+.5*wrap(bearing(q,centre(i+1))-a);
        return Node{q.x-2.*std::sin(heading),q.y+2.*std::cos(heading)};
    };
    // Aim a short distance along the course, including through the start
    // line. A checkpoint can already be credited up to 8 m before its apex.
    const double look=std::clamp(.78*car.u,10.,18.);
    Node aim=lane(street.checkpoint);
    double speed=25.,ahead=0.;
    for(int j=0;j<10;++j){
        const int i=street.checkpoint+j;
        const Node a=lane(i-1),b=lane(i),c=lane(i+1);
        const double span=dist(a,b);
        if(!j)ahead=((a.x-p.x)*(b.x-a.x)+(a.y-p.y)*(b.y-a.y))/span;
        if(ahead<=look && ahead+span>=look){
            const double t=(look-ahead)/span;
            aim={std::lerp(a.x,b.x,t),std::lerp(a.y,b.y,t)};
        }
        ahead+=span;
        const double turn=std::abs(wrap(bearing(b,c)-bearing(a,b)));
        if(turn>.01){
            const double radius=.5*(span+dist(b,c))/turn;
            speed=std::min(speed,std::sqrt(4.2*radius+8.*std::max(0.,ahead-14.)));
        }
        if(ahead>105.)break;
    }
    const double angle=std::atan2(2.4*car.setup.wheelbase*std::sin(bearing(p,aim)-car.yaw),dist(p,aim));
    const double lateral=car.v+car.r*car.setup.wheelbase*(1.-car.setup.frontWeight);
    const double sign=std::copysign(1.,angle);
    double low=0.,high=1.;
    for(int k=0;k<14;++k){
        const double mid=.5*(low+high);
        const auto request=SteeringInput::sample(car.u,car.v,lateral,sign*mid,true);
        if(std::abs(request.rack)<std::abs(angle))low=mid;else high=mid;
    }
    const double corner=car.u*car.u*std::abs(std::tan(angle))/car.setup.wheelbase;
    const double throttle=std::clamp(1.-.17*corner,.24,1.);
    return {std::clamp((speed-car.u)*.36,0.,throttle),std::clamp((car.u-speed)*.16,0.,.52),
            sign*.5*(low+high),0.,false,true};
}
}
