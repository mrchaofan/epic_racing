#include "Roads.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <utility>

namespace jd {
namespace {
using Link = std::pair<double,int>;
struct Network {
    std::vector<Node> points;
    std::vector<Road> edges, greens;
    std::vector<Block> plots;
    std::vector<std::vector<Link>> neighbours;
    int meets[3] = {};
    int artCafe=-1,practice=-1;
    int vertex(double x,double y) {
        for (int i=0; i<int(points.size()); ++i)
            if (points[i].x==x && points[i].y==y) return i;
        points.push_back({x,y});
        return int(points.size())-1;
    }
    void connect(Node a, Node b, double width, bool open=true) {
        (open ? edges:greens).push_back({vertex(a.x,a.y),vertex(b.x,b.y),width});
    }
    // Quarter the large blocks into narrow alleys in the west. Shared edges are
    // generated once. Longitudinal gaps create T junctions and force route choices.
    void district(std::vector<double> xs,std::vector<double> ys,bool old) {
        auto wX=[&](double x){
            if (x==-440 || x==158 || x==495) return 21.;
            if (old) return x==-850 ? 11.:6.;
            if (x==-120 || x==690) return 15.;
            return 10.;
        };
        auto wY=[&](double y){
            if (old) return (y==-520 || y==132 || y==-220) ? 11.:6.;
            if (y==-520 || y==-905 || y==-1250 || y==132) return 21.;
            if (y==0 || y==-1100) return 10.;
            return 15.;
        };
        for (int i=0; i<int(xs.size()); ++i) {
            for(int j=0; j<int(ys.size()); ++j) {
                double x=xs[i], y=ys[j];
                if (i) connect({xs[i-1],y},{x,y},wY(y),
                   !(y==-114 && x==495) && !(y==-360 && x==-120) &&
                   !(y==-740 && x==0) && !(y==-1250 && x==-260) &&
                   !(old && (i+2*j)%7==0 && j && j+1<int(ys.size())));
                if (j && !(old && x==-440)) connect({x,ys[j-1]},{x,y},wX(x),
                    !(x==-260 && (y==-360 || y==-1100)) &&
                    !(x==0 && (y==-740 || y==308)) && !(x==340 && y==-220) &&
                    !(old && (2*i+j)%8==1 && i));
                if (i && j) {
                    double outset = old ? 1.3:4.2;
                    plots.push_back({xs[i-1]+wX(xs[i-1])*.5+outset, ys[j-1]+wY(ys[j-1])*.5+outset,
                                     x-wX(x)*.5-outset,y-wY(y)*.5-outset,old});
                }
            }
        }
    }
    // Each switchback is rounded with a tangent quadratic between consecutive legs.
    void mountain(std::vector<Node> path,double width) {
        Node last=path.front();
        for (int i=1; i+1<int(path.size()); ++i) {
            Node p=path[i];
            auto trim=[&](Node q) {
                double f=std::min(.43,53./std::hypot(q.x-p.x,q.y-p.y));
                return Node{p.x+(q.x-p.x)*f,p.y+(q.y-p.y)*f};
            };
            Node a=trim(path[i-1]),b=trim(path[i+1]);
            for (int k=0;k<=5;++k) {
                const double t=k*.2, f=1.-t;
                Node next{a.x*f*f+2*t*f*p.x+b.x*t*t,a.y*f*f+2*t*f*p.y+b.y*t*t};
                connect(last,next,width);
                last=next;
            }
        }
        connect(last,path.back(),width);
    }
    Network() {
        meets[0]=vertex(0,0);
        meets[1]=vertex(340,-1100);
        meets[2]=vertex(690,-2790);
        district({-440,-260,-120,0,158,340,495,690},
                 {-1400,-1250,-1100,-905,-740,-520,-360,-220,-114,0,132,308},false);
        district({-850,-772,-691,-604,-535,-440},{-520,-360,-220,-114,0,132},true);
        mountain({{495,-1400},{495,-1500},{822,-1590},{818,-1675},{426,-1770},{405,-1850},
                  {681,-1890},{681,-1970},{225,-2040},{207,-2120},{543,-2260},{553,-2470},
                  {690,-2550},{690,-2650}},10);
        mountain({{-120,-1400},{-120,-1510},{67,-1590},{-210,-1750},{127,-1860},{-102,-2010},
                  {-200,-2190},{-97,-2360},{244,-2380},{417,-2570},{510,-2650}},13);
        connect({510,-2650},{510,-2790},12);
        connect({510,-2790},{690,-2790},12);
        connect({690,-2650},{690,-2790},12);
        // Append the factory district after the race network so all existing
        // lap checkpoints and the order of equal-distance routes stay stable.
        // Three access streets, an east service lane and a narrower alley.
        for(int j=0;j<5;++j)for(int i=0;i<4;++i){
            const Node corner{artX[i],artY[j]};
            if(i>0) connect({artX[i-1],artY[j]},corner,j==2?11.:(j==1?7.5:9.));
            else if(j%2==0)connect({690.,artY[j]},corner,j==2?11.:9.);
            if(j>0)connect({artX[i],artY[j-1]},corner,i==1?10.:(i==3?7.5:9.));
        }
        artCafe=vertex(artX[1],artY[2]);
        // Service access only. Keep the junction and the gate in the route
        // so a path back to town always leads through the wall opening.
        connect({driftGate.x,308.},driftGate,12.);
        connect(driftGate,driftPad,12.);
        practice=vertex(driftPad.x,driftPad.y);
        neighbours.resize(points.size());
        for (auto e:edges) {
            const Node a=points[e.a], b=points[e.b];
            const double d=std::hypot(b.x-a.x,b.y-a.y);
            neighbours[e.a].push_back({d,e.b}); neighbours[e.b].push_back({d,e.a});
        }
    }
};
const Network& network() { static const Network graph; return graph; }
}
const std::vector<Node>& nodes(){ return network().points; }
const std::vector<Road>& roads(){ return network().edges; }
const std::vector<Block>& blocks(){ return network().plots; }
const std::vector<Road>& promenades(){ return network().greens; }
int meet(int i) { return (i>=0 && i<3) ? network().meets[i] : -1; }
int navigationNode(int i){return i==4?network().practice:i==3?network().artCafe:meet(i);}
double height(double,double y) { return std::clamp((-y-1400.)*.08,0.,100.); }
int nearest(double x,double y) {
    double best=std::numeric_limits<double>::max();
    int which=-1;
    const auto& pts=nodes();
    for (int i=0; i<int(pts.size()); ++i) {
        double dx=x-pts[i].x,dy=y-pts[i].y,d2=dx*dx+dy*dy;
        if (d2<best) { best=d2; which=i; }
    }
    return which;
}
std::vector<int> route(int from,int to) {
    const int count=int(nodes().size());
    if (from<0 || from>=count || to<0 || to>=count) return {};
    const auto& links=network().neighbours;
    std::vector<double> cost(count,std::numeric_limits<double>::max());
    std::vector<int> parent(count,-1);
    std::priority_queue<Link,std::vector<Link>,std::greater<Link>> queue;
    cost[from]=0;
    queue.push({0,from});
    while (!queue.empty()) {
        auto [d,i]=queue.top(); queue.pop();
        if (i==to) break;
        if (d>cost[i]) continue;
        for (auto [len,j]:links[i]) if (d+len<cost[j]) {
            parent[j]=i; cost[j]=d+len; queue.push({d+len,j});
        }
    }
    if (from!=to && parent[to]<0) return {};
    std::vector<int> path;
    for(int i=to;i!=-1;i=parent[i]) path.push_back(i);
    std::reverse(path.begin(),path.end());
    return path;
}
}
