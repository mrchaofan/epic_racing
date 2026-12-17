#include "Street.h"
#include "LoopReplay.h"
#include "ServiceZones.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
using namespace jd;
Street::Sight clear{true,true,true}, blind{};
void districtPatrolTests(){
    constexpr double dt=1./120.;
    Street city;
    std::array<int,Street::patrols> home{};
    for(int i=1;i<=Street::patrols;++i){
        const auto& car=city.cars[i];
        assert(car.visible && car.patrolUnit==i && car.path.size()>2 && car.path.front()==car.path.back());
        home[i-1]=car.path.front();
    }
    const auto& west=city.cars[3];
    const Node depot=west.p;
    assert(std::find(west.path.begin(),west.path.end(),nearest(-440,-740,false))!=west.path.end());
    city.enableTraffic();
    for(int step=0;step<120*300 && !west.ended();++step){
        const Node previous=west.p;
        city.tick(dt,place(meet(0)),{},blind);
        assert(!west.westDeck && dist(previous,west.p)<.084);
    }
    assert(west.ended() && dist(depot,west.p)<2.4);
    for(int step=0;step<120*4;++step)city.tick(dt,place(meet(0)),{},blind);
    assert(west.visible && !west.westDeck && dist(west.p,depot)>10.);
    const Node player{west.p.x,west.p.y-30.};
    city.cars[3].damage.health=81.;
    Street::Sight sight{false,false,true};
    for(int i=0;i<47;++i)city.pursuit(dt,player,{0.,-30.},sight);
    assert(!city.wanted());
    city.pursuit(dt,player,{0.,-30.},sight);
    assert(city.heat==Heat::Alert && city.policeCount==1 && sight[0] && !sight[2]);
    assert(city.cars[1].patrolUnit==3 && city.cars[1].damage.health==81.);
    // The former lead is closer than the second district unit. Only it should join.
    city.cars[3].p={player.x,player.y+70.};
    sight[2]=true;
    for(int i=0;i<120*12-1;++i)city.pursuit(dt,player,{0.,-12.},sight);
    assert(city.policeCount==1);
    for(int i=0;i<120*30;++i)city.pursuit(dt,player,{0.,-12.},sight);
    assert(city.heat==Heat::Pursuit && city.policeCount==2 && sight[1] && !sight[2]);
    assert(city.cars[2].patrolUnit==1 && city.cars[3].patrolUnit==2);
    const auto before=city.cars;
    city.returnToMeet(place(meet(0)));
    for(int i=1;i<=Street::patrols;++i){
        const auto& car=city.cars[i];
        assert(dist(before[i].p,car.p)==0. && !car.path.empty() && car.path.back()==home[car.patrolUnit-1]);
    }
    assert(city.cars[3].path==before[3].path);
    Street contact;
    contact.cars[2].p=depot;
    contact.cars[2].outOfService=true;
    contact.cars[3].outOfService=true;
    sight={false,false,true};
    contact.policeImpact(3,5.2,8.1,sight);
    assert(contact.heat==Heat::Alert && sight[0] && contact.cars[1].patrolUnit==3);
    assert(contact.policeCount==2 && contact.cars[2].patrolUnit==1 && contact.cars[2].able());
    std::puts("3 district patrols: west route / lead and sight / nearest able backup / 2-car limit / return to district PASS");
}
void levelTests(int event,Node ramp){
    constexpr double dt=1./120.;
    const Node start=place(meet(event));
    const int entrance=nearest(ramp.x,ramp.y,false);
    // Patrol routing must use the full ramp even if assigned from a
    // position directly beneath the player and given a stale sight sample.
    Street patrol;
    auto& lead=patrol.cars[1];
    lead.p=start;
    patrol.westDeck=true;
    for(int i=0;i<60;++i)patrol.pursuit(dt,start,{0.,30.},clear);
    assert(!patrol.wanted());
    lead.westDeck=true;
    for(int i=0;i<60;++i)patrol.pursuit(dt,start,{0.,30.},clear);
    assert(patrol.wanted());
    lead.westDeck=false;
    for(int i=0;i<400;++i)patrol.pursuit(dt,start,{},clear);
    assert(patrol.heat==Heat::Search && patrol.arrest==0.);
    patrol.tick(dt,start,{},clear);
    assert(lead.path.back()==meet(event) &&
           std::find(lead.path.begin(),lead.path.end(),entrance)!=lead.path.end());
    patrol.returnToMeet(place(meet(0)));
    assert(!patrol.westDeck && patrol.nearby==0 && !patrol.wanted());
    Bot shuttle;
    for(bool up:{true,false}){
        shuttle.assign(up?route(entrance,meet(event)):route(meet(event),entrance),true);
        assert(shuttle.westDeck!=up);
        for(int i=0;i<120*90 && !shuttle.ended();++i){
            const Node old=shuttle.p;
            const bool before=shuttle.westDeck;
            shuttle.drive(dt,15.,1.45,5.,shuttle.p,false);
            if(before!=shuttle.westDeck)assert(sameLevel(old,before,shuttle.p,shuttle.westDeck));
            assert(bridgeClearance(shuttle.p)<-1.);
        }
        assert(shuttle.ended() && shuttle.westDeck==up);
    }
    // A car a few metres ahead on the same road triggers normal following.
    // Put it on the other level and compare against an empty lane.
    Street traffic;
    traffic.enableTraffic();traffic.westDeck=true;
    traffic.refreshTraffic(start,{0.,event==northLoopMeet?1.:-1.},0.,{});
    int index=-1;
    bool below=false;
    for(int j=Street::firstCivilian;j<traffic.fleetSize();++j){
        const auto& c=traffic.cars[j];
        if(!c.visible || dist(c.p,start)>180.)continue;
        if(!c.westDeck)below=true;
        else if(std::abs(c.p.x-start.x)<4.)index=j;
    }
    assert(below && index>=0);
    for(int j=0;j<traffic.fleetSize();++j)traffic.cars[j].visible=j==index;
    const auto& car=traffic.cars[index];
    const Node ahead{car.p.x+4.8*std::cos(car.yaw),car.p.y+4.8*std::sin(car.yaw)};
    auto under=traffic,empty=traffic;
    under.westDeck=false;
    under.tick(dt,ahead,{},blind);
    empty.tick(dt,place(meet(0)),{},blind);
    traffic.tick(dt,ahead,{},blind);
    assert(car.speed<under.cars[index].speed && under.cars[index].speed==empty.cars[index].speed);
    std::printf("course %d: layered pursuit / no arrest below / two-way ramp driving / civilian following PASS\n",event+1);
}
void circuitTests(int event,int destination){
    constexpr double dt=1./120.;
    Street race;
    const auto& lap=loopCourse(event);
    const int gates=int(lap.size())-1;
    assert(gates>20 && lap.front()==meet(event) && lap.back()==lap.front());
    const Node start=place(lap.front());
    const double yaw=bearing(start,place(lap[1]));
    auto line=[&](double ahead,double side){
        return Node{start.x+ahead*std::cos(yaw)-side*std::sin(yaw),
                    start.y+ahead*std::sin(yaw)+side*std::cos(yaw)};
    };
    race.choose(destination);race.updateRoute(place(meet(0)));
    assert(!race.nav.empty() && race.nav.back()==lap.front());
    const Node ramp=event==northLoopMeet?northLoopTurn:southLoopTurn;
    levelTests(event,ramp);
    const int entrance=nearest(ramp.x,ramp.y,false);
    auto viaRamp=[&](const std::vector<int>& path){
        return std::find(path.begin(),path.end(),entrance)!=path.end();
    };
    assert(viaRamp(race.nav) && race.nav[race.nav.size()-2]==lap[gates-1]);
    // Same XY, different road. Stay on the street until crossing the ramp.
    assert(!race.enter(start) && race.nearby<0);
    race.updateRoute(start);
    assert(race.destination==destination && viaRamp(race.nav));
    race.westDeck=true;
    race.updateRoute(start);assert(race.destination<0 && race.nav.empty());
    race.choose(0);race.updateRoute(start);
    assert(viaRamp(race.nav) && race.nav.back()==meet(0));
    race.chooseService(1);race.updateRoute(start);
    assert(viaRamp(race.nav) && !westNode(race.nav.back()));
    const auto service=serviceZones()[meetingCount+1].centre;
    race.updateRoute(service);
    assert(race.serviceTarget==1 && !race.nav.empty());
    race.westDeck=false;
    race.updateRoute(service);assert(race.serviceTarget==-1);
    race.westDeck=true;
    assert(race.enter(start) && race.event==event && race.lapCount()==2 && race.currentLap()==1);
    assert(race.cars[0].westDeck);
    assert(race.gatesPerLap()==gates && int(race.course.size())==2*gates+1);
    auto step=[&](Node p){race.tick(dt,p,{},blind);};
    while(race.countdown>0.)step(start);
    race.westDeck=false;
    step(place(lap[1]));race.updateRoute(place(lap[1]));
    assert(race.checkpoint==1 && viaRamp(race.nav));
    race.westDeck=true;
    for(int n=1;n<=2;++n){
        step(place(lap[2]));step(start);
        assert(race.currentLap()==n && race.checkpoint==1+(n-1)*gates);
        for(int k=1;k<gates;++k)step(place(lap[k]));
        assert(race.checkpoint==n*gates && race.currentLap()==n);
        step(line(-1.,3.));race.updateRoute(line(-1.,3.));
        if(n==1)assert(!race.nav.empty() && race.nav.front()==lap[1]);
        else assert(race.nav.empty());
        // Miss the line outside the rail and cross it backwards. Neither
        // action may finish a lap, even with every other gate collected.
        step(line(-1.,8.));step(line(1.,8.));step(line(1.,3.));step(line(-1.,3.));
        race.westDeck=false;
        step(line(1.,0.));step(line(-1.,0.));
        race.westDeck=true;
        assert(race.racing && race.checkpoint==n*gates && race.credits==0 && race.best[event]==0.);
        step(line(.2,3.));
        assert(race.checkpoint==1+n*gates);
        if(n==1){
            assert(race.racing && race.currentLap()==2 && !race.winnings);
            auto retry=race;
            retry.cancel();assert(!retry.credits && !retry.best[event]);
            assert(retry.enter(start) && retry.currentLap()==1 && retry.checkpoint==1);
        }
    }
    assert(!race.racing && race.rank==1 && race.credits==1200 && race.result==Result::Finished);
    race.finish(Result::Finished);assert(race.credits==1200);
    const double best=race.best[event];
    for(int i=0;i<meetingCount;++i)if(i!=event)assert(race.best[i]==0.);
    // Leave the player behind for two laps. The rival must keep driving
    // beyond the line and live traffic must continue in both directions.
    race.enableTraffic();
    race.refreshTraffic(start,{std::cos(yaw),std::sin(yaw)},0.,{});
    assert(race.enter(start));
    bool incoming=false,outgoing=false;
    for(int i=0;i<120*195;++i){
        step(start);
        if(i%120!=0)continue;
        for(int j=Street::firstCivilian;j<race.fleetSize();++j){
            const auto& c=race.cars[j];
            if(!c.visible || !c.westDeck || c.speed<2. || std::abs(c.p.x-start.x)>5. || std::abs(c.p.y-start.y)>95.)continue;
            incoming|=std::cos(c.yaw-yaw)<-.8;
            outgoing|=std::cos(c.yaw-yaw)>.8;
        }
    }
    assert(race.currentLap()==1 && incoming && outgoing && !race.cars[0].ended() && race.cars[0].speed>2.);
    for(int i=1;i<int(race.course.size());++i)step(place(race.course[i]));
    assert(!race.racing && race.rank==2 && race.credits==1800 && race.best[event]==best);
    std::printf("course %d: %d gates x 2 laps, ramp navigation / wrong level / missed / reverse / wide / retry / records / rollout / live traffic PASS\n",
                event+1,gates);

    // Dedicated no-traffic replay: only the initial pose is supplied.
    // Accelerate and steer through the actual graded roads with the rival.
    Street trial;
    Sim car;
    const Node grid=line(0.,1.5);
    car.reset(grid.x,grid.y,yaw);
    car.tc.enabled=car.absEnabled=true;
    trial.westDeck=true;
    assert(trial.enter(grid));
    double split=0.,peak=0.,margin=1e6;
    for(int i=0;i<120*195 && trial.racing;++i){
        const Node old{car.x,car.y};
        const auto slope=groundGradient(old,trial.westDeck);
        car.grade=slope.x*std::cos(car.yaw)+slope.y*std::sin(car.yaw);
        car.step(loopReplayInput(car,trial),dt);
        const Node p{car.x,car.y};
        updateDeck(trial.westDeck,old,p);
        trial.tick(dt,p,{car.u*std::cos(car.yaw)-car.v*std::sin(car.yaw),
                         car.u*std::sin(car.yaw)+car.v*std::cos(car.yaw)},blind);
        if(trial.currentLap()==2 && !split)split=trial.timer;
        assert(trial.westDeck && trial.cars[0].westDeck);
        peak=std::max(peak,height(car.x,car.y,trial.westDeck));
        margin=std::min(margin,-bridgeClearance(p));
        assert(bridgeClearance(trial.cars[0].p)<-1.);
    }
    assert(trial.result==Result::Finished && trial.checkpoint==2*gates+1 && trial.currentLap()==2);
    assert(trial.best[event]==trial.timer && split>0. && trial.timer>split && margin>2. && peak>14.);
    std::printf("course %d: E46 at 120 Hz, lap split %.2f s, total %.2f s, peak height %.2f m, centre-to-rail margin %.2f m PASS\n",
                event+1,split,trial.timer,peak,margin);
}

