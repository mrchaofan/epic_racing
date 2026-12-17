#pragma once
#include "Roads.h"
#include "Damage.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>

namespace jd {
inline double dist(Node a,Node b) { return std::hypot(a.x-b.x,a.y-b.y); }
inline Node place(int id) { return nodes()[id]; }
inline double bearing(Node a,Node b) { return std::atan2(b.y-a.y,b.x-a.x); }
inline double wrap(double angle){return std::remainder(angle,6.283185307179586);}
// Two cars can straddle a ramp entrance before the ramp has risen clear.
inline bool sameLevel(Node a,bool deckA,Node b,bool deckB){
    if(deckA==deckB)return true;
    const Node p=deckA?a:b;
    return height(p.x,p.y,true)-height(p.x,p.y,false)<=1.6;
}
struct Bot {
    Node p{};
    double yaw=0,speed=0,spin=0,wait=0;
    int next=0,lap=0;
    int patrolUnit=0; // A unit retains its plate and visual history when lead order changes.
    std::uint32_t spawnSerial=0;
    std::vector<int> path;
    bool visible=true,braking=false,westDeck=false;
    Damage damage;
    bool outOfService=false;
    double stun=0,skid=0,spinRate=0,disabledTime=0;
    // Keep the notice on the car, so changing patrol order carries it
    // along and spawning a replacement starts with a hidden bar.
    double healthNotice=0.;
    void ageNotice(double dt){healthNotice=std::max(0.,healthNotice-dt);}
    float healthOpacity() const {
        const float x=std::clamp(float(healthNotice/.5),0.f,1.f);
        return x*x*(3.f-2.f*x);
    }
    Node coast{};
    void move(Node delta){
        const Node to{p.x+delta.x,p.y+delta.y};
        updateDeck(westDeck,p,to);
        p=to;
    }
    void impulse(Node velocity,double yawRate,double deltaV);
    bool recover(double dt,bool parked=false);
    bool able() const {return visible && !outOfService && stun<.01;}
    void assign(std::vector<int> ids,bool reset=false);
    bool ended() const {return next>=int(path.size());}
    void drive(double dt,double limit,double lane,double caution,Node obstacle,bool yield);
};
enum class Heat { Free, Alert, Pursuit, Search, Escaped, Busted };
enum class Result { NoneYet, Finished, Aborted, Caught };
struct Outfit {
    int model=0, paint=0, rim=0;
    bool wing=true;
};
struct Street {
    static constexpr int patrols=3, maxChase=2;
    static constexpr int firstCivilian=1+patrols, scriptedFleet=firstCivilian+6, localFleet=firstCivilian+16;
    using Sight=std::array<bool,patrols>;
    static int civilianModel(int slot){return ((slot-firstCivilian+3)*5)%12;}
    static constexpr double drawDistance=480.;
    Street();
    bool racing=false,dirty=false,westDeck=false;
    int event=0,checkpoint=0,credits=0,winnings=0,rank=1,nearby=-1;
    int destination=-1, serviceTarget=-1, policeCount=1;
    double countdown=0,timer=0,report=0,heatTime=0,hidden=0,arrest=0,replan=0,navTime=0;
    double best[meetingCount]{};
    double closestPolice=1e6;
    Heat heat=Heat::Free;
    Result result=Result::NoneYet;
    std::vector<int> course,nav;
    Node lastSeen{};
    // Rival, district patrols, then civilian slots. Scripted replays use six of those slots.
    std::array<Bot,localFleet> cars;
    void enableTraffic();
    int fleetSize() const {return localTraffic?localFleet:scriptedFleet;}
    void refreshTraffic(Node player,Node facing,double speed,const std::function<bool(Node,bool)>& sheltered);
    bool wanted() const { return heat==Heat::Alert || heat==Heat::Pursuit || heat==Heat::Search; }
    int lapCount() const {return event==northLoopMeet || event==southLoopMeet?2:1;}
    int gatesPerLap() const {return course.empty()?0:(int(course.size())-1)/lapCount();}
    int currentLap() const {
        const int gates=gatesPerLap();
        return gates?std::clamp(1+(checkpoint-1)/gates,1,lapCount()):0;
    }
    bool enter(Node p);
    void cancel();
    void returnToMeet(Node p);
    void choose(int point);
    void chooseService(int index);
    // World-space velocity in m/s. Sight is the live cache in patrol order.
    void tick(double dt,Node p,Node velocity,Sight& sight);
    void policeImpact(int index,double deltaV,double approach,Sight& sight);
    void pursuit(double dt,Node p,Node velocity,Sight& sight);
    void finish(Result outcome);
    void classify(Node p);
    void updateRoute(Node p);
private:
    // Steering waypoints can advance a few metres early. Time both cars
    // against the same gates, independently of the rival's steering.
    int rivalCheckpoint=1;
    Node previousPlayer{},previousRival{};
    double rivalLane=0.;
    void advanceCircuit(Node player);
    struct TrafficRoute {int lane=-1,next=-1;};
    std::array<TrafficRoute,localFleet-firstCivilian> trafficRoutes{};
    bool localTraffic=false;
    bool lastSeenDeck=false;
    std::uint32_t trafficSeed=7721;
    int nextTrafficLane(int lane,Node player);
    void driveTraffic(double dt,Node player,Node playerVelocity);
    struct Observation {double speeding=0,wrongWay=0;};
    std::array<Observation,patrols> observed{};
    void selectPatrol(int slot,int from,Sight& sight);
    void dispatchBackup(Sight& sight);
    void resumePatrols();
    bool againstTraffic(Node p,Node velocity,double speed) const;
};
}
