#pragma once
#include "Roads.h"
#include <algorithm>
#include <cmath>
namespace jd {
// The city and the drift apron are paved. Above the pass the terrain is
// unsealed, except for ribbons of asphalt, junction overlaps and the car park.
inline bool looseSurface(double x,double y){
    if(y>=-1400.)return false;
    const auto park=nodes()[meet(2)];
    if(std::abs(x-park.x)<=22. && std::abs(y-park.y)<=25.)return false;
    for(const auto& road:roads()){
        const auto a=nodes()[road.a],b=nodes()[road.b];
        if(a.y>=-1400. && b.y>=-1400.)continue;
        const double width=.5*road.width+.45;
        if(y<std::min(a.y,b.y)-width-1.5 || y>std::max(a.y,b.y)+width+1.5)continue;
        const double dx=b.x-a.x,dy=b.y-a.y,length=std::hypot(dx,dy);
        double along=(x-a.x)*dx+(y-a.y)*dy;
        if(along< -1.5*length || along>length*(length+1.5))continue;
        if(std::abs((x-a.x)*dy-(y-a.y)*dx)<=width*length)return false;
    }
    return true;
}
}
