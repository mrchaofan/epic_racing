#include "Street.h"
#include <cassert>
#include <cstdio>
using namespace jd;
bool clear[]={true,true}, blind[]={false,false};
int main(){
    Street s;
    constexpr double dt=1./120.;
    assert(!s.enter({-300.,-100.}));
    {
        Street pass;
        pass.cars[1].p={1.55,-95.};pass.cars[1].yaw=-1.57079632679;pass.cars[1].speed=10.;
        bool eyes[2]={true,false};
        for(int k=0;k<460;k++){
            pass.tick(dt,{0.,-32.*dt*k},{0.,-32.},eyes);
            assert(pass.cars[1].p.x<3.65 && pass.cars[1].p.x>1.);
        }
        assert(pass.wanted() && pass.cars[1].p.x>2.);
        std::puts("overtaken patrol stays in lane without mounting the kerb PASS");
    }
    for(int i=0;i<3;i++){
        Node p=place(meet(i));
        s.choose(i);s.updateRoute(p);assert(s.nav.empty());
        assert(s.enter(p)); assert(!s.enter(p));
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
        bool sight[2]={true,false};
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
    {
        Street trial;
        bool sight[2]={false,true};
        trial.policeImpact(1,2.1,12.,sight);
        trial.policeImpact(1,6.,0.,sight);
        assert(trial.heat==Heat::Free);
        trial.policeImpact(2,5.2,8.1,sight);
        assert(trial.heat==Heat::Alert && trial.cars[1].patrolUnit==2 && sight[0] && !sight[1]);
        trial.arrest=2.8;
        trial.cars[1].outOfService=true;
        trial.policeImpact(1,6.,12.,sight);
        assert(trial.arrest<2. && trial.policeCount==2);
        std::puts("light contact, passive impact, deliberate hit, interrupted arrest and backup PASS");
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
            if(avoidance)trial.cars[3].p={155.,p.y+8.};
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
