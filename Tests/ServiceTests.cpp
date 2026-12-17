#include "ServiceZones.h"
#include "RoadSurface.h"
#include "Street.h"
#include <cassert>
#include <cstdio>

int main(){
    using namespace jd;
    const auto& zones=serviceZones();
    assert(serviceApproach(-1,{})==-1 && serviceApproach(roadsideServiceCount,{})==-1);
    for(int i=0;i<int(zones.size());++i){
        const auto& z=zones[i];
        const bool deck=i==northLoopMeet || i==southLoopMeet;
        assert(z.radius>0. && serviceZoneAt(z.centre,deck)==i);
        assert(serviceZoneAt(z.centre,!deck)!=i);
        assert(!looseSurface(z.centre.x,z.centre.y));
        assert(enteredServiceZone(z.centre,z.centre,deck)==-1);
        for(int j=0;j<i;++j){
            const auto& other=zones[j];
            assert(std::hypot(z.centre.x-other.centre.x,z.centre.y-other.centre.y)>z.radius+other.radius);
        }
        Node axis{1.,0.};
        double edge=6.;
        if(i<meetingCount){
            assert(z.meetIndex==i && !z.road);
            assert(z.centre.x==nodes()[meet(i)].x && z.centre.y==nodes()[meet(i)].y);
        }else{
            assert(z.meetIndex==-1 && z.name[0] && z.road && z.onApproach(z.centre));
            const Road& road=*z.road;
            Street street;
            const int target=i-meetingCount;
            const Node origin=nodes()[meet(0)];
            street.chooseService(target);street.updateRoute(origin);
            assert(street.serviceTarget==target && street.destination<0);
            assert(!street.nav.empty() && street.nav.back()==serviceApproach(target,origin));
            // A waypoint between intersections must stay active until
            // the actual gantry, even after the last graph node.
            street.updateRoute(nodes()[road.a]);
            assert(street.nav.empty() && street.serviceTarget==target);
            street.updateRoute(z.centre);
            assert(street.nav.empty() && street.serviceTarget<0);
            street.chooseService(target);street.choose(1);
            assert(street.serviceTarget<0 && street.destination==1);
            street.chooseService(target);street.returnToMeet(origin);
            assert(street.serviceTarget<0 && street.destination<0);
            assert(!road.curved && !road.elevated);
            const Node t=roadTangent(road,.5);
            const double length=std::hypot(t.x,t.y);
            axis={t.x/length,t.y/length};
            edge=.5*road.width;
            for(int id:{road.a,road.b}){
                const Node p=nodes()[id];
                assert(std::hypot(p.x-z.centre.x,p.y-z.centre.y)>z.radius+20.);
                assert(serviceApproach(i-meetingCount,p)==id);
            }
        }
        const auto point=[&](double along,double offset){
            return Node{z.centre.x+along*axis.x-offset*axis.y,z.centre.y+along*axis.y+offset*axis.x};
        };
        for(double side:{-1.,1.}){
            const Node a=point(-2.*z.radius*side,edge*side),b=point(2.*z.radius*side,edge*side);
            assert(serviceZoneAt(a,deck)==-1 && serviceZoneAt(b,deck)==-1);
            assert(enteredServiceZone(a,b,deck)==i && enteredServiceZone(a,z.centre,deck)==i);
            assert(enteredServiceZone(a,b,!deck)!=i);
            assert(enteredServiceZone(z.centre,b,deck)==-1 && enteredServiceZone(b,a,deck)==i);
            const double miss=(z.radius+.1)*side;
            assert(enteredServiceZone(point(-25.,miss),point(25.,miss),deck)==-1);
        }
    }
    std::printf("Auto repair: %d meets, %d roadside gates, deck isolation, navigation, bidirectional approaches, entry, re-entry and near misses PASS\n",
                meetingCount,roadsideServiceCount);
}
