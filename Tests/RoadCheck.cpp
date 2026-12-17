// Standalone checks for authored topology, not a substitute for UE sweeps.
#include "Roads.h"
#include "RoadSurface.h"
#include "CityScale.h"
#include "ServiceZones.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <set>
using namespace jd;

double distance(Node a, Node b) {return std::hypot(a.x-b.x,a.y-b.y);}
double orient(Node a,Node b,Node c) {
    return (b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
}
bool pointOn(Node a,Node b,Node p) {
    return std::abs(distance(a,p)+distance(p,b)-distance(a,b))<1.e-6;
}
// Each elevated T has two 90-degree turns from either direction. Sweep
// a 4.8 x 2.1 m footprint around tangent quadratic paths in the right lane.
double checkFlyoverTurns(){
    double minimum=1.e6;
    for(const auto join:{northLoopJoin,southLoopJoin}){
        const double branch=join.y==northLoopJoin.y?-1.:1.;
        for(double side:{1.,-1.})for(bool back:{false,true}){
            const Node incoming=back?Node{0.,-branch}:Node{side,0.};
            const Node outgoing=back?Node{-side,0.}:Node{0.,branch};
            const Node pivot{join.x-1.65*(incoming.y+outgoing.y),join.y+1.65*(incoming.x+outgoing.x)};
            for(double trim:{8.,10.,12.})for(int i=0;i<=120;++i){
                const double t=i/120.,u=1.-t,norm=std::hypot(u,t);
                const Node p{pivot.x+trim*(t*t*outgoing.x-u*u*incoming.x),
                             pivot.y+trim*(t*t*outgoing.y-u*u*incoming.y)};
                const Node f{(u*incoming.x+t*outgoing.x)/norm,(u*incoming.y+t*outgoing.y)/norm};
                for(double x:{-2.4,0.,2.4})for(double y:{-1.05,0.,1.05}){
                    const Node sample{p.x+f.x*x-f.y*y,p.y+f.y*x+f.x*y};
                    minimum=std::min(minimum,-bridgeClearance(sample));
                    assert(height(sample.x,sample.y,true)==18. && height(sample.x,sample.y)==0.);
                }
            }
        }
    }
    assert(minimum>.5);
    return minimum;
}
int main(int argc,char** argv) {
    assert(argc==2);
    const auto& pts=nodes();
    std::vector<int> deg(pts.size());
    std::set<std::pair<int,int>> edges;
    double sum=0.,steepest=0.;
    double bridgeLength=0.,peak=0.,bridgeGrade=0.;
    int bridgeEdges=0,bridgeArcs=0,bridgeJoins=0;
    struct Lap {double length=0.,minRadius=1.e6,peak=0.,grade=0.;int count=0;};
    Lap north,south;
    double approachLength=0.,approachGrade=0.;
    int overpasses=0;
    int crossings=0,inside=0,arcEdges=0,tangentJoins=0,shoulderChecks=0;
    const auto& network=roads();
    for (size_t i=0;i<network.size();++i) {
        const auto e=network[i];
        const bool west=e.elevated && e.run!=BridgeRun::East;
        Node a=pts[e.a],b=pts[e.b];
        double d=distance(a,b);
        assert(distance(a,roadPoint(e,0.))<1.e-10 && distance(b,roadPoint(e,1.))<1.e-10);
        if(i>0 && network[i-1].b==e.a && (e.curved || network[i-1].curved)){
            const auto previous=network[i-1];
            const Node u=roadTangent(previous,1.),v=roadTangent(e,0.);
            const double scale=std::hypot(u.x,u.y)*std::hypot(v.x,v.y);
            assert(scale>0. && u.x*v.x+u.y*v.y>0. && std::abs(u.x*v.y-u.y*v.x)<1.e-9*scale);
            if(previous.curved && e.curved)assert(distance(u,v)<1.e-8);
            if(e.elevated){if(e.run==BridgeRun::East)++bridgeJoins;}
            else ++tangentJoins;
        }
        if(e.elevated){
            auto* lap=e.run==BridgeRun::NorthRing?&north:e.run==BridgeRun::SouthRing?&south:nullptr;
            if(e.run==BridgeRun::East){++bridgeEdges;if(e.curved)++bridgeArcs;}
            if(lap){
                const auto& path=loopCourse(lap==&north?northLoopMeet:southLoopMeet);
                assert(e.a==path.at(lap->count) && e.b==path.at(lap->count+1));
                ++lap->count;
                assert(d>12. && d<85.);
            }
            const int samples=int(std::ceil(d*2));
            Node last=a;
            for(int k=0;k<=samples;++k){
                const double t=double(k)/samples;
                const Node p=roadPoint(e,t),v=roadTangent(e,t),slope=groundGradient(p,west);
                const double z=height(p.x,p.y,west);
                if(e.run==BridgeRun::East){
                    bridgeLength+=distance(p,last);
                    peak=std::max(peak,z);bridgeGrade=std::max(bridgeGrade,std::abs(slope.x));
                }else if(lap){
                    lap->length+=distance(p,last);
                    lap->peak=std::max(lap->peak,z);
                    lap->grade=std::max(lap->grade,std::abs(slope.x));
                    assert(z==18. && height(p.x,p.y)==0.);
                    if(e.curved){
                        const auto u=roadTangent(e,0.),w=roadTangent(e,1.);
                        const double cross=std::abs(v.x*(w.y-u.y)-v.y*(w.x-u.x));
                        lap->minRadius=std::min(lap->minRadius,std::pow(std::hypot(v.x,v.y),3.)/cross);
                    }
                }else{
                    approachLength+=distance(p,last);
                    approachGrade=std::max(approachGrade,std::abs(slope.x));
                    assert(z>=0. && z<=18. && height(p.x,p.y)==0.);
                }
                last=p;
                assert((west || std::abs(z-bridgeDeckHeight(p.x))<1.e-6) && slope.y==0.);
                assert(std::abs(slope.x-(height(p.x+.001,p.y,west)-height(p.x-.001,p.y,west))/.002)<.00001);
                for(double sign:{-1.,1.}){
                    const double s=sign*(bridgeHalfWidth-.2)/std::hypot(v.x,v.y);
                    const Node shoulder{p.x-v.y*s,p.y+v.x*s};
                    assert(bridgeClearance(shoulder)<0. && !looseSurface(shoulder.x,shoulder.y));
                    const double target=west?z:bridgeDeckHeight(shoulder.x);
                    assert(std::abs(height(shoulder.x,shoulder.y,west)-target)<1.e-6);
                }
            }
        }else if(e.curved){
            ++arcEdges;
            for(int k=0;k<=10;++k){
                const Node p=roadPoint(e,k*.1),v=roadTangent(e,k*.1);
                assert(!looseSurface(p.x,p.y));
                for(double side:{-1.,1.}){
                    const double scale=side/std::hypot(v.x,v.y);
                    const double w=(e.width*.5+.40)*scale;
                    const double outside=(e.width*.5+.55)*scale;
                    assert(!looseSurface(p.x-v.y*w,p.y+v.x*w));
                    assert(looseSurface(p.x-v.y*outside,p.y+v.x*outside));
                    ++shoulderChecks;
                }
            }
        }
        assert(d>0 && e.width>=6 && e.width<=22);
        assert(edges.emplace(std::min(e.a,e.b),std::max(e.a,e.b)).second);
        ++deg[e.a]; ++deg[e.b];
        sum+=d;
        steepest=std::max(steepest,std::abs(height(a.x,a.y,west)-height(b.x,b.y,west))/d);
        for(auto other:roads()) {
            if (e.a==other.a || e.b==other.a || e.a==other.b || e.b==other.b) continue;
            Node c=pts[other.a],t=pts[other.b];
            if ((orient(a,b,c)*orient(a,b,t)<0 && orient(c,t,a)*orient(c,t,b)<0)
                || pointOn(a,b,c)||pointOn(a,b,t)){
                const bool otherWest=other.elevated && other.run!=BridgeRun::East;
                if(west==otherWest)++crossings;
                else if(west){
                    // Roads through the alleys continue on their own layer.
                    assert(!other.elevated && height(a.x,a.y,true)==18. && height(b.x,b.y,true)==18.);
                    assert(height(c.x,c.y)==0. && height(t.x,t.y)==0.);
                    ++overpasses;
                }
            }
        }
        if(west)continue;
        // Vehicle envelope, four metres wide, sampled every metre.
        for(int j=0;j<=int(d);++j) {
            const auto [x,y]=roadPoint(e,j/d);
            for (auto rect:blocks())
                if (x+2.>rect.left && x-2.<rect.right && y+2.>rect.top && y-2.<rect.bottom) ++inside;
        }
    }
    assert(arcEdges>0 && tangentJoins>arcEdges && !looseSurface(495.,-1430.) && looseSurface(509.,-1430.));
    const auto& junctions=mountainJunctions();
    assert(!junctions.empty());
    for(const auto& joint:junctions)for(int k=0;k<8;++k){
        const double angle=k*.7853981633974483,reach=joint.radius-.01;
        assert(!looseSurface(joint.centre.x+reach*std::cos(angle),joint.centre.y+reach*std::sin(angle)));
    }
    std::vector<int> viaA,viaB;
    auto makeRoute=[&](std::vector<int>& path,std::vector<Node> stops) {
        int src=meet(0); path={src};
        for(auto p:stops) {
            int i=nearest(p.x,p.y); assert(distance(pts[i],p)<.001);
            auto leg=route(src,i); assert(leg.size()>1);
            path.insert(path.end(),leg.begin()+1,leg.end()); src=i;
        }
        assert(src==meet(1));
    };
    makeRoute(viaA,{{0,-220},{158,-220},{158,-905},{340,-905},{340,-1100}});
    makeRoute(viaB,{{-120,0},{-120,-520},{-120,-1100},{340,-1100}});
    for(int i:viaA) for(int j:viaB) assert(i==meet(0)||i==meet(1)||i!=j);
    auto length=[&](const auto& path) {
        double m=0;
        for(size_t i=1;i<path.size();i++) {
            int a=path[i-1],b=path[i];
            assert(edges.count({std::min(a,b),std::max(a,b)}));
            m+=distance(pts[a],pts[b]);
        }
        return m;
    };
    assert(route(-1,0).empty() && route(0,int(pts.size())).empty());
    assert(meet(meetingCount)==-1 && navigationNode(-1)==-1 && navigationNode(destinationCount)==-1);
    assert(bridgeEdges==int(bridgeCourse().size())+1 && bridgeArcs==10 && bridgeJoins==12);
    assert(bridgeLength>640. && bridgeLength<642. && std::abs(peak-7.8)<.001);
    assert(bridgeGrade>.095 && bridgeGrade<.097 && height(1180.,-820.)==0.);
    assert(navigationNode(bridgeDestination)==meet(bridgeMeet) && bridgeCourse().front()==meet(bridgeMeet));
    assert(distance(pts[bridgeCourse().back()],bridgeFinish)<.001);
    assert(route(bridgeCourse().front(),bridgeCourse().back())!=bridgeCourse()); // shortcut through 798
    length(bridgeCourse());
    assert(approachGrade>0.12 && approachGrade<=.125 && overpasses>16);
    for(int id:{northLoopMeet,southLoopMeet}){
        const auto& path=loopCourse(id);
        const auto& stats=id==northLoopMeet?north:south;
        const auto start=id==northLoopMeet?northLoopStart:southLoopStart;
        const auto join=id==northLoopMeet?northLoopJoin:southLoopJoin;
        const auto turn=id==northLoopMeet?northLoopTurn:southLoopTurn;
        const int destination=id==northLoopMeet?northLoopDestination:southLoopDestination;
        assert(stats.count+1==int(path.size()) && path.front()==meet(id) && path.back()==path.front());
        assert(path.front()==navigationNode(destination) && distance(pts[path.front()],start)<.001);
        assert((std::set<int>(path.begin(),path.end()).size()==path.size()-1));
        const int mouth=nearest(turn.x,turn.y,false),merge=nearest(join.x,join.y,true);
        assert(distance(pts[mouth],turn)<.001 && !westNode(mouth));
        assert(distance(pts[merge],join)<.001 && westNode(merge) && deg[merge]==3);
        assert(std::find(path.begin(),path.end(),merge)!=path.end());
        const auto approach=route(meet(0),meet(id));
        const auto gateway=std::find(approach.begin(),approach.end(),mouth);
        assert(gateway!=approach.end() && std::find(gateway,approach.end(),merge)!=approach.end());
        assert(approach[approach.size()-2]==path[path.size()-2]);
        assert(std::all_of(gateway+1,approach.end(),westNode));
        for(double offset:{-6.,0.,6.}){
            bool deck=false;
            const Node from{turn.x,turn.y+offset},to{turn.x-45.,turn.y+offset};
            updateDeck(deck,from,to);
            assert(deck);
            updateDeck(deck,to,from);
            assert(!deck);
        }
        bool deck=false;
        updateDeck(deck,{-440.,turn.y+7.},{-500.,turn.y+7.});
        assert(!deck);
        updateDeck(deck,{-440.,-360.},{-820.,-360.});
        assert(!deck);
        updateDeck(deck,{-455.,turn.y},{-456.,turn.y});
        assert(deck);
        updateDeck(deck,{-456.,turn.y},{-455.,turn.y});
        assert(!deck);
        for(double x:{-455.,-479.,-599.,-623.}){
            const auto left=groundGradient({x-.0001,turn.y},true),right=groundGradient({x+.0001,turn.y},true);
            assert(distance(left,right)<.000001);
            assert(std::abs(height(x-.0001,turn.y,true)-height(x+.0001,turn.y,true))<.000026);
        }
        assert(pts[path[1]].x==start.x && (start.y-join.y)*(pts[path[1]].y-start.y)>0.);
        assert(length(path)>1100. && stats.length<1150. && stats.grade==0. && stats.peak==18.);
        assert(stats.minRadius>26.);
    }
    assert(loopCourse(bridgeMeet).empty() && loopCourse(-1).empty());
    const int gallery=navigationNode(3);
    assert(distance(pts[gallery],{836.,-905.})<.001);
    int entries=0,artEdges=0;
    for(auto edge:roads()){
        if(edge.elevated)continue;
        auto a=pts[edge.a],b=pts[edge.b];
        if(std::max(a.x,b.x)<=690. || std::min(a.y,b.y)< -1400.)continue;
        ++artEdges;
        if(std::min(a.x,b.x)>690.)continue;
        ++entries;
        assert(std::min(a.x,b.x)==690. && a.y==b.y);
        auto inbound=route(a.x==690.?edge.a:edge.b,gallery);
        assert(inbound.size()>1 && pts[inbound[1]].x==754.);
    }
    assert(entries==3 && artEdges==34);
    const int practice=navigationNode(4);
    const int gate=nearest(158,328),junction=nearest(158,308);
    assert(deg[practice]==1 && deg[gate]==2);
    assert(distance(pts[practice],{158.,423.})<.001 && distance(pts[gate],{158.,328.})<.001);
    assert((route(junction,practice)==std::vector<int>{junction,gate,practice}));
    assert((route(practice,junction)==std::vector<int>{practice,gate,junction}));
    assert(driftHalfGate>=9. && driftHalfGate<=11.);
    for(int x=92;x<=224;++x)for(int y=348;y<=493;++y)assert(height(x,y)==0.);
    int pairs=0;
    for(int i=0;i<int(pts.size());i++) {
        assert(i==nearest(pts[i].x,pts[i].y) && i==nearest(pts[i].x,pts[i].y,westNode(i)));
        for (int j=0;j<int(pts.size());j++) {
            auto p=route(i,j);
            assert(!p.empty() && p.front()==i && p.back()==j);
            assert(length(p)+1.e-6>=distance(pts[i],pts[j]));
            ++pairs;
        }
    }
    int firstFrontages=0;
    double firstFrontage=0.,largestShop=0.;
    for(auto parcel:blocks()) {
        const auto plot=buildablePlot(parcel);
        if(!commercialPlot(plot))continue;
        const CommercialLots lots(plot);
        assert(lots.facadeWidth()>=12. && lots.facadeDepth()>=12.);
        largestShop=std::max({largestShop,lots.facadeWidth(),lots.facadeDepth()});
        if(std::abs(plot.bottom+27.)<.01 && (std::abs(plot.left-9.2)<.01 || std::abs(plot.right+9.2)<.01)) {
            assert(lots.rows==2 && lots.facadeDepth()>=28. && lots.facadeDepth()<30.);
            firstFrontages+=lots.rows;
            firstFrontage=lots.facadeDepth();
        }
    }
    assert(firstFrontages==4 && largestShop<=36.000001);
    const auto local=roadMarkings(10.,false), secondary=roadMarkings(15.,false), arterial=roadMarkings(21.,false);
    assert(local.lanesPerDirection==1 && std::abs(local.edge-3.35)<.001);
    assert(secondary.lanesPerDirection==2 && std::abs(secondary.divider(1)-3.35)<.001);
    assert(arterial.lanesPerDirection==3 && std::abs(arterial.divider(2)-6.5)<.001);
    std::cout<<std::fixed<<std::setprecision(1)
       <<"C++20 topology test | metre coordinates | 2D centreline lengths\n"
       <<pts.size()<<" nodes, "<<roads().size()<<" two-way edges, "<<sum<<" m\n"
       <<"798 district: "<<artEdges<<" links via "<<entries<<" independent gates, A to cafe "<<length(route(meet(0),gallery))<<" m\n"
       <<"East bridge: "<<bridgeEdges<<" links, "<<bridgeArcs<<" arcs, "<<bridgeJoins<<" tangent joins, "
       <<bridgeLength<<" m including approaches, "<<peak<<" m peak, max grade "<<100.*bridgeGrade<<"%\n"
       <<"North loop: "<<north.count<<" gates, "<<north.length<<" m, minimum bend radius "<<north.minRadius<<" m\n"
       <<"South loop: "<<south.count<<" gates, "<<south.length<<" m, minimum bend radius "<<south.minRadius<<" m\n"
       <<"West ramps: "<<approachLength<<" m, deck at "<<std::max(north.peak,south.peak)
       <<" m, max grade "<<100.*approachGrade<<"%, "<<overpasses<<" grade-separated crossings\n"
       <<"2 elevated T junctions: 24 turn paths, minimum road-edge margin "<<checkFlyoverTurns()<<" m\n"
       <<"Drift pad via south gate, A to pad "<<length(route(meet(0),practice))<<" m\n"
       <<promenades().size()<<" pedestrian green strips excluded from graph\n"
       <<blocks().size()<<" parcels, "<<std::count(deg.begin(),deg.end(),3)<<" three-way and "
       <<std::count(deg.begin(),deg.end(),4)<<" four-way junctions\n"
       <<pairs<<" reachable ordered pairs (includes self), "<<crossings<<" unconnected crossings\n"
       <<inside<<" parcel overlaps with 4 m centre corridor, max average link grade "<<100*steepest<<"%\n"
       <<arcEdges<<" mountain arcs, "<<tangentJoins<<" tangent joins, "<<shoulderChecks
       <<" paved shoulder checks and "<<junctions.size()<<" paved junctions\n"
       <<"Shortest A to B "<<length(route(meet(0),meet(1)))<<" m, B to C "<<length(route(meet(1),meet(2)))<<" m\n"
       <<"Independent routes from A to B: "<<length(viaA)<<" m east / "<<length(viaB)<<" m west\n"
       <<"Sanlitun retail frontages: "<<firstFrontages<<" at up to "<<firstFrontage<<" m, commercial maximum "
       <<largestShop<<" m; urban lane markings 3.25-3.35 m\n";
    assert(crossings==0 && inside==0 && steepest<=.12501);
    std::ofstream csv(argv[1]);
    csv<<"type,id,x,y,x2,y2,width\n";
    auto line=[&](const char* type,int id,Node a,Node b,double width) {
        csv<<type<<","<<id<<","<<a.x<<","<<a.y<<","<<b.x<<","<<b.y<<","<<width<<"\n";
    };
    int idx=0;
    for(auto p:blocks()) line(p.oldTown ? "hutong":"plot",idx++,{p.left,p.top},{p.right,p.bottom},0);
    idx=0;
    for(auto e:roads()) line("road",idx++,pts[e.a],pts[e.b],e.width);
    idx=0;
    for(auto e:promenades()) line("garden",idx++,pts[e.a],pts[e.b],e.width);
    idx=0;
    for(auto i:viaA) line("east",idx++,pts[i],pts[i],0);
    idx=0;
    for(auto i:viaB) line("west",idx++,pts[i],pts[i],0);
    for(int i:{0,1,2}) {auto p=pts[meet(i)];line("meet",i,p,p,0);}
    line("gallery",3,pts[gallery],pts[gallery],0);
    line("practice",4,pts[practice],pts[practice],2*driftHalfWidth);
    idx=0;
    for(int i:bridgeCourse())line("bridge",idx++,pts[i],pts[i],2*bridgeHalfWidth);
    for(int id:{northLoopMeet,southLoopMeet}){
        idx=0;
        const auto turn=id==northLoopMeet?northLoopTurn:southLoopTurn;
        const auto join=id==northLoopMeet?northLoopJoin:southLoopJoin;
        for(int i:route(nearest(turn.x,turn.y,false),nearest(join.x,join.y,true)))
            line(id==northLoopMeet?"northaccess":"southaccess",idx++,pts[i],pts[i],2*bridgeHalfWidth);
        idx=0;
        for(int i:loopCourse(id))
            line(id==northLoopMeet?"northloop":"southloop",idx++,pts[i],pts[i],2*bridgeHalfWidth);
    }
    idx=0;
    for(const auto& zone:serviceZones())if(zone.meetIndex<0){
        assert(zone.road && zone.radius>0.);
        line("repair",idx++,zone.centre,zone.centre,2.*zone.radius);
    }
    assert(idx==roadsideServiceCount);
    std::cout<<"PASS | Authored geometry only, no UE collision, driving or rendering assertions\n";
}