int main(){
    Street s;
    constexpr double dt=1./120.;
    assert(!s.enter({-300.,-100.}));
    {
        Street fleet;
        fleet.enableTraffic();
        fleet.refreshTraffic(place(meet(0)),{0.,-1.},0.,{});
        assert(fleet.enter(place(meet(0))));
        const auto damageVehicle=[&](Bot& car,bool parked){
            assert(car.damage.health==100. && car.healthOpacity()==0.f);
            car.impulse({},0.,.05);
            assert(car.healthOpacity()==0.f);
            const double loss=car.damage.impact(1.,0.,15.);
            car.impulse({10.,0.},0.,15.);
            assert(loss>26. && loss<27. && !car.outOfService && car.healthOpacity()==1.f);
            for(int frame=0;frame<360;++frame)car.recover(dt,parked);
            assert(car.damage.health==100.-loss);
            car.ageNotice(3.);
            assert(car.healthOpacity()==1.f);
            car.ageNotice(.25);
            assert(car.healthOpacity()==.5f);
            car.damage.impact(1.,0.,40.);
            car.impulse({14.,0.},0.,40.);
            assert(car.healthOpacity()==1.f);
            for(int frame=0;frame<360;++frame)car.recover(dt,parked);
            assert(car.damage.health==0. && car.outOfService && !car.able() && car.speed==0.);
            car.ageNotice(3.5);
            assert(car.healthOpacity()==0.f && car.damage.health==0.);
        };
        for(auto& car:fleet.cars)damageVehicle(car,false);
        Bot parked;
        damageVehicle(parked,true);
        std::puts("rival, patrols, local traffic and parked cars: independent HP, full loss and disablement PASS");
        std::puts("NPC health bars: hidden at rest, 3 s hold, 0.5 s fade, second hit refresh, expiry PASS");
    }
    {
        const Node home=place(meet(0)),away=place(meet(1));
        Street returning;
        returning.credits=1250;
        returning.best[0]=76.5;
        returning.enableTraffic();
        returning.refreshTraffic(away,{0.,-1.},0.,{});
        const auto civilian=returning.cars[Street::firstCivilian];
        assert(returning.enter(away) && returning.cars[0].visible);
        returning.heat=Heat::Pursuit;
        returning.policeCount=2;
        returning.cars[1].impulse({},0.,1.);
        returning.nav=returning.course;
        returning.returnToMeet(home);
        assert(returning.cars[1].healthOpacity()==0.f);
        assert(returning.nearby==0 && !returning.wanted() && returning.policeCount==1);
        assert(!returning.racing && !returning.cars[0].visible && returning.countdown==0.);
        assert(returning.course.empty() && returning.nav.empty() && returning.destination==-1);
        assert(returning.credits==1250 && returning.best[0]==76.5);
        const auto& after=returning.cars[Street::firstCivilian];
        assert(after.visible==civilian.visible && after.spawnSerial==civilian.spawnSerial && dist(after.p,civilian.p)==0.);
        returning.heat=Heat::Busted;
        returning.credits=950;
        returning.result=Result::Caught;
        returning.returnToMeet(home);
        assert(returning.heat==Heat::Free && returning.credits==950 && returning.result==Result::NoneYet);
        assert(returning.enter(home));
        std::puts("return to meet resets pursuit and race while preserving credits, records and traffic PASS");
    }
    {
        Street pass;
        pass.cars[1].p={1.55,-95.};pass.cars[1].yaw=-1.57079632679;pass.cars[1].speed=10.;
        Street::Sight eyes={true,false};
        double lane=0.;
        for(int k=0;k<460;k++){
            pass.tick(dt,{0.,-32.*dt*k},{0.,-32.},eyes);
            assert(pass.cars[1].p.x<3.65 && pass.cars[1].p.x>1.);
            if(pass.wanted() && !lane)lane=pass.cars[1].p.x;
        }
        assert(pass.wanted() && std::abs(pass.cars[1].p.x-lane)<.1);
        std::puts("patrol holds its lane when approached from behind PASS");
    }
    {
        Street traffic;
        traffic.enableTraffic();
        traffic.refreshTraffic({0.,0.},{0.,-1.},0.,{});
        auto measure=[&](Node p,Node facing){
            std::array<int,3> result{};
            for(int i=Street::firstCivilian;i<traffic.fleetSize();++i){
                const auto& car=traffic.cars[i];
                if(!car.visible || dist(p,car.p)>180.)continue;
                ++result[0];
                if((car.p.x-p.x)*facing.x+(car.p.y-p.y)*facing.y<=0.)continue;
                const double heading=std::cos(car.yaw)*facing.x+std::sin(car.yaw)*facing.y;
                if(heading<-.70)++result[1];
                if(heading>.70)++result[2];
            }
            return result;
        };
        const auto startCount=measure({0.,0.},{0.,-1.});
        assert(startCount[0]>=12 && startCount[1]>0 && startCount[2]>0);
        const auto sheltered=[](Node,bool){return true;};
        auto refresh=[&](Node player,Node facing,double speed){
            std::array<std::uint32_t,Street::localFleet> before{};
            for(int i=Street::firstCivilian;i<traffic.fleetSize();++i)before[i]=traffic.cars[i].spawnSerial;
            traffic.refreshTraffic(player,facing,speed,sheltered);
            for(int i=Street::firstCivilian;i<traffic.fleetSize();++i){
                const auto& car=traffic.cars[i];
                if(car.spawnSerial==before[i])continue;
                assert(car.visible && dist(player,car.p)>=52. && car.p.y<driftGate.y);
            }
        };
        Street::Sight eyes{};
        int roadIncoming=0,roadAhead=0;
        for(int step=0;step<2400;++step){
            Node p{0.,-7.5*dt*step};
            if(step%90==0)refresh(p,{0.,-1.},7.5);
            traffic.tick(dt,p,{0.,-7.5},eyes);
            if(step%120==0){
                const auto sample=measure(p,{0.,-1.});
                roadIncoming+=sample[1];
                roadAhead+=sample[2];
            }
        }
        const auto roadCount=measure({0.,-150.},{0.,-1.});
        assert(roadCount[0]>=8 && roadIncoming>0 && roadAhead>0);
        const Node arts=place(navigationNode(3));
        for(int i=Street::firstCivilian;i<traffic.fleetSize();++i)traffic.cars[i].impulse({},0.,1.);
        int artsIncoming=0,artsAhead=0;
        for(int i=0;i<12;++i){
            refresh(arts,{1.,0.},6.);
            for(int j=Street::firstCivilian;j<traffic.fleetSize();++j)
                if(traffic.cars[j].visible)assert(traffic.cars[j].healthOpacity()==0.f);
            for(int step=0;step<90;++step)traffic.tick(dt,arts,{},eyes);
            const auto sample=measure(arts,{1.,0.});
            artsIncoming+=sample[1];
            artsAhead+=sample[2];
        }
        const auto artsCount=measure(arts,{1.,0.});
        assert(artsCount[0]>=10 && artsIncoming>0 && artsAhead>0);
        const int reused=int(std::count_if(traffic.cars.begin(),traffic.cars.end(),[](const Bot& car){return car.spawnSerial>1;}));
        assert(reused==Street::localFleet-Street::firstCivilian && traffic.cars.back().visible);
        std::printf("local traffic within 180 m: Sanlitun %d then %d, 798 %d; both directions and %d recycled slots PASS\n",
                    startCount[0],roadCount[0],artsCount[0],reused);
    }
    for(int i=0;i<3;i++){
        Node p=place(meet(i));
        s.choose(i);s.updateRoute(p);assert(s.nav.empty());
        assert(s.enter(p)); assert(!s.enter(p));
        assert(s.lapCount()==1 && s.currentLap()==1 && s.gatesPerLap()==int(s.course.size())-1);
        s.tick(dt,p,{},blind); assert(s.checkpoint==1);
        s.cancel();assert(s.credits==i*1200 && !s.racing && s.result==Result::Aborted);
        assert(s.enter(p));assert(s.countdown>0);
        for(int frame=0;frame<362;frame++)s.tick(dt,p,{},blind);
        s.tick(dt,place(s.course.back()),{},blind);assert(s.checkpoint==1);
        const int total=int(s.course.size());
        constexpr int originalGates[]={9,77,67};
        assert(total-1==originalGates[i]);
        for(int id:s.course)assert(place(id).y < -1400. || place(id).x<=690.);
        for(int j=1;j<total;++j){
            s.tick(dt,place(s.course[j]),{25.,0.},blind);
            assert(s.checkpoint==j+1);
        }
        assert(s.result==Result::Finished && s.credits==1200*(i+1));
        s.finish(Result::Finished);assert(s.credits==1200*(i+1));
        std::printf("course %d: %d gates, cancelled / retry / missed gate / finish / duplicate settlement PASS\n",i+1,total-1);
    }
    {
        // No reserved lane for a race finish. Both crossing flows and
        // traffic using the west arm must remain on the normal road graph.
        Street traffic;
        traffic.enableTraffic();
        const Node approach{bridgeExit.x+16.,bridgeExit.y-1.8};
        traffic.refreshTraffic(approach,{-1.,0.},0.,{});
        bool north=false,south=false,westArm=false;
        int conflicts=0;
        for(int step=0;step<120*60;++step){
            if(step%90==0)traffic.refreshTraffic(approach,{-1.,0.},0.,[](Node,bool){return true;});
            traffic.tick(dt,approach,{},blind);
            for(int i=Street::firstCivilian;i<traffic.fleetSize();++i){
                const Bot& car=traffic.cars[i];
                if(!car.visible || car.p.x<=950.)continue;
                const double gap=std::abs(car.p.y-bridgeExit.y);
                // Compare the same approach with the player stopped well
                // back and with the player about to cross the NPC's lane.
                if(std::abs(car.p.x-bridgeExit.x)<3. && gap>7.5 && gap<9. &&
                   car.speed>3. && (bridgeExit.y-car.p.y)*std::sin(car.yaw)>6.){
                    auto stopped=traffic,crossing=traffic;
                    stopped.tick(dt,approach,{},blind);
                    crossing.tick(dt,{bridgeExit.x+6.,approach.y},{-15.,0.},blind);
                    assert(std::abs(stopped.cars[i].speed-crossing.cars[i].speed)<1e-9);
                    assert(dist(stopped.cars[i].p,crossing.cars[i].p)<1e-9);
                    ++conflicts;
                }
                if(gap>=6.)continue;
                if(car.p.x<bridgeExit.x-10. && car.speed>2.)westArm=true;
                if(std::abs(car.p.x-bridgeExit.x)>3.)continue;
                const double vy=car.speed*std::sin(car.yaw);
                north|=vy< -1.;
                south|=vy>1.;
            }
        }
        assert(north && south && westArm && conflicts>0);
        std::printf("bridge exit: active west arm, two-way cross traffic, %d samples without player priority PASS\n",conflicts);
    }
    {
        Street traffic;
        traffic.enableTraffic();
        const Node bend{1257.,-814.};
        traffic.refreshTraffic(bend,{-1.,0.},0.,{});
        bool north=false,south=false,east=false,west=false;
        for(int step=0;step<120*70;++step){
            if(step%90==0)traffic.refreshTraffic(bend,{-1.,0.},0.,[](Node,bool){return true;});
            traffic.tick(dt,bend,{},blind);
            for(int i=Street::firstCivilian;i<traffic.fleetSize();++i){
                const Bot& car=traffic.cars[i];
                if(!car.visible || car.p.x<bridgeWallX)continue;
                assert(bridgeClearance(car.p)<-1.);
                if(car.speed<2.)continue;
                if(car.p.x>1230. && std::abs(car.p.y+820.)<23.){
                    north|=std::sin(car.yaw)<-.8;
                    south|=std::sin(car.yaw)>.8;
                }
                if(car.p.x>1065. && car.p.x<1190. && std::abs(car.p.y-bridgeFinish.y)<6.){
                    west|=std::cos(car.yaw)<-.8;
                    east|=std::cos(car.yaw)>.8;
                }
            }
        }
        assert(north && south && east && west);
        std::puts("bridge deck and ramp: two-way traffic within the barriers PASS");
    }
    {
        Street live;
        live.enableTraffic();
        live.refreshTraffic(bridgeStart,{1.,0.},0.,{});
        assert(live.enter(bridgeStart));
        bool east=false,west=false;
        for(int step=0;step<120*45;++step){
            live.tick(dt,bridgeStart,{},blind);
            if(live.countdown>0.)continue;
            for(int i=Street::firstCivilian;i<live.fleetSize();++i){
                const auto& car=live.cars[i];
                if(!car.visible || car.p.x<bridgeStart.x+25. || car.speed<1.)continue;
                east|=std::cos(car.yaw)>.8;
                west|=std::cos(car.yaw)<-.8;
            }
        }
        assert(live.racing && east && west);
        std::puts("bridge race: civilian traffic remains active in both directions PASS");
    }
    {
        Street high;
        high.choose(bridgeDestination);
        high.updateRoute(place(meet(0)));
        assert(high.nav.size()>2 && high.nav.back()==meet(bridgeMeet));
        assert(high.nav[high.nav.size()-2]==nearest(bridgeEntrance.x,bridgeEntrance.y));
        assert(!high.enter(bridgeEntrance) && !high.enter(bridgeFinish));
        high.updateRoute(bridgeStart);
        assert(high.destination==-1 && high.nav.empty());
        assert(high.enter(bridgeStart) && high.event==bridgeMeet && high.course==bridgeCourse());
        const auto firstRival=high.cars[0].spawnSerial;
        high.cars[0].damage.impact(1.,0.,40.);
        high.cars[0].impulse({},0.,40.);
        assert(high.cars[0].outOfService && high.cars[0].damage.health==0.);
        high.cancel();
        assert(high.credits==0 && high.best[bridgeMeet]==0. && !high.cars[0].visible);
        assert(high.enter(bridgeStart) && high.countdown>0.);
        assert(high.cars[0].able() && high.cars[0].damage.health==100. && high.cars[0].spawnSerial!=firstRival);
        assert(high.cars[0].healthOpacity()==0.f);
        for(int frame=0;frame<362;++frame)high.tick(dt,bridgeStart,{},blind);
        high.tick(dt,bridgeFinish,{},blind);
        assert(high.racing && high.checkpoint==1);
        assert(high.course.size()==16);
        for(int j=1;j+1<int(high.course.size());++j){
            high.tick(dt,place(high.course[j]),{},blind);
            assert(high.checkpoint==j+1);
        }
        high.tick(dt,{bridgeFinish.x+8.,bridgeFinish.y}, {},blind);
        assert(high.racing);
        high.tick(dt,{bridgeFinish.x,bridgeFinish.y+bridgeHalfWidth+1.}, {},blind);
        assert(high.racing);
        high.tick(dt,{bridgeFinish.x+2.,bridgeFinish.y-3.}, {},blind);
        high.finish(Result::Finished);
        assert(!high.racing && high.result==Result::Finished && high.credits==1200);
        assert(high.best[bridgeMeet]>0. && high.best[0]==0. && high.best[1]==0. && high.best[2]==0.);
        assert(high.enter(bridgeStart));
        auto& rival=high.cars[0];
        for(int frame=0;frame<120*90 && rival.p.x>bridgeExit.x-16.;++frame){
            high.tick(dt,bridgeStart,{},blind);
            if(rival.p.x>=bridgeExit.x)assert(bridgeClearance(rival.p)<-1.);
        }
        assert(rival.p.x<=bridgeExit.x-16. && !rival.ended() && rival.speed>1.);
        for(int j=1;j<int(high.course.size());++j)high.tick(dt,place(high.course[j]),{},blind);
        assert(high.rank==2 && high.winnings==600 && high.credits==1800);
        std::puts("course 4: 15 gates, navigation / retry / missed gate / finish line / rival rollout / records PASS");
    }
    circuitTests(northLoopMeet,northLoopDestination);
    circuitTests(southLoopMeet,southLoopDestination);
    {
        Street gallery;
        Node target=place(navigationNode(3));
        assert(target.x==836. && target.y== -905. && !gallery.enter(target));
        gallery.choose(3);gallery.updateRoute(place(meet(0)));
        assert(!gallery.nav.empty() && gallery.nav.back()==navigationNode(3));
        gallery.updateRoute(target);
        assert(gallery.destination<0 && gallery.nav.empty());
        gallery.choose(destinationCount);assert(gallery.destination<0);
        std::puts("798 waypoint route, arrival and clear, no extra race PASS");
    }
    {
        Street pad;
        assert(!pad.enter(driftPad));
        pad.choose(4);pad.updateRoute(place(meet(0)));
        assert(pad.nav.size()>2 && pad.nav.back()==navigationNode(4));
        assert(pad.nav[pad.nav.size()-2]==nearest(158.,328.));
        pad.updateRoute(driftPad);
        assert(pad.destination<0 && pad.nav.empty() && !pad.racing);
        pad.choose(0);pad.updateRoute(driftPad);
        assert(pad.nav.size()>=2 && pad.nav[0]==navigationNode(4) && pad.nav[1]==nearest(158.,328.));
        std::puts("Drift pad navigation via gate, arrival and return, no extra race PASS");
    }
    Node start{0.,0.};
    for(bool race:{false,true}){
        Street trial;
        if(race){assert(trial.enter(start));trial.countdown=0.;}
        trial.cars[1].p=start; // Being close, passing slowly and racing are all legal.
        for(int i=0;i<240;++i)trial.pursuit(dt,start,{9.,0.},clear);
        for(int i=0;i<240;++i)trial.pursuit(dt,start,{100./3.6,0.},clear);
        assert(trial.heat==Heat::Free);
        trial.cars[1].p={105.,0.};
        for(int i=0;i<60;++i)trial.pursuit(dt,start,{0.,30.},clear);
        trial.cars[1].p={40.,0.};trial.cars[1].visible=false;
        for(int i=0;i<60;++i)trial.pursuit(dt,start,{0.,30.},clear);
        trial.cars[1].visible=true;
        for(int i=0;i<47;++i)trial.pursuit(dt,start,{0.,30.},clear);
        trial.pursuit(dt,start,{0.,30.},blind);
        for(int i=0;i<47;++i)trial.pursuit(dt,start,{0.,30.},clear);
        trial.pursuit(dt,start,{0.,27.},clear);
        for(int i=0;i<47;++i)trial.pursuit(dt,start,{0.,30.},clear);
        assert(trial.heat==Heat::Free);
        trial.pursuit(dt,start,{0.,30.},clear);
        assert(trial.heat==Heat::Alert);
    }
    std::puts("free and race: close contact, 100 km/h, 105 m, hidden and interrupted sightings exempt; >100 km/h for 0.4 s PASS");
    {
        Street patrols;
        patrols.cars[1].p={45.,0.};patrols.cars[2].p={-21.,0.};
        Street::Sight sight={true,false};
        for(int i=0;i<40;++i)patrols.pursuit(dt,start,{30.,0.},sight);
        sight[0]=false;sight[1]=true;
        for(int i=0;i<47;++i)patrols.pursuit(dt,start,{30.,0.},sight);
        assert(!patrols.wanted());
        patrols.tick(dt,start,{30.,0.},sight);
        assert(patrols.wanted() && sight[0] && !sight[1]);
        assert(patrols.cars[1].patrolUnit==2 && patrols.cars[2].patrolUnit==1);
        assert(patrols.closestPolice==21. && patrols.cars[1].p.x<0.);
        patrols.tick(dt,start,{30.,0.},sight);
        assert(patrols.hidden==0. && patrols.closestPolice<21.);
    }
    std::puts("per-patrol evidence and cached sight order after second patrol initiates pursuit PASS");
    districtPatrolTests();
    {
        Street trial;
        Street::Sight sight={false,true};
        trial.policeImpact(1,2.1,12.,sight);
        trial.policeImpact(1,6.,0.,sight);
        assert(trial.heat==Heat::Free);
        const double loss=trial.cars[2].damage.impact(-1.,0.,5.2,1540.);
        trial.cars[2].impulse({5.2,0.},0.,5.2);
        trial.policeImpact(2,5.2,8.1,sight);
        assert(trial.heat==Heat::Alert && trial.cars[1].patrolUnit==2 && sight[0] && !sight[1]);
        assert(loss>0. && trial.cars[1].damage.health==100.-loss && trial.cars[2].damage.health==100.);
        assert(trial.cars[1].healthOpacity()==1.f && trial.cars[2].healthOpacity()==0.f);
        trial.arrest=2.8;
        auto& lead=trial.cars[1];
        lead.damage.impact(1.,0.,32.,1540.);
        lead.impulse({-8.,0.},.4,32.);
        trial.policeImpact(1,32.,40.,sight);
        assert(lead.damage.health==0. && lead.outOfService && !lead.able());
        assert(trial.arrest<2. && trial.policeCount==2);
        for(int step=0;step<480;++step)trial.tick(dt,start,{},blind);
        assert(trial.wanted() && lead.healthOpacity()==0.f);
        assert(!lead.able() && lead.speed==0. && lead.damage.health==0. && trial.cars[2].damage.health==100.);
        std::puts("patrol HP follows the physical unit, disabled lead interrupts arrest and calls backup PASS");
    }
    for(bool race:{false,true}){
        for(double sign:{1.,-1.}){
            Street arterial;
            if(race){assert(arterial.enter(start));arterial.countdown=0.;}
            // X=158, Y=-740..-520 has double yellow centre lines.
            Node p{158.+3.*sign,-630.-20.*sign};
            arterial.cars[1].p={158.,-630.};
            const Node v{0.,16.*sign};
            for(int i=0;i<299;++i){
                arterial.pursuit(dt,p,v,clear);p.y+=v.y*dt;
            }
            assert(!arterial.wanted());
            arterial.pursuit(dt,p,v,clear);
            assert(arterial.heat==Heat::Alert);
        }
    }
    {
        auto exempt=[&](Node p,Node v,bool avoidance=false){
            Street trial;trial.cars[1].p={p.x,p.y+40.};
            if(avoidance)trial.cars[Street::firstCivilian].p={155.,p.y+8.};
            for(int i=0;i<360;++i)trial.pursuit(dt,p,v,clear);
            assert(!trial.wanted());
        };
        exempt({155.,-630.},{0.,16.}); // normal direction
        exempt({161.,-630.},{0.,12.5}); // exactly 45 km/h
        exempt({161.,-630.},{10.,16.}); // crossing, not travelling along it
        exempt({161.,-630.},{0.,16.},true); // stopped vehicle in proper lane
        exempt({161.,-524.},{0.,16.}); // unmarked junction
        exempt({158.9,-630.},{0.,16.}); // straddling the centre line
        exempt({168.,-630.},{0.,16.}); // shoulder
        exempt({3.,-60.},{0.,16.}); // single yellow
        exempt({511.,-2700.},{0.,16.}); // mountain
        Street trial;trial.cars[1].p={158.,-630.};
        for(int i=0;i<299;++i)trial.pursuit(dt,{161.,-630.},{0.,16.},clear);
        trial.pursuit(dt,{161.,-630.},{0.,16.},blind);
        for(int i=0;i<299;++i)trial.pursuit(dt,{161.,-630.},{0.,16.},clear);
        trial.pursuit(dt,{155.,-630.},{0.,16.},clear);
        for(int i=0;i<299;++i)trial.pursuit(dt,{161.,-630.},{0.,16.},clear);
        assert(!trial.wanted());
    }
    std::puts("wrong way >45 km/h for 2.5 s, both directions and modes; junction, avoidance, shoulder, crossing and interruption exemptions PASS");
    Street a;
    a.enter(start);a.countdown=0;a.cars[1].p={0.,-7.};
    for(int i=0;i<47;i++)a.pursuit(dt,start,{30.,0.},clear);
    a.tick(dt,start,{30.,0.},clear);
    assert(a.heat==Heat::Alert);
    for(int i=0;i<1600;i++)a.pursuit(dt,start,{12.,0.},clear);
    assert(a.heat==Heat::Pursuit && a.policeCount==2);
    a.finish(Result::Finished);assert(a.wanted() && !a.racing);
    for(int i=0;i<400;i++)a.pursuit(dt,start,{12.,0.},blind);
    assert(a.heat==Heat::Search);
    a.pursuit(dt,start,{12.,0.},clear); assert(a.heat==Heat::Pursuit);
    for(int i=0;i<1350;i++)a.pursuit(dt,start,{12.,0.},blind);
    assert(a.heat==Heat::Escaped);
    for(int i=0;i<740;i++)a.pursuit(dt,start,{12.,0.},blind);
    assert(a.heat==Heat::Free);
    assert(a.enter(start));
    for(int i=0;i<48;i++)a.pursuit(dt,start,{30.,0.},clear);
    assert(a.wanted());
    for(int i=0;i<380;++i)a.pursuit(dt,start,{},clear);
    assert(a.heat==Heat::Busted && !a.racing && a.credits==900);
    std::puts("alert / reinforcements / finish under pursuit / search / reacquire / escape / arrest fine PASS");
    for(int i=0;i<3;i++){
        Street ai; assert(ai.enter(place(meet(i))));
        auto& b=ai.cars[0];double maxJump=0;
        for(int f=0; f<60000 && !b.ended(); ++f){
            auto p=b.p;b.drive(dt,31.,1.45,6.4,{5000,5000},false);
            maxJump=std::max(maxJump,dist(b.p,p));
        }
        std::printf("AI %d: %d/%zu nodes, furthest step %.3f m\n",i+1,b.next,b.path.size(),maxJump);
        assert(b.ended() && maxJump<.26);
    }
}
