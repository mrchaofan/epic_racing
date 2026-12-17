#pragma once
#include "Roads.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace jd {
struct ServiceZone {
    Node centre{};
    double radius=0.;
    int meetIndex=-1;
    const char* name="";
    const Road* road=nullptr;

    bool onLayer(bool westDeck) const {
        return westDeck==(meetIndex==northLoopMeet || meetIndex==southLoopMeet);
    }
    bool contains(Node p) const {
        const double x=p.x-centre.x,y=p.y-centre.y;
        return x*x+y*y<=radius*radius;
    }
    // Once on the service street, draw navigation straight to the gantry.
    // Routing back to either intersection would point away from the repair.
    bool onApproach(Node p) const {
        if(!road)return false;
        const Node a=nodes()[road->a],b=nodes()[road->b];
        const double x=b.x-a.x,y=b.y-a.y,len2=x*x+y*y;
        const double along=(p.x-a.x)*x+(p.y-a.y)*y;
        const double across=(p.y-a.y)*x-(p.x-a.x)*y;
        const double half=road->width*.5+1.;
        return along>=0. && along<=len2 && across*across<=half*half*len2;
    }
};

inline constexpr int roadsideServiceCount=8;
inline const auto& serviceZones(){
    static const auto zones=[]{
        std::array<ServiceZone,meetingCount+roadsideServiceCount> result{};
        for(int i=0;i<meetingCount;++i)
            result[i]={nodes()[meet(i)],i<3?20.:16.,i};
        // Pin each gantry to a straight section, away from junctions. Share
        // its exact alignment and carriageway width with the road renderer.
        struct Site { Node centre; const char* name; };
        constexpr Site sites[roadsideServiceCount]={
            {{0.,-615.},"三里屯北"},{{-727.,-220.},"胡同西口"},
            {{-440.,-997.},"西环大道"},{{495.,-167.},"东城南路"},
            {{690.,-637.},"艺术区南"},{{158.,250.},"练习场北"},
            {{453.,-2005.},"东山道"},{{-41.5,-1805.},"西山道"}
        };
        for(int i=0;i<roadsideServiceCount;++i){
            const auto& site=sites[i];
            for(const Road& edge:roads()){
                if(edge.curved || edge.elevated)continue;
                const Node a=nodes()[edge.a],b=nodes()[edge.b];
                const double x=b.x-a.x,y=b.y-a.y;
                const double t=((site.centre.x-a.x)*x+(site.centre.y-a.y)*y)/(x*x+y*y);
                if(t<=0. || t>=1.)continue;
                const Node p=roadPoint(edge,t);
                if(std::hypot(p.x-site.centre.x,p.y-site.centre.y)>.01)continue;
                result[meetingCount+i]={p,std::max(7.5,edge.width*.5+.75),-1,site.name,&edge};
                break;
            }
        }
        return result;
    }();
    return zones;
}

inline int serviceZoneAt(Node p,bool westDeck=false){
    const auto& zones=serviceZones();
    for(int i=0;i<int(zones.size());++i)if(zones[i].onLayer(westDeck) && zones[i].contains(p))return i;
    return -1;
}

// Test the swept centre, including an entire high-speed crossing in one
// step. Remaining inside a zone never grants repeated repairs.
inline int enteredServiceZone(Node from,Node to,bool westDeck=false){
    const double x=to.x-from.x,y=to.y-from.y,len2=x*x+y*y;
    if(len2==0.)return -1;
    const auto& zones=serviceZones();
    for(int i=0;i<int(zones.size());++i){
        const auto& z=zones[i];
        if(!z.onLayer(westDeck) || z.contains(from))continue;
        const double t=std::clamp(((z.centre.x-from.x)*x+(z.centre.y-from.y)*y)/len2,0.,1.);
        if(z.contains({from.x+x*t,from.y+y*t}))return i;
    }
    return -1;
}

// Compare the actual street routes including the partial final block.
// The nearer endpoint as the crow flies may be across the mountain pass.
inline int serviceApproach(int roadsideIndex,Node from,bool westDeck=false){
    if(roadsideIndex<0 || roadsideIndex>=roadsideServiceCount)return -1;
    const auto& zone=serviceZones()[meetingCount+roadsideIndex];
    if(!zone.road)return -1;
    const int start=nearest(from.x,from.y,westDeck);
    const auto distance=[&](int end){
        const auto path=route(start,end);
        if(path.empty())return std::numeric_limits<double>::infinity();
        double total=0.;
        Node prev=zone.centre;
        for(auto it=path.rbegin();it!=path.rend();++it){
            const Node p=nodes()[*it];
            total+=std::hypot(prev.x-p.x,prev.y-p.y);
            prev=p;
        }
        return total;
    };
    const auto& edge=*zone.road;
    return distance(edge.a)<=distance(edge.b)?edge.a:edge.b;
}
}
