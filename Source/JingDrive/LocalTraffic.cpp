#include "Street.h"
#include "Crash.h"
#include <algorithm>
#include <limits>

namespace jd {
namespace {
Node operator+(Node a,Node b){return {a.x+b.x,a.y+b.y};}
Node operator-(Node a,Node b){return {a.x-b.x,a.y-b.y};}
Node operator*(Node a,double amount){return {a.x*amount,a.y*amount};}
double dot(Node a,Node b){return a.x*b.x+a.y*b.y;}
double cross(Node a,Node b){return a.x*b.y-a.y*b.x;}
Node right(Node a){return {-a.y,a.x};}
Node facing(double yaw){return {std::cos(yaw),std::sin(yaw)};}

struct Lane {
    int from,to;
    double width,length;
    Node start,end,heading;

    Node centre(double s,int slot) const {
        const bool outer=slot%3==0;
        const double offset=outer && width>=14.?4.9:std::min(1.65,width*.26);
        return start+heading*s+right(heading)*offset;
    }
    double limit() const {return width>=14.?14.:width<8.?7.:11.;}
};

struct TrafficNetwork {
    struct Bay {int lane;double at;bool westDeck;};
    std::vector<Lane> lanes;
    std::vector<std::vector<int>> leaving;
    std::vector<Bay> bays;

