#include "TireProfile.h"
#include "TyreEmission.h"
#include "RoadSurface.h"
#include <cassert>
#include <cstdio>

int main() {
    for(int car=0;car<jd::Sim::count();++car){
        const double scale=car==6?.784:1.;
        const double radius=jd::Sim::radius(car)*100.;
        for(bool high:{false,true}){
            const auto tread=jd_tire::tread(high),side=jd_tire::shoulder(high);
            assert(tread.rings[0].lateral==side.rings[side.count-1].lateral);
            assert(tread.rings[0].inset==side.rings[side.count-1].inset);
            double widest=0.,outer=0.;
            int channels=0;
            for(auto profile:{side,tread}){
                for(int j=0;j<profile.count;++j){
                    auto q=profile.rings[j];
                    assert(q.inset>=0. && q.inset<radius);
                    widest=std::max(widest,std::abs(q.lateral)*scale);
                    outer=std::max(outer,radius-q.inset);
                    assert(q.pixel>=32. && q.pixel<=960.);
                }
            }
            for(int j=1;j<tread.count;++j){
                assert(tread.rings[j].lateral<tread.rings[j-1].lateral);
                if(tread.rings[j].inset>=.5&&tread.rings[j-1].inset<.5)++channels;
            }
            assert(channels==4 && outer==radius && widest==13.1*scale);
            assert(widest<(car==6?10.7:13.6));
        }
    }
    std::printf("Profiles: %d models, both profiles, four recessed grooves, dimensions PASS\n",jd::Sim::count());
    jd::Sim c;
    c.reset(0,0,0,0);
    c.u=24.;
    for(auto& omega:c.omega)omega=c.u/c.setup.radius;
    for(int i=0;i<4;++i){
        assert(jd::tyreEmission(c,i,false).smoke==0.);
        assert(jd::tyreEmission(c,i,false).dust==0.);
        assert(jd::tyreEmission(c,i,true).smoke==0.);
        assert(jd::tyreEmission(c,i,true).dust>.25);
    }
    // Moderate slip on paved surfaces should produce at most a faint trace.
    c.omega[0]*=.89;
    assert(jd::tyreEmission(c,0,false).smoke<.03);
    c.omega[0]=0.;
    assert(jd::tyreEmission(c,0,false).smoke>.75);
    c.load[0]=0.;
    assert(jd::tyreEmission(c,0,false).smoke==0.);
    c.v=11.;
    assert(jd::tyreEmission(c,3,false).smoke>.68);
    assert(!jd::looseSurface(0.,0.) && !jd::looseSurface(495.,-1445.));
    assert(jd::looseSurface(454.,-1470.));
    std::puts("Rolling / loose surface / moderate slip / lock / unloaded / lateral scrub PASS");
    c.reset(0,0,0,0);
    double front=0.,rear=0.,moving=0.;
    for(int i=0;i<240;++i){
        c.step({1.},1./120.);
        for(int wheel=0;wheel<4;++wheel){
            double density=jd::tyreEmission(c,wheel,false).smoke;
            double& peak=wheel<2?front:rear;
            peak=std::max(peak,density);
            if(wheel>1 && c.u>1.)moving=std::max(moving,density);
        }
    }
    std::printf("E46 power launch, peak emission front %.3f rear %.3f while moving %.3f\n",front,rear,moving);
    assert(front<.03 && rear>.5 && moving>.5 && c.x>5.);
}
