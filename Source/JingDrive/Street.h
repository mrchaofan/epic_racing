#pragma once
#include "Roads.h"
#include "Damage.h"
#include <array>
#include <cmath>
#include <vector>

namespace jd {
inline double dist(Node a,Node b) { return std::hypot(a.x-b.x,a.y-b.y); }
inline Node place(int id) { return nodes()[id]; }
inline double bearing(Node a,Node b) { return std::atan2(b.y-a.y,b.x-a.x); }
inline double wrap(double angle){return std::remainder(angle,6.283185307179586);}
struct Bot {
    Node p{};
    double yaw=0,speed=0,spin=0,wait=0;
    int next=0,lap=0;
    int patrolUnit=0; // A unit retains its plate and visual history when lead order changes.
    std::vector<int> path;
    bool visible=true;
    Damage damage;
    bool outOfService=false;
    double stun=0,skid=0,spinRate=0,disabledTime=0;
    Node coast{};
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
    Street();
    bool racing=false,dirty=false;
    int event=0,checkpoint=0,credits=0,winnings=0,rank=1,nearby=-1;
    int destination=-1, policeCount=1;
    double countdown=0,timer=0,report=0,heatTime=0,hidden=0,arrest=0,replan=0,navTime=0;
    double best[3]{};
    double closestPolice=1e6;
    Heat heat=Heat::Free;
    Result result=Result::NoneYet;
    std::vector<int> course,nav;
    Node lastSeen{};
    // rival, 2 patrols, local commuters
    std::array<Bot,9> cars;
    bool wanted() const { return heat==Heat::Alert || heat==Heat::Pursuit || heat==Heat::Search; }
    bool enter(Node p);
    void cancel();
    void choose(int point);
    // World-space velocity in m/s. Sight is the live cache in patrol order.
    void tick(double dt,Node p,Node velocity,bool (&sight)[2]);
    void policeImpact(int index,double deltaV,double approach,bool (&sight)[2]);
    void pursuit(double dt,Node p,Node velocity,bool (&sight)[2]);
    void finish(Result outcome);
    void classify(Node p);
    void updateRoute(Node p);
private:
    struct Observation {double speeding=0,wrongWay=0;};
    std::array<Observation,2> observed{};
    bool againstTraffic(Node p,Node velocity,double speed) const;
};
}
