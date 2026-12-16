// Standalone checks for authored topology, not a substitute for UE sweeps.
#include "Roads.h"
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
int main(int argc,char** argv) {
    assert(argc==2);
    const auto& pts=nodes();
    std::vector<int> deg(pts.size());
    std::set<std::pair<int,int>> edges;
    double sum=0.,steepest=0.;
    int crossings=0, inside=0;
    for (auto e:roads()) {
        Node a=pts[e.a],b=pts[e.b];
        double d=distance(a,b);
        assert(d>0 && e.width>=6 && e.width<=22);
        assert(edges.emplace(std::min(e.a,e.b),std::max(e.a,e.b)).second);
        ++deg[e.a]; ++deg[e.b];
        sum+=d;
        steepest=std::max(steepest,std::abs(height(a.x,a.y)-height(b.x,b.y))/d);
        for(auto other:roads()) {
            if (e.a==other.a || e.b==other.a || e.a==other.b || e.b==other.b) continue;
            Node c=pts[other.a],t=pts[other.b];
            if ((orient(a,b,c)*orient(a,b,t)<0 && orient(c,t,a)*orient(c,t,b)<0)
                || pointOn(a,b,c)||pointOn(a,b,t)) crossings++;
        }
        // Vehicle envelope, four metres wide, sampled every metre.
        for(int j=0;j<=int(d);++j) {
            double x=a.x+j*(b.x-a.x)/d,y=a.y+j*(b.y-a.y)/d;
            for (auto rect:blocks())
                if (x+2.>rect.left && x-2.<rect.right && y+2.>rect.top && y-2.<rect.bottom) ++inside;
        }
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
    assert(meet(3)==-1 && navigationNode(-1)==-1 && navigationNode(destinationCount)==-1);
    const int gallery=navigationNode(3);
    assert(distance(pts[gallery],{836.,-905.})<.001);
    int entries=0,artEdges=0;
    for(auto edge:roads()){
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
    assert(meet(4)==-1 && deg[practice]==1 && deg[gate]==2);
    assert(distance(pts[practice],{158.,423.})<.001 && distance(pts[gate],{158.,328.})<.001);
    assert((route(junction,practice)==std::vector<int>{junction,gate,practice}));
    assert((route(practice,junction)==std::vector<int>{practice,gate,junction}));
    assert(driftHalfGate>=9. && driftHalfGate<=11.);
    for(int x=92;x<=224;++x)for(int y=348;y<=493;++y)assert(height(x,y)==0.);
    int pairs=0;
    for(int i=0;i<int(pts.size());i++) {
        assert(i==nearest(pts[i].x,pts[i].y));
        for (int j=0;j<int(pts.size());j++) {
            auto p=route(i,j);
            assert(!p.empty() && p.front()==i && p.back()==j);
            assert(length(p)+1.e-6>=distance(pts[i],pts[j]));
            ++pairs;
        }
    }
    std::cout<<std::fixed<<std::setprecision(1)
       <<"C++20 topology test | metre coordinates | 2D centreline lengths\n"
       <<pts.size()<<" nodes, "<<roads().size()<<" two-way edges, "<<sum<<" m\n"
       <<"798 district: "<<artEdges<<" links via "<<entries<<" independent gates, A to cafe "<<length(route(meet(0),gallery))<<" m\n"
       <<"Drift pad via south gate, A to pad "<<length(route(meet(0),practice))<<" m\n"
       <<promenades().size()<<" pedestrian green strips excluded from graph\n"
       <<blocks().size()<<" parcels, "<<std::count(deg.begin(),deg.end(),3)<<" three-way and "
       <<std::count(deg.begin(),deg.end(),4)<<" four-way junctions\n"
       <<pairs<<" reachable ordered pairs (includes self), "<<crossings<<" unconnected crossings\n"
       <<inside<<" parcel overlaps with 4 m centre corridor, max grade "<<100*steepest<<"%\n"
       <<"Shortest A to B "<<length(route(meet(0),meet(1)))<<" m, B to C "<<length(route(meet(1),meet(2)))<<" m\n"
       <<"Independent routes from A to B: "<<length(viaA)<<" m east / "<<length(viaB)<<" m west\n";
    assert(crossings==0 && inside==0 && steepest<.08001);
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
    std::cout<<"PASS | Graph geometry only, no UE collision, driving or rendering assertions\n";
}
