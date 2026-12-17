#include "Roads.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <utility>

namespace jd {
namespace {
using Link = std::pair<double,int>;
constexpr double rampStart=1064., rampEnd=1186., deckLevel=7.8;
constexpr double bridgeOuterX=1260.;
constexpr double westGateX=-455.,westLevel=18.;
Node bezier(Node a,Node c,Node b,double t){
    const double f=1.-t;
    return {a.x*f*f+2.*t*f*c.x+b.x*t*t,a.y*f*f+2.*t*f*c.y+b.y*t*t};
}
Node bezierTangent(Node a,Node c,Node b,double t){
    return {2.*((1.-t)*(c.x-a.x)+t*(b.x-c.x)),2.*((1.-t)*(c.y-a.y)+t*(b.y-c.y))};
}
struct Network {
    std::vector<Node> points;
    std::vector<Road> edges, greens;
    std::vector<Block> plots;
    std::vector<std::vector<Link>> neighbours;
    std::vector<int> bridge,northLoop,southLoop;
    int meets[meetingCount] = {};
    int artCafe=-1,practice=-1,firstWest=-1;
    int vertex(double x,double y) {
        for (int i=0; i<int(points.size()); ++i)
            if (points[i].x==x && points[i].y==y) return i;
        points.push_back({x,y});
        return int(points.size())-1;
    }
    void connect(Node a, Node b, double width, bool open=true, bool elevated=false) {
        (open ? edges:greens).push_back({vertex(a.x,a.y),vertex(b.x,b.y),width,false,{},elevated});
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
    // Each corner is rounded with a tangent quadratic between consecutive legs.
    void rounded(std::vector<Node> path,double width,bool elevated=false,double radius=53.,int divisions=5) {
        Node last=path.front();
        const auto straight=[&](Node a,Node b){
            // Keep the timing gates useful on the long, fast approach to a bend.
            const int spans=elevated ? std::max(1,int(std::ceil(std::hypot(b.x-a.x,b.y-a.y)/85.))) : 1;
            Node previous=a;
            for(int j=1;j<=spans;++j){
                const double f=double(j)/spans;
                const Node next{std::lerp(a.x,b.x,f),std::lerp(a.y,b.y,f)};
                connect(previous,next,width,true,elevated);
                previous=next;
            }
        };
        for (int i=1; i+1<int(path.size()); ++i) {
            Node p=path[i];
            auto trim=[&](Node q) {
                double f=std::min(.43,radius/std::hypot(q.x-p.x,q.y-p.y));
                return Node{p.x+(q.x-p.x)*f,p.y+(q.y-p.y)*f};
            };
            Node a=trim(path[i-1]),b=trim(path[i+1]);
            const double step=1./divisions;
            for (int k=0;k<=divisions;++k) {
                const double t=k*step;
                const Node next=bezier(a,p,b,t);
                if(k==0)straight(last,next);
                else {
                    // The existing navigation vertices are endpoints of exact
                    // sub-arcs. De Casteljau's middle point is half a local
                    // derivative from the first endpoint.
                    const double from=(k-1)*step,halfStep=.5*(t-from);
                    const Node tangent=bezierTangent(a,p,b,from);
                    const Node control{last.x+halfStep*tangent.x,last.y+halfStep*tangent.y};
                    edges.push_back({vertex(last.x,last.y),vertex(next.x,next.y),width,true,control,elevated});
                }
                last=next;
            }
        }
        straight(last,path.back());
    }
    // Each access road ends at a T on the near straight. The racing line
    // stays tangent through that junction and continues across the line.
    void circuit(int id,BridgeRun access,BridgeRun ring,Node from,std::vector<Node> path,
                 std::vector<int>& lap){
        const auto start=path.front(),join=path.back();
        auto begin=edges.size();
        rounded({from,{join.x,from.y},join},2.*bridgeHalfWidth,true);
        for(;begin<edges.size();++begin)edges[begin].run=access;
        meets[id]=vertex(start.x,start.y);
        lap.push_back(meets[id]);
        rounded(path,2.*bridgeHalfWidth,true,72.,6);
        rounded({join,{start.x,join.y},start},2.*bridgeHalfWidth,true,72.,6);
        for(;begin<edges.size();++begin){
            edges[begin].run=ring;
            lap.push_back(edges[begin].b);
        }
    }
    Network() {
        meets[0]=vertex(0,0);
        meets[1]=vertex(340,-1100);
        meets[2]=vertex(690,-2790);
        district({-440,-260,-120,0,158,340,495,690},
                 {-1400,-1250,-1100,-905,-740,-520,-360,-220,-114,0,132,308},false);
        district({-850,-772,-691,-604,-535,-440},{-520,-360,-220,-114,0,132},true);
        rounded({{495,-1400},{495,-1500},{822,-1590},{818,-1675},{426,-1770},{405,-1850},
                  {681,-1890},{681,-1970},{225,-2040},{207,-2120},{543,-2260},{553,-2470},
                  {690,-2550},{690,-2650}},10);
        rounded({{-120,-1400},{-120,-1510},{67,-1590},{-210,-1750},{127,-1860},{-102,-2010},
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
        // A dedicated course above the art district's east-side service belt.
        // Both ramps connect at ground level through different wall openings.
        connect(bridgeEntrance,bridgeStart,2.*bridgeHalfWidth,true,true);
        meets[bridgeMeet]=vertex(bridgeStart.x,bridgeStart.y);
        bridge.push_back(meets[bridgeMeet]);
        const auto firstBridgeEdge=edges.size();
        rounded({bridgeStart,{bridgeOuterX,bridgeStart.y},{bridgeOuterX,bridgeFinish.y},bridgeFinish},
                2.*bridgeHalfWidth,true);
        for(auto i=firstBridgeEdge;i<edges.size();++i)bridge.push_back(edges[i].b);
        connect(bridgeFinish,bridgeExit,2.*bridgeHalfWidth,true,true);
        // Only the two ramp mouths share nodes with the ground street grid.
        firstWest=int(points.size());
        circuit(northLoopMeet,BridgeRun::NorthAccess,BridgeRun::NorthRing,northLoopTurn,
                {northLoopStart,{-811.,-206.},{-477.,-206.},{-477.,-391.},
                 {-552.,-494.},northLoopJoin},northLoop);
        circuit(southLoopMeet,BridgeRun::SouthAccess,BridgeRun::SouthRing,southLoopTurn,
                {southLoopStart,{-811.,-167.},{-466.,-167.},{-514.,-25.},
                 {-466.,111.},southLoopJoin},southLoop);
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
Node roadPoint(const Road& edge,double t){
    const auto a=nodes()[edge.a],b=nodes()[edge.b];
    return edge.curved ? bezier(a,edge.control,b,t):Node{std::lerp(a.x,b.x,t),std::lerp(a.y,b.y,t)};
}
Node roadTangent(const Road& edge,double t){
    const auto a=nodes()[edge.a],b=nodes()[edge.b];
    return edge.curved ? bezierTangent(a,edge.control,b,t):Node{b.x-a.x,b.y-a.y};
}
const std::vector<MountainJunction>& mountainJunctions(){
    static const auto junctions=[] {
        struct Join { Node first{}; double radius=0.; int degree=0; bool turns=false; };
        const auto& points=nodes();
        std::vector<Join> joins(points.size());
        auto classify=[&](int id,Node tangent,double radius){
            auto& join=joins[id];
            const double norm=std::hypot(tangent.x,tangent.y);
            const Node outward{tangent.x/norm,tangent.y/norm};
            if(++join.degree==1)join.first=outward;
            else join.turns=join.degree>=3 || outward.x*join.first.x+outward.y*join.first.y>-.9998;
            join.radius=std::max(join.radius,radius);
        };
        for(const auto& edge:roads()){
            if((points[edge.a].y+points[edge.b].y)*.5>=-1400.)continue;
            const double radius=edge.width*.5+.45;
            const Node last=roadTangent(edge,1.);
            classify(edge.a,roadTangent(edge,0.),radius);
            classify(edge.b,{-last.x,-last.y},radius);
        }
        std::vector<MountainJunction> result;
        for(size_t i=0;i<points.size();++i)if(joins[i].turns)
            result.push_back({points[i],joins[i].radius});
        return result;
    }();
    return junctions;
}
int meet(int i) { return (i>=0 && i<meetingCount) ? network().meets[i] : -1; }
int navigationNode(int i){
    if(i==3)return network().artCafe;
    if(i==4)return network().practice;
    return meet(i>=bridgeDestination?bridgeMeet+i-bridgeDestination:i);
}
const std::vector<int>& bridgeCourse(){return network().bridge;}
const std::vector<int>& loopCourse(int meetId){
    static const std::vector<int> empty;
    if(meetId==northLoopMeet)return network().northLoop;
    if(meetId==southLoopMeet)return network().southLoop;
    return empty;
}
double bridgeDeckHeight(double x){
    const double t=std::clamp((x-rampStart)/(rampEnd-rampStart),0.,1.);
    return deckLevel*t*t*(3.-2.*t);
}
double bridgeClearance(Node p){
    struct Span {Node a,d; double scale;};
    static const auto spans=[] {
        std::vector<Span> result;
        for(const auto& edge:roads()){
            if(!edge.elevated)continue;
            const int divisions=edge.curved?5:1;
            Node a=roadPoint(edge,0.);
            for(int i=1;i<=divisions;++i){
                const Node b=roadPoint(edge,double(i)/divisions),d{b.x-a.x,b.y-a.y};
                result.push_back({a,d,1./(d.x*d.x+d.y*d.y)});
                a=b;
            }
        }
        return result;
    }();
    double best=std::numeric_limits<double>::infinity();
    for(const auto& span:spans){
        const double x=p.x-span.a.x,y=p.y-span.a.y;
        const double t=std::clamp((x*span.d.x+y*span.d.y)*span.scale,0.,1.);
        const double dx=x-t*span.d.x,dy=y-t*span.d.y;
        best=std::min(best,dx*dx+dy*dy);
    }
    return std::sqrt(best)-bridgeHalfWidth;
}
double bridgeDrivingLimit(double x){
    // Leave braking distance before the two curved sections at the east end.
    return std::clamp(14.5+(1203.-x)*.22,14.5,26.7);
}
namespace {
bool onBridge(Node p){
    constexpr double margin=bridgeHalfWidth+1.2;
    // Keep the elevation solid underneath the rails and a car's overhang.
    return p.x>rampStart && p.x<bridgeOuterX+margin && p.y>bridgeFinish.y-margin &&
           p.y<bridgeStart.y+margin && bridgeClearance(p)<1.2;
}
double terrainHeight(double y){return std::clamp((-y-1400.)*.08,0.,100.);}
}
// The two approach straights climb before the turn. Quadratic easements
// meet the constant grade and the level ends with continuous pitch.
namespace {
struct WestProfile { double z, grade; };
WestProfile westProfile(Node p){
    if(p.y>=-560. && p.y<=175.)return {westLevel,0.};
    constexpr double length=168.,ease=24.,grade=westLevel/(length-ease);
    const double d=std::clamp(westGateX-p.x,0.,length);
    if(d<ease)return {grade*d*d/(2.*ease),-grade*d/ease};
    if(d>length-ease){
        const double remaining=length-d;
        return {westLevel-grade*remaining*remaining/(2.*ease),-grade*remaining/ease};
    }
    return {grade*(d-.5*ease),-grade};
}
}
void updateDeck(bool& westDeck,Node from,Node to){
    if((from.x<westGateX)==(to.x<westGateX))return;
    const double y=std::lerp(from.y,to.y,(westGateX-from.x)/(to.x-from.x));
    for(const auto turn:{northLoopTurn,southLoopTurn})
        if(std::abs(y-turn.y)<=bridgeHalfWidth)westDeck=to.x<westGateX;
}
bool westNode(int nodeId){return nodeId>=network().firstWest && nodeId<int(nodes().size());}
double height(double x,double y,bool westDeck){
    if(westDeck)return westProfile({x,y}).z;
    return onBridge({x,y})?bridgeDeckHeight(x):terrainHeight(y);
}
Node groundGradient(Node p,bool westDeck){
    if(westDeck)return {westProfile(p).grade,0.};
    if(onBridge(p)){
        const double t=std::clamp((p.x-rampStart)/(rampEnd-rampStart),0.,1.);
        return {6.*deckLevel*t*(1.-t)/(rampEnd-rampStart),0.};
    }
    // As before, average across the wheelbase at both ends of the mountain grade.
    return {0.,(terrainHeight(p.y+1.4)-terrainHeight(p.y-1.4))/2.8};
}
namespace {
int nearestIn(double x,double y,int first,int end) {
    double best=std::numeric_limits<double>::max();
    int which=-1;
    const auto& pts=nodes();
    for (int i=first; i<end; ++i) {
        double dx=x-pts[i].x,dy=y-pts[i].y,d2=dx*dx+dy*dy;
        if (d2<best) { best=d2; which=i; }
    }
    return which;
}
}
int nearest(double x,double y){return nearestIn(x,y,0,int(nodes().size()));}
int nearest(double x,double y,bool westDeck){
    const int boundary=network().firstWest;
    return westDeck?nearestIn(x,y,boundary,int(nodes().size())):nearestIn(x,y,0,boundary);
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