    TrafficNetwork():leaving(nodes().size()){
        std::vector<Road> through;
        for(const auto& road:roads()){
            const Node a=place(road.a),b=place(road.b);
            if(std::max(a.y,b.y)>=driftGate.y)continue;
            through.push_back(road);
        }
        // Exclude access spurs which would require a U-turn in live traffic.
        for(;;){
            std::vector<int> degree(nodes().size());
            for(const auto& road:through){++degree[road.a];++degree[road.b];}
            const auto oldSize=through.size();
            std::erase_if(through,[&](const Road& road){return degree[road.a]<2 || degree[road.b]<2;});
            if(oldSize==through.size())break;
        }
        auto add=[&](int from,int to,double width){
            const Node a=place(from),b=place(to);
            const double length=dist(a,b);
            if(length<.01)return;
            const int id=int(lanes.size());
            leaving[from].push_back(id);
            lanes.push_back({from,to,width,length,a,b,(b-a)*(1./length)});
            const int count=std::clamp(int(length/36.),1,6);
            for(int j=0;j<count;++j){
                const double at=length*(j+.5)/count;
                if(at<14. || length-at<14.)continue;
                bool deck=westNode(from);
                updateDeck(deck,a,lanes.back().centre(at,1));
                bays.push_back({id,at,deck});
            }
        };
        for(const auto& road:through){add(road.a,road.b,road.width);add(road.b,road.a,road.width);}
    }
};

const TrafficNetwork& trafficNetwork(){
    static const TrafficNetwork graph;
    return graph;
}
}

void Street::enableTraffic(){
    if(localTraffic)return;
    localTraffic=true;
    for(int i=firstCivilian;i<localFleet;++i){cars[i]=Bot{};cars[i].visible=false;}
}

int Street::nextTrafficLane(int id,Node player){
    const auto& graph=trafficNetwork();
    const auto& lane=graph.lanes[id];
    int selected=-1;
    double score=-std::numeric_limits<double>::infinity();
    for(int option:graph.leaving[lane.to]){
        const auto& next=graph.lanes[option];
        if(next.to==lane.from)continue;
        trafficSeed=trafficSeed*1664525u+1013904223u;
        const double variation=double(trafficSeed>>8)/16777216.;
        const double toward=std::clamp((dist(lane.end,player)-dist(next.end,player))/120.,-1.,1.);
        const double priority=.31*dot(lane.heading,next.heading)+.16*toward+.60*variation;
        if(priority>score){score=priority;selected=option;}
    }
    return selected;
}

void Street::refreshTraffic(Node player,Node view,double speed,const std::function<bool(Node,bool)>& sheltered){
    if(!localTraffic)return;
    const bool initial=!sheltered;
    if(!initial)for(int i=firstCivilian;i<localFleet;++i){
        auto& car=cars[i];
        if(!car.visible)continue;
        const double away=dist(player,car.p);
        const double recycle=car.westDeck==westDeck?225.:135.;
        if(away>drawDistance+20. || (away>recycle && sheltered(car.p,car.westDeck)))car.visible=false;
    }
    if(std::all_of(cars.begin()+firstCivilian,cars.end(),[](const Bot& car){return car.visible;}))return;

    const auto& graph=trafficNetwork();
    const double minimum=initial?24.:std::clamp(42.+speed*1.8,52.,145.);
    const double ideal=initial?74.:std::min(190.,106.+1.65*speed);
    struct Candidate {int index;double score;};
    std::vector<Candidate> candidates;
    for(int i=0;i<int(graph.bays.size());++i){
        const auto& bay=graph.bays[i];
        const auto& lane=graph.lanes[bay.lane];
        const Node delta=lane.centre(bay.at,1)-player;
        const double away=std::hypot(delta.x,delta.y);
        if(away<minimum || away>(initial?255.:drawDistance+120.))continue;
        const double front=dot(delta,view)/away;
        const double oncoming=std::max(0.,-dot(lane.heading,view))*std::max(0.,front);
        // Prefer the part of the network the player is travelling into,
        // with enough variety to fill cross streets and the opposing lane.
        const double spread=double((std::uint32_t(i)*2654435761u+trafficSeed)>>26)*.22;
        const double score=std::abs(away-ideal)-45.*front-3.*oncoming+spread+(bay.westDeck==westDeck?0.:62.);
        candidates.push_back({i,score});
    }
    std::sort(candidates.begin(),candidates.end(),[](Candidate a,Candidate b){return a.score<b.score;});

    int spawned=0,visibilityQueries=0;
    for(auto candidate:candidates){
        auto slot=std::find_if(cars.begin()+firstCivilian,cars.end(),[](const Bot& car){return !car.visible;});
        if(slot==cars.end() || (!initial && spawned>=4))break;
        const auto& bay=graph.bays[candidate.index];
        const auto& lane=graph.lanes[bay.lane];
        const int id=int(slot-cars.begin());
        const Node p=lane.centre(bay.at,id);
        const double away=dist(player,p);
        if(away<minimum)continue;
        if(std::any_of(cars.begin(),cars.end(),[&](const Bot& car){
            return car.visible && dist(p,car.p)<19. && sameLevel(p,bay.westDeck,car.p,car.westDeck);
        }))continue;
        // Avoid spawning on the starting grid. Existing traffic can drive
        // through it, including both directions of the elevated road.
        bool onGrid=false;
        for(int site=0;site<meetingCount;++site)
            onGrid|=westNode(meet(site))==bay.westDeck && dist(p,place(meet(site)))<26.;
        if(onGrid)continue;
        if(!initial && away<=drawDistance+14.){
            if(visibilityQueries>=56)continue;
            ++visibilityQueries;
            if(!sheltered(p,bay.westDeck))continue;
        }
        std::uint32_t serial=slot->spawnSerial+1;
        *slot=Bot{};
        slot->spawnSerial=serial;
        slot->p=p;
        slot->westDeck=bay.westDeck;
        slot->yaw=std::atan2(lane.heading.y,lane.heading.x);
        slot->speed=lane.limit()*(.67+.042*(id%6));
        trafficRoutes[id-firstCivilian]={bay.lane,nextTrafficLane(bay.lane,player)};
        ++spawned;
    }
}

void Street::driveTraffic(double dt,Node player,Node playerVelocity){
    const auto& graph=trafficNetwork();
    const double playerSpeed=std::hypot(playerVelocity.x,playerVelocity.y);
    for(int i=firstCivilian;i<localFleet;++i){
        auto& car=cars[i];
        if(!car.visible || car.recover(dt))continue;
        auto& trip=trafficRoutes[i-firstCivilian];
        if(trip.lane<0 || trip.next<0)continue;
        const auto* lane=&graph.lanes[trip.lane];
        const auto* next=&graph.lanes[trip.next];
        // Aim a few metres ahead of the front axle. Join the two right-hand
        // lanes with a tangent curve inside a junction.
        double travel=dot(car.p-lane->start,lane->heading);
        double turn=std::abs(std::atan2(cross(lane->heading,next->heading),dot(lane->heading,next->heading)));
        double trim=std::min({9.,.37*lane->length,.37*next->length});
        Node entry=lane->centre(lane->length-trim,i),exit=next->centre(trim,i);
        const bool passed=turn<.09?travel>=lane->length:
            travel>lane->length-trim && dot(car.p-exit,next->heading)>=-.35;
        if(passed){
            trip={trip.next,nextTrafficLane(trip.next,player)};
            if(trip.next<0)continue;
            lane=&graph.lanes[trip.lane];next=&graph.lanes[trip.next];
            travel=dot(car.p-lane->start,lane->heading);
            turn=std::abs(std::atan2(cross(lane->heading,next->heading),dot(lane->heading,next->heading)));
            trim=std::min({9.,.37*lane->length,.37*next->length});
            entry=lane->centre(lane->length-trim,i);exit=next->centre(trim,i);
        }
        const double look=3.7+.23*car.speed;
        const double left=lane->length-travel;
        double limit=lane->limit()*(.83+.041*(i%6))*car.damage.power;
        Node aim=lane->centre(travel+look,i);
        if(turn>=.09){
            const double bend=std::clamp(std::sqrt(3.4*trim/std::max(.14,turn)),3.7,10.);
            limit=std::min(limit,std::sqrt(bend*bend+5.6*std::max(0.,left-trim)));
            if(left-trim<look){
                const Node endIn=lane->centre(lane->length,i),endOut=next->centre(0.,i);
                const double tangent=cross(lane->heading,next->heading);
                const Node middle=std::abs(tangent)>.16?endIn+lane->heading*
                    std::clamp(cross(endOut-endIn,next->heading)/tangent,-trim,trim):
                    (endIn+endOut)*.5;
                const Node span=exit-entry;
                const double t=std::clamp(dot(car.p-entry,span)/std::max(1.,dot(span,span))+
                    look/std::max(1.,dist(entry,exit)),0.,1.);
                const double f=1.-t;
                aim=entry*(f*f)+middle*(2.*t*f)+exit*(t*t);
                if(t>=1.)aim=aim+next->heading*(.55*look);
            }
        }

        const Node nose=facing(car.yaw);
        const auto follow=[&](Node q,Node velocity){
            const Node delta=q-car.p;
            const double along=dot(delta,nose);
            if(along<=0. || along>25. || std::abs(cross(nose,delta))>2.0)return;
            const double lead=std::max(0.,dot(velocity,nose));
            const double usable=std::max(0.,along-5.7);
            limit=std::min({limit,std::sqrt(lead*lead+5.1*usable),lead+.72*usable});
        };
        // Follow a slower vehicle in this lane. A player crossing the
        // junction or driving into oncoming traffic has no priority.
        if((playerSpeed<1. || dot(playerVelocity,nose)>.82*playerSpeed) &&
           sameLevel(player,westDeck,car.p,car.westDeck))follow(player,playerVelocity);
        const bool approaching=graph.leaving[lane->to].size()>2 && left>=3.6 && left<=23.;
        const auto yieldAtJunction=[&]{
            const double approach=std::max(0.,left-7.);
            limit=std::min({limit,approach*1.2,std::sqrt(10.8*approach)});
        };
        for(int j=0;j<localFleet;++j){
            const auto& other=cars[j];
            if(j==i || !other.visible)continue;
            if(std::abs(other.p.x-car.p.x)>26. || std::abs(other.p.y-car.p.y)>26.)continue;
            if(!sameLevel(car.p,car.westDeck,other.p,other.westDeck))continue;
            const Node velocity=facing(other.yaw)*other.speed;
            follow(other.p,velocity);
            // Yield while approaching an occupied junction. A car already
            // committed enters first, then the closer approach or lower slot.
            if(!approaching)continue;
            const double otherGap=dist(other.p,lane->end);
            const Node toJunction=lane->end-other.p;
            const double alignment=dot(facing(other.yaw),lane->heading);
            const bool crossing=std::abs(alignment)<.82 || (alignment<-.82 && cross(lane->heading,next->heading)<-.17);
            const bool arriving=crossing && otherGap<18. && dot(velocity,toJunction)>0.;
            if(otherGap<4.8 || (arriving && (otherGap+.8<left || (std::abs(otherGap-left)<.8 && j<i))))
                yieldAtJunction();
        }
        const double error=wrap(bearing(car.p,aim)-car.yaw);
        if(std::abs(error)>.74)limit=std::min(limit,4.1);
        const double oldSpeed=car.speed;
        car.speed+=std::clamp(limit-car.speed,-6.4*dt,2.55*dt*car.damage.power);
        car.braking=oldSpeed-car.speed>.8*dt;
        if(car.speed<=0.)continue;
        const double yawRate=std::clamp(8.9/std::max(1.,car.speed),.47,1.65);
        const double steer=std::clamp(error,-yawRate*dt,yawRate*dt)*std::min(car.damage.steering[0],car.damage.steering[1])*
            std::min(1.,car.speed/2.5);
        const double step=car.speed*dt;
        const Node movement=facing(car.yaw+steer)*step;
        double clearance=1.;
        // The close-range guard uses the same outlines as the impact solver,
        // including while cars pass diagonally through a junction.
        const auto hull=[](int id){return id==0?1:id<firstCivilian?12:civilianModel(id);};
        const crash::Body body{car.p,{},car.yaw,0.,0.,1.,hull(i)};
        for(int j=0;j<localFleet;++j){
            const auto& other=cars[j];
            if(j==i || !other.visible || std::abs(car.p.x-other.p.x)>5.6 || std::abs(car.p.y-other.p.y)>5.6)continue;
            if(!sameLevel(car.p,car.westDeck,other.p,other.westDeck))continue;
            const crash::Body obstacle{other.p,{},other.yaw,0.,0.,1.,hull(j)};
            crash::Contact contact;
            if(crash::cast(body,obstacle,movement,{},steer,0.,contact) &&
               (contact.time>0. || dot(movement,contact.n)<=0.)){
                clearance=std::min(clearance,std::max(0.,contact.time-.025));
            }
        }
        car.yaw+=steer*clearance;
        car.move(movement*clearance);
        car.spin+=step*clearance/.33;
        car.speed*=clearance;
        car.braking|=clearance<1. && oldSpeed>.25;
    }
}
}
