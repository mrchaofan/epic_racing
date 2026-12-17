#pragma once
#include "Roads.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
namespace jd {
namespace road_surface {
struct Strip {
    static constexpr int divisions=5;
    Road road;
    Node a,b,acceleration{};
    double width,minX,maxX,minY,maxY,lineLength;
    std::array<Node,divisions+1> samples{};

    explicit Strip(const Road& edge):road(edge),a(nodes()[edge.a]),b(nodes()[edge.b]),
        width(edge.width*.5+.45),lineLength(std::hypot(b.x-a.x,b.y-a.y)) {
        const Node c=edge.curved?edge.control:a;
        const double reach=width+(edge.curved?0.:1.5);
        minX=std::min({a.x,b.x,c.x})-reach;
        maxX=std::max({a.x,b.x,c.x})+reach;
        minY=std::min({a.y,b.y,c.y})-reach;
        maxY=std::max({a.y,b.y,c.y})+reach;
        if(edge.curved){
            for(int i=0;i<=divisions;++i)samples[i]=roadPoint(edge,double(i)/divisions);
            const Node first=roadTangent(edge,0.),last=roadTangent(edge,1.);
            acceleration={last.x-first.x,last.y-first.y};
        }
    }

    bool contains(Node p) const {
        if(p.x<minX || p.x>maxX || p.y<minY || p.y>maxY)return false;
        if(!road.curved){
            const double dx=b.x-a.x,dy=b.y-a.y;
            const double along=(p.x-a.x)*dx+(p.y-a.y)*dy;
            return along>=-1.5*lineLength && along<=lineLength*(lineLength+1.5) &&
                   std::abs((p.x-a.x)*dy-(p.y-a.y)*dx)<=width*lineLength;
        }

        // Find a seed from short chords, then refine the closest point on the
        // actual quadratic. The grass edge follows the same normals as paved geometry.
        double best=std::numeric_limits<double>::max(),t=0.;
        for(int i=0;i<divisions;++i){
            const Node s=samples[i],e=samples[i+1];
            const double x=e.x-s.x,y=e.y-s.y;
            const double fraction=std::clamp(((p.x-s.x)*x+(p.y-s.y)*y)/(x*x+y*y),0.,1.);
            const double dx=s.x+x*fraction-p.x,dy=s.y+y*fraction-p.y;
            const double distance=dx*dx+dy*dy;
            if(distance<best){best=distance;t=(i+fraction)/divisions;}
        }
        for(int i=0;i<2;++i){
            const Node u=roadPoint(road,t),v=roadTangent(road,t);
            const double x=u.x-p.x,y=u.y-p.y;
            const double slope=v.x*v.x+v.y*v.y+x*acceleration.x+y*acceleration.y;
            if(slope<=1.e-8)break;
            t=std::clamp(t-(x*v.x+y*v.y)/slope,0.,1.);
        }
        const Node u=roadPoint(road,t),v=roadTangent(road,t);
        const double dx=u.x-p.x,dy=u.y-p.y,along=dx*v.x+dy*v.y;
        if((t==0. && along>1.e-6) || (t==1. && along< -1.e-6))return false;
        return dx*dx+dy*dy<=width*width;
    }
};
}

// The city and the drift apron are paved. Above the pass the terrain is
// unsealed, except for ribbons of asphalt, junction overlaps and the car park.
inline bool looseSurface(double x,double y){
    if(y>=-1400.)return false;
    const auto park=nodes()[meet(2)];
    if(std::abs(x-park.x)<=22. && std::abs(y-park.y)<=25.)return false;
    for(const auto& junction:mountainJunctions()){
        const double dx=x-junction.centre.x,dy=y-junction.centre.y;
        if(dx*dx+dy*dy<=junction.radius*junction.radius)return false;
    }
    static const auto strips=[] {
        std::vector<road_surface::Strip> result;
        for(const auto& road:roads())
            if(nodes()[road.a].y< -1400. || nodes()[road.b].y< -1400.)result.emplace_back(road);
        return result;
    }();
    for(const auto& strip:strips)if(strip.contains({x,y}))return false;
    return true;
}
}
