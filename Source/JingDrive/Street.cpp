#include "Street.h"
#include "ServiceZones.h"
#include <algorithm>
#include <utility>

namespace jd {
namespace {
std::vector<int> connect(std::initializer_list<int> stops){
    std::vector<int> full;
    for(int stop:stops){
        if(full.empty()){full.push_back(stop);continue;}
        auto leg=route(full.back(),stop);
        if(leg.size()>1)full.insert(full.end(),leg.begin()+1,leg.end());
    }
    return full;
}
std::vector<int> pathFrom(Node p,bool deck,int dest){
    auto path=route(nearest(p.x,p.y,deck),dest);
    if(path.size()<2)return path;
    const Node a=place(path[0]),b=place(path[1]);
    // Skip a junction behind us only when already on its outgoing road.
    // In particular, never cut diagonally onto a ramp from a side street.
    const double length=dist(a,b);
    if(dist(p,b)<length && std::abs((p.x-a.x)*(b.y-a.y)-(p.y-a.y)*(b.x-a.x))<length*8.)
        path.erase(path.begin());
    return path;
}
const std::vector<int>& patrolRoute(int unit){
    // One closed circuit per physical unit, even after swapping chase positions.
    static const std::array<std::vector<int>,Street::patrols> routes{
        connect({nearest(0,-114),nearest(0,-520),nearest(158,-520),nearest(158,-114),nearest(0,-114)}),
        connect({nearest(340,-740),nearest(340,-1250),nearest(495,-1250),nearest(495,-740),nearest(340,-740)}),
        connect({nearest(-440,132),nearest(-440,-740),nearest(-260,-740),nearest(-260,132),nearest(-440,132)})
    };
    return routes[unit-1];
}
std::vector<int> sprint(int start){
    if(start==bridgeMeet)return bridgeCourse();
    if(start==0)return connect({meet(0),nearest(0,-220),nearest(158,-220),nearest(158,-905),nearest(340,-905),meet(1)});
    if(start==1)return connect({meet(1),nearest(495,-1100),nearest(495,-1400),nearest(690,-2650),meet(2)});
    return connect({meet(2),nearest(510,-2790),nearest(-120,-1400),nearest(-120,0),meet(0)});
}
}
// During an impact the path controller relinquishes the car to its world
// momentum. Decelerate at the tyres, then progressively recover steering.
void Bot::impulse(Node velocity,double yawRate,double deltaV){
    // Ignore resting contacts. A fresh bump restarts the three-second
    // hold and half-second fade, including on a disabled car.
    if(deltaV>.55)healthNotice=3.5;
    coast=velocity;
    spinRate=std::clamp(yawRate,-7.,7.);
    const double side=std::abs(velocity.y*std::cos(yaw)-velocity.x*std::sin(yaw));
    stun=std::max(stun,std::clamp((deltaV-2.)*.102+std::abs(spinRate)*.18+side*.025,0.,2.65));
    skid=std::max(skid,std::max(.075,stun));
    if(damage.health<=18. || damage.engine>.92)outOfService=true;
}
bool Bot::recover(double dt,bool parked){
    damage.advance(dt,.55,.48,speed);
    stun=std::max(0.,stun-dt);
    if(outOfService)disabledTime+=dt;
    if(!outOfService && skid<=0. && !parked)return false;
    double vx=coast.x,vy=coast.y;
    const double drag=parked?6.1:outOfService?8.5:5.6;
    double factor=std::max(0.,1.-dt*drag/std::max(1.e-6,std::hypot(vx,vy)));
    spinRate*=std::exp(-dt*2.45);
    yaw+=dt*spinRate;
    const double c=std::cos(yaw),s=std::sin(yaw);
    const double along=(vx*c+vy*s)*factor,side=(vy*c-vx*s)*factor;
    const double slip=side*std::exp(-dt*(skid<.20?13.:2.65));
    coast={along*c-slip*s,along*s+slip*c};
    move({dt*coast.x,dt*coast.y});spin+=dt*along/.33;
    speed=std::max(0.,along);
    skid=std::max(0.,skid-dt);
    if(along<-.25 || std::abs(slip)>.65 || std::abs(spinRate)>.55)skid=std::max(skid,.06);
    if(skid<=0. && !parked && !outOfService)spinRate=0.;
    return true;
}
void Bot::assign(std::vector<int> ids,bool reset){
    path=std::move(ids);next=0;
    if(path.empty())return;
    if(reset){
        p=place(path[0]);westDeck=westNode(path[0]);speed=spin=wait=0;
        if(path.size()>1)yaw=bearing(p,place(path[1]));
    }
    if(dist(p,place(path[0]))<5)next=1;
}
void Bot::drive(double dt,double limit,double lane,double caution,Node obstacle,bool yield){
    if(ended()){speed=0;return;}
    limit*=damage.power;
    Node target=place(path[next]);
    double d=dist(target,p);
    const bool corner=next+1<int(path.size());
    const double approach=next>0?bearing(place(path[next-1]),target):bearing(p,target);
    const double turn=corner?std::abs(wrap(bearing(target,place(path[next+1]))-approach)):0;
    // Slow down before a junction and reserve a lane through it.
    if(d<(corner?std::clamp(3.+speed*.16,3.,6.):2.4)){
        ++next;wait=0;
        if(ended())speed=0;
        return;
    }
    const double targetSpeed=corner ? std::min(limit,std::sqrt(5.8*6./std::max(.025,turn))):2.;
    double desired=std::min(limit,std::sqrt(targetSpeed*targetSpeed+2*caution*std::max(0.,d-6.)));
    if(yield && turn>.25 && d<14 && wait<1.6){
        wait+=dt;desired=std::min(desired,std::max(0.,(d-7)*1.4));
    }
    const double dx=obstacle.x-p.x,dy=obstacle.y-p.y;
    const double along=dx*std::cos(yaw)+dy*std::sin(yaw), side=-dx*std::sin(yaw)+dy*std::cos(yaw);
    if(along>0 && along<17 && std::abs(side)<2.1){
        if(yield)desired=std::min(desired,std::max(0.,(along-5)*1.1));
        else if(lane!=0 && d>22)lane=side>0?-2.2:2.2;
    }
    lane*=std::clamp(d/9.,0.,1.);
    target.x-=lane*std::sin(approach);target.y+=lane*std::cos(approach);
    const double error=wrap(bearing(p,target)-yaw);
    if(std::abs(error)>.70)desired=std::min(desired,5.);
    speed+=std::clamp(desired-speed,-dt*(caution+2),dt*(yield?2.2:5.5)*damage.power);
    const double maxRate=std::clamp(9./std::max(1.,speed),.3,1.75);
    yaw+=std::clamp(error,-dt*maxRate,dt*maxRate)*std::min(damage.steering[0],damage.steering[1]);
    move({speed*dt*std::cos(yaw),speed*dt*std::sin(yaw)});spin+=speed*dt/.33;
}
Street::Street(){
    cars[0].visible=false;
    for(int i=scriptedFleet;i<localFleet;++i)cars[i].visible=false;
    for(int unit=1;unit<=patrols;++unit){
        cars[unit].patrolUnit=unit;
        cars[unit].assign(patrolRoute(unit),true);
    }
    const double xs[]={-440.,158.,-120.,340.,495.,-850.};
    const double ys[]={-520.,132.,-360.,-1100.,-1250.,-220.};
    for(int i=0;i<6;i++){
        double x=xs[i],y=ys[i],x2=x+(i==5?159:180),y2=y+(i==1?-352:280);
        cars[i+firstCivilian].assign(connect({nearest(x,y,false),nearest(x,y2,false),nearest(x2,y2,false),
                                  nearest(x2,y,false),nearest(x,y,false)}),true);
    }
}
void Street::classify(Node p){
    nearby=-1;
    for(int i=0;i<meetingCount;i++)if(westNode(meet(i))==westDeck && dist(p,place(meet(i)))<16)nearby=i;
}
void Street::choose(int point){
    destination=navigationNode(point)<0?-1:point;
    serviceTarget=-1;navTime=0.;nav.clear();
}
void Street::chooseService(int index){
    choose(-1);
    if(index>=0 && index<roadsideServiceCount)serviceTarget=index;
}
bool Street::enter(Node p){
    classify(p);
    if(racing || nearby<0 || wanted() || heat==Heat::Busted)return false;
    event=nearby;
    if(lapCount()>1){
        const auto& lap=loopCourse(event);
        if(lap.size()<4 || lap.front()!=meet(event) || lap.back()!=lap.front())return false;
        // The line at the end of each lap is also the start of the next.
        // Keep one global checkpoint index for timing, navigation and HUD.
        course=lap;
        for(int i=1;i<lapCount();++i)course.insert(course.end(),lap.begin()+1,lap.end());
    }else course=sprint(event);
    if(course.size()<2)return false;
    racing=true;result=Result::NoneYet;timer=report=0;rank=1;countdown=3;winnings=0;checkpoint=1;
    auto& rival=cars[0];
    const auto serial=rival.spawnSerial+1;
    rival=Bot{};
    rival.spawnSerial=serial;
    rival.assign(course,true);
    // Continue west after the finish. Parking at the first intersection
    // would deadlock the cross street until the player finishes.
    if(event==bridgeMeet){
        const auto rollout=route(nearest(bridgeExit.x,bridgeExit.y),meet(1));
        rival.path.insert(rival.path.end(),rollout.begin(),rollout.end());
    }
    double sign=(p.x-rival.p.x)*(-std::sin(rival.yaw))+(p.y-rival.p.y)*std::cos(rival.yaw)>0?-1.:1.;
    rival.p.x-=sign*3.2*std::sin(rival.yaw);rival.p.y+=sign*3.2*std::cos(rival.yaw);
    if(lapCount()>1){
        // Keep the line a through waypoint even if the rival finishes first.
        rival.path.push_back(course[1]);
        rivalCheckpoint=1;
        rivalLane=sign*1.65;
        previousPlayer=p;previousRival=rival.p;
    }
    choose(-1);
    return true;
}
void Street::finish(Result outcome){
    if(!racing)return;
    racing=false;countdown=0;report=5;result=outcome;nav.clear();cars[0].visible=false;
    if(outcome==Result::Finished){
        winnings=rank==1?1200:600;
        credits+=winnings;
        if(!best[event] || timer<best[event])best[event]=timer;
        dirty=true;
    }
}
void Street::cancel(){finish(Result::Aborted);}
void Street::returnToMeet(Node p){
    cancel();
    for(auto& car:cars)car.healthNotice=0.;
    course.clear();
    event=checkpoint=winnings=0;
    rank=1;
    countdown=timer=report=0.;
    result=Result::NoneYet;
    choose(-1);
    if(wanted())resumePatrols();
    heat=Heat::Free;
    heatTime=hidden=arrest=replan=0.;
    policeCount=1;
    closestPolice=1e6;
    lastSeen=p;westDeck=lastSeenDeck=false;
    observed={};
    classify(p);
}
void Street::updateRoute(Node p){
    const bool circuit=racing && lapCount()>1;
    if(circuit && westDeck){
        // Draw at most one circuit. On the last few metres to the stripe,
        // point through it instead of asking for a U-turn towards its centre.
        const int gates=gatesPerLap();
        int first=checkpoint;
        if(first%gates==0 && dist(p,place(course[first]))<8.)++first;
        const int last=std::min(int(course.size()),first+gates);
        const auto& lap=loopCourse(event);
        const int here=nearest(p.x,p.y,westDeck);
        if(std::find(lap.begin(),lap.end(),here)!=lap.end()){
            nav.assign(course.begin()+first,course.begin()+last);
            return;
        }
    }
    if(!racing && serviceTarget>=0){
        const auto& zone=serviceZones()[meetingCount+serviceTarget];
        if(zone.onLayer(westDeck)){
            if(zone.contains(p)){choose(-1);return;}
            if(zone.onApproach(p)){nav.clear();return;}
        }
    }
    const int dest=racing?course[checkpoint]:serviceTarget>=0?serviceApproach(serviceTarget,p,westDeck):navigationNode(destination);
    if(dest<0){nav.clear();return;}
    if(!racing && serviceTarget<0 && westDeck==westNode(dest) && dist(p,place(dest))<12){choose(-1);return;}
    nav=pathFrom(p,westDeck,dest);
    if(racing && !circuit)nav.insert(nav.end(),course.begin()+checkpoint+1,course.end());
}
bool Street::againstTraffic(Node p,Node velocity,double speed) const{
    if(westDeck || speed<=45./3.6+1e-9)return false;
    // Match the double-yellow markings and the unmarked junction setbacks
    // in City::road. Smaller roads, alleys and mountain bends are ambiguous.
    auto setback=[](int id){return id==meet(0)||id==meet(1)||id==meet(2)?25.:15.;};
    for(const Road& e:roads()){
        if(e.width<14.)continue;
        const Node a=place(e.a), b=place(e.b);
        if(a.y< -1400. || b.y< -1400.)continue;
        const double length=dist(a,b);
        const double ux=(b.x-a.x)/length, uy=(b.y-a.y)/length;
        const double along=(p.x-a.x)*ux+(p.y-a.y)*uy;
        if(along<setback(e.a) || along>length-setback(e.b))continue;
        // Local +Y is right. Require the whole car across the centre line,
        // moving along the road, clear of sidewalks and crossing traffic.
        const double fwd=velocity.x*ux+velocity.y*uy;
        if(std::abs(fwd)<.94*speed)continue;
        const double sign=fwd>0.?1.:-1.;
        auto right=[&](Node q){return ((q.y-a.y)*ux-(q.x-a.x)*uy)*sign;};
        const double offset=-right(p);
        if(offset<1.6 || offset>e.width*.5-1.4)continue;
        // A short excursion past a stopped/slow car in the adjacent proper
        // lane is an avoidance manoeuvre. Resume observation once clear.
        for(const auto& other:cars){
            if(!other.visible || other.westDeck || other.speed>=speed || right(other.p)<.5 || right(other.p)>4.5)continue;
            const double gap=((other.p.x-p.x)*ux+(other.p.y-p.y)*uy)*sign;
            if(gap> -4. && gap<16.)return false;
        }
        return true;
    }
    return false;
}
void Street::selectPatrol(int slot,int from,Sight& sight){
    if(slot==from)return;
    std::swap(cars[slot],cars[from]);
    std::swap(sight[slot-1],sight[from-1]);
    std::swap(observed[slot-1],observed[from-1]);
}
void Street::dispatchBackup(Sight& sight){
    int backup=0;
    double closest=1e9;
    for(int i=2;i<=patrols;++i){
        if(!cars[i].able())continue;
        const double d=dist(cars[i].p,lastSeen);
        if(d<closest){closest=d;backup=i;}
    }
    if(!backup)return;
    selectPatrol(2,backup,sight);
    policeCount=maxChase;
    replan=0.;
}
void Street::resumePatrols(){
    for(int i=1;i<=policeCount;++i){
        auto& unit=cars[i];
        unit.assign(pathFrom(unit.p,unit.westDeck,patrolRoute(unit.patrolUnit).front()));
    }
    policeCount=1;
}
// A light touch or a patrol running into the player is not a traffic offence.
// A substantial player-initiated hit is a separate source of pursuit evidence.
void Street::policeImpact(int index,double deltaV,double approach,Sight& sight){
    if(index<1 || index>patrols || deltaV<2.2)return;
    if(heat==Heat::Free && approach>8. && deltaV>=5.2){
        selectPatrol(1,index,sight);
        // The contact itself gives a search origin even before the next
        // sight update, including when the impact occurred on an overpass.
        lastSeen=cars[1].p;lastSeenDeck=cars[1].westDeck;
        observed={};heat=Heat::Alert;heatTime=hidden=replan=0.;policeCount=1;
    }
    if(wanted()){
        arrest=std::max(0.,arrest-.22*deltaV);
        if(cars[1].outOfService && policeCount<maxChase)dispatchBackup(sight);
    }
}
void Street::pursuit(double dt,Node p,Node velocity,Sight& sight){
    const double speed=std::hypot(velocity.x,velocity.y);
    heatTime+=dt;replan-=dt;
    if(heat==Heat::Escaped || heat==Heat::Busted){
        if(heatTime<6)return;
        heat=Heat::Free;heatTime=0;arrest=hidden=0;
    }
    bool seen=false;
    closestPolice=1e6;
    if(heat==Heat::Free){
        const bool speeding=speed>100./3.6+1e-9;
        const bool wrongWay=againstTraffic(p,velocity,speed);
        for(int i=0;i<patrols;i++){
            const Bot& patrol=cars[1+i];
            const bool watching=patrol.able() && sight[i] && dist(patrol.p,p)<105. &&
                                sameLevel(p,westDeck,patrol.p,patrol.westDeck);
            auto& sample=observed[i];
            sample.speeding=watching && speeding ? sample.speeding+dt:0.;
            sample.wrongWay=watching && wrongWay ? sample.wrongWay+dt:0.;
            if(sample.speeding+1e-9<.4 && sample.wrongWay+1e-9<2.5)continue;
            selectPatrol(1,i+1,sight);
            observed={};
            heat=Heat::Alert;heatTime=0;replan=0;policeCount=1;
            break;
        }
    }
    if(!wanted())return;
    for(int i=0;i<policeCount;i++){
        const double d=dist(cars[1+i].p,p);
        if(cars[1+i].able() && sight[i] && d<155. && sameLevel(p,westDeck,cars[1+i].p,cars[1+i].westDeck)){
            seen=true;closestPolice=std::min(closestPolice,d);
        }
    }
    if(seen){lastSeen=p;lastSeenDeck=westDeck;hidden=0;}else hidden+=dt;
    if(heat==Heat::Alert && heatTime>.9)heat=Heat::Pursuit;
    if(policeCount<maxChase && (heatTime>12. || cars[1].outOfService))dispatchBackup(sight);
    if(hidden>2.5)heat=Heat::Search;
    if(heat==Heat::Search && seen)heat=Heat::Pursuit;
    if(hidden>11){heat=Heat::Escaped;heatTime=arrest=0;}
    arrest=seen && closestPolice<9 && speed<1.5 ? arrest+dt:std::max(0.,arrest-2*dt);
    if(arrest>=3.){
        heat=Heat::Busted;heatTime=arrest=0;finish(Result::Caught);
        credits=std::max(0,credits-300);dirty=true;
    }
    if(!wanted())resumePatrols();
}
void Street::advanceCircuit(Node player){
    const auto& rival=cars[0];
    const int end=int(course.size()),gates=gatesPerLap();
    // Normal gates allow a racing line across either lane. At the stripe,
    // intersect the actual movement with the full-width forward timing line.
    // Fractions disambiguate a finish within the same physics step.
    auto pass=[&](int& next,Node& previous,Node current,bool deck){
        if(next==end)return -1.;
        if(westNode(course[next])!=deck){previous=current;return 2.;}
        const Node gate=place(course[next]);
        double fraction=2.;
        if(next%gates!=0){
            if(dist(current,gate)<8.)fraction=1.;
        }else{
            const Node from=place(course[next-1]);
            const double length=dist(from,gate);
            const Node dir{(gate.x-from.x)/length,(gate.y-from.y)/length};
            auto along=[&](Node q){return (q.x-gate.x)*dir.x+(q.y-gate.y)*dir.y;};
            const double a=along(previous),b=along(current);
            if(a<0. && b>=0.){
                const double t=-a/(b-a);
                const double dx=std::lerp(previous.x,current.x,t)-gate.x;
                const double dy=std::lerp(previous.y,current.y,t)-gate.y;
                if(std::abs(dx*dir.y-dy*dir.x)<=bridgeHalfWidth)fraction=t;
            }
        }
        previous=current;
        if(fraction<=1.)++next;
        return fraction;
    };
    const double playerTime=pass(checkpoint,previousPlayer,player,westDeck);
    const double rivalTime=pass(rivalCheckpoint,previousRival,rival.p,rival.westDeck);
    if(playerTime<=1.)navTime=0.;
    if(checkpoint==end){
        rank=rivalCheckpoint==end && rivalTime<playerTime?2:1;
        finish(Result::Finished);
    }else if(rivalCheckpoint!=checkpoint){
        rank=rivalCheckpoint>checkpoint?2:1;
    }else if(rival.westDeck!=westDeck){
        rank=rival.westDeck?2:1;
    }else{
        const Node a=place(course[checkpoint-1]),b=place(course[checkpoint]);
        rank=(rival.p.x-player.x)*(b.x-a.x)+(rival.p.y-player.y)*(b.y-a.y)>0.?2:1;
    }
}
void Street::tick(double dt,Node p,Node velocity,Sight& sight){
    for(auto& car:cars)car.ageNotice(dt);
    const auto obstacle=[&](const Bot& car){return sameLevel(p,westDeck,car.p,car.westDeck)?p:car.p;};
    classify(p); report=std::max(0.,report-dt);
    if(racing){
        if(countdown>0)countdown=std::max(0.,countdown-dt);
        else if(lapCount()>1){
            timer+=dt;
            auto& rival=cars[0];
            if(!rival.recover(dt))rival.drive(dt,25.,rivalLane,6.4,obstacle(rival),false);
            if(rival.next>=int(course.size()))rival.next-=gatesPerLap();
            advanceCircuit(p);
        }else{
            timer+=dt;
            auto& rival=cars[0];
            const double raceLimit=event==bridgeMeet ? bridgeDrivingLimit(rival.p.x):31.;
            if(!rival.recover(dt))rival.drive(dt,raceLimit,1.45,6.4,obstacle(rival),false);
            // The bridge has a painted finish. Let the nose reach the line
            // across either lane instead of awarding the race 12 m early.
            const Node gate=place(course[checkpoint]);
            const bool finishLine=event==bridgeMeet && checkpoint+1==int(course.size());
            const bool passed=finishLine ?
                std::abs(p.x-gate.x)<=2.4 && std::abs(p.y-gate.y)<=bridgeHalfWidth : dist(p,gate)<12.;
            if(passed && westNode(course[checkpoint])==westDeck){++checkpoint;navTime=0;}
            if(checkpoint==int(course.size())){
                const bool rivalFinished=rival.ended() || (finishLine &&
                    (rival.next>checkpoint || (rival.next==checkpoint && rival.p.x<=gate.x+2.4)));
                rank=rivalFinished?2:1;
                finish(Result::Finished);
            }else{
                const Node target=place(course[checkpoint]);
                rank=(rival.next>checkpoint || (rival.next==checkpoint &&
                    dist(rival.p,target)<dist(p,target)))?2:1;
            }
        }
    }
    pursuit(dt,p,velocity,sight);
    for(int i=1;i<(localTraffic?firstCivilian:scriptedFleet);++i){
        auto& car=cars[i];bool cop=i<firstCivilian, chase=cop && i<=policeCount && wanted();
        if(!car.visible || car.recover(dt))continue;
        if(chase){
            // Hold the lane when the target is approaching from behind.
            // Turning towards it here would send the patrol across the kerb.
            const double speed=std::hypot(velocity.x,velocity.y);
            const bool sees=sight[i-1] && sameLevel(p,westDeck,car.p,car.westDeck);
            if(sees && speed>14. && dist(car.p,p)<106.){
                double heading=std::atan2(velocity.y,velocity.x);
                double ax=velocity.x/speed,ay=velocity.y/speed;
                double dx=car.p.x-p.x,dy=car.p.y-p.y;
                double ahead=ax*dx+ay*dy,offset=-ay*dx+ax*dy;
                if(ahead> -4.8 && std::abs(offset)<4.6 && std::abs(wrap(heading-car.yaw))<.52){
                    heading=car.yaw;
                    for(const auto& e:roads()){
                        if(westNode(e.a)!=car.westDeck && westNode(e.b)!=car.westDeck)continue;
                        const Node a=place(e.a),b=place(e.b);
                        const double length=dist(a,b);
                        double ux=(b.x-a.x)/length,uy=(b.y-a.y)/length;
                        if(std::abs(ax*ux+ay*uy)<.98)continue;
                        double progress=ux*(car.p.x-a.x)+uy*(car.p.y-a.y);
                        if(progress<0. || progress>length)continue;
                        if(ux*ax+uy*ay<0.){ux=-ux;uy=-uy;}
                        double cross=ux*(car.p.y-a.y)-uy*(car.p.x-a.x);
                        if(std::abs(cross)>e.width*.5)continue;
                        heading=std::atan2(uy,ux);
                        break;
                    }
                    car.yaw+=std::clamp(wrap(heading-car.yaw),-dt*.83,dt*.83);
                    double step=car.speed*dt;
                    car.move({step*std::cos(car.yaw),step*std::sin(car.yaw)});car.spin+=step/.33;
                    continue;
                }
            }
            if(replan<=0){
                car.assign(pathFrom(car.p,car.westDeck,nearest(lastSeen.x,lastSeen.y,lastSeenDeck)));
            }
            if(sees && dist(car.p,p)<78.){
                double gap=dist(car.p,p);
                // Close alongside at speed. Brake before a stopped suspect.
                double standOff=speed<4.?4.85:std::clamp(4.85-.1*speed,2.1,4.85);
                double goal=std::clamp((gap-standOff)*1.3+speed*.88,0.,36.*car.damage.power);
                double diff=wrap(bearing(car.p,p)-car.yaw);
                if(std::abs(diff)>.65)goal=std::min(goal,6.);
                car.speed+=std::clamp(goal-car.speed,-12*dt,6*dt*car.damage.power);
                car.yaw+=std::clamp(diff,-1.68*dt,1.68*dt)*std::min(car.damage.steering[0],car.damage.steering[1]);
                double step=car.speed*dt;
                car.move({step*std::cos(car.yaw),step*std::sin(car.yaw)});car.spin+=step/.33;
            }else car.drive(dt,37.,0,7.,obstacle(car),false);
        }else{
            if(car.ended()){
                if(car.path.size()>1 && car.path.front()==car.path.back())car.next=1;
                else if(cop)car.assign(patrolRoute(car.patrolUnit));
                else car.assign(connect({nearest(car.p.x,car.p.y,car.westDeck),meet((i+1)%3),meet(i%3)}));
            }
            car.drive(dt,cop?10.:8.+(i-firstCivilian+3)*.46,1.65,3.8,obstacle(car),true);
        }
    }
    if(localTraffic)driveTraffic(dt,p,velocity);
    if(replan<=0)replan=.75;
    navTime-=dt;
    if(navTime<=0){updateRoute(p);navTime=racing && lapCount()>1?.05:.35;}
}
}
