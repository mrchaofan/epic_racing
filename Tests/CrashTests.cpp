#include "Crash.h"
#include "Damage.h"
#include <cassert>
#include <cstdio>
#include <iterator>
#include <numbers>
#include <random>

using jd::Node;
using namespace jd::crash;
constexpr int shapes=std::size(hulls);
static_assert(shapes==13); // Garage and patrol
constexpr double pi=std::numbers::pi;

void footprints(){
    int vertices=0;
    double maxRadius=0.,minCross=1.;
    for(const auto& h:hulls){
        assert(h.count>=3 && h.count<=int(std::size(h.p)));
        assert(h.rear>1. && h.front>1. && h.half>.65);
        double front=0.,rear=0.,half=0.;
        for(int i=0;i<h.count;++i){
            const Node p=h.p[i],q=h.p[(i+1)%h.count];
            assert(std::isfinite(p.x) && std::isfinite(p.y));
            assert(length(q-p)>1.e-6 && cross(p,q)>0.);
            // Every other vertex must lie strictly inside every supporting plane.
            bool mirrored=false;
            for(int j=0;j<h.count;++j){
                const Node r=h.p[j];
                if(p.x==r.x && p.y==-r.y)mirrored=true;
                if(j==i || j==(i+1)%h.count)continue;
                const double area=cross(q-p,r-p);
                assert(area>1.e-7);
                minCross=std::min(minCross,area);
            }
            assert(mirrored);
            front=std::max(front,p.x);rear=std::max(rear,-p.x);half=std::max(half,p.y);
            maxRadius=std::max(maxRadius,length(p));
            ++vertices;
        }
        assert(std::abs(front-h.front)<.0002 && std::abs(rear-h.rear)<.0002);
        assert(std::abs(half-h.half)<.002);
    }
    assert(maxRadius<2.8); // sweep broadphase uses 5.6 m for the pair
    std::printf("Convex hulls: 12 garage + 1 patrol, %d vertices, max radius %.4f m, minimum cross %.7f m^2\n",vertices,maxRadius,minCross);
}

void highSpeed(){
    double worstTimeError=0.;
    for(int i=0;i<shapes;++i)for(int j=0;j<shapes;++j){
        Body a{{-12.,0.},{80.,0.},0.,0.,1350.,1.24,i};
        Body b{{0.,0.},{},0.,0.,1700.,1.42,j};
        const Node travel{24.,0.};
        Contact c;
        assert(!cast(a,b,{},{},0.,0.,c));
        Body end=a;end.p=end.p+travel;
        assert(!cast(end,b,{},{},0.,0.,c));
        assert(cast(a,b,travel,{},0.,0.,c));
        const double t=(12.-hulls[i].front-hulls[j].rear)/24.;
        worstTimeError=std::max(worstTimeError,std::abs(c.time-t));
        assert(std::abs(c.time-t)<1.e-10 && c.n.x<-.999999 && c.depth==0.);
        assert(std::abs(c.point.x+hulls[j].rear)<1.e-9 && std::abs(c.point.y)<1.e-9);
        // Use actual lateral extrema, independent of the simplified width metadata.
        auto width=[](const Body& car){return Polygon(car.shape,0.).farthest({0.,1.});};
        const double limit=width(a)+width(b);
        for(double sign:{-1.,1.}){
            a.p.y=sign*(limit+.002);
            assert(!cast(a,b,travel,{},0.,0.,c));
            a.p.y=sign*(limit-.002);
            assert(cast(a,b,travel,{},0.,0.,c));
        }
    }
    std::printf("24 m sweep, disjoint endpoints: %d hits, %d near misses and %d grazes (+/-2 mm), max fraction error %.2e\n",
        shapes*shapes,2*shapes*shapes,2*shapes*shapes,worstTimeError);
}

double energy(const Body& car){
    return .5*car.mass*(dot(car.velocity,car.velocity)+std::pow(car.k*car.omega,2));
}
double angular(const Body& car,Node reference){
    return car.mass*(cross(reference,car.velocity)+car.k*car.k*car.omega);
}
Result checked(Body& a,Body& b,const Contact& c,double friction=.34){
    const Body x=a,y=b;
    const Result hit=resolve(a,b,c,friction);
    const Node impulse=c.n*hit.normalImpulse+perp(c.n)*hit.tangentImpulse;
    assert(hit.normalImpulse>=0. && std::abs(hit.tangentImpulse)<=friction*hit.normalImpulse+1.e-7);
    assert(length((a.velocity-x.velocity)*a.mass-impulse)<1.e-7);
    assert(length((b.velocity-y.velocity)*b.mass+impulse)<1.e-7);
    assert(std::abs(hit.deltaA*a.mass-hit.normalImpulse)<1.e-7);
    assert(std::abs(hit.deltaB*b.mass-hit.normalImpulse)<1.e-7);
    assert(energy(a)+energy(b)<=energy(x)+energy(y)+1.e-6);
    // Measure angular momentum at the time of impact, before position recovery.
    const Node ra=x.p-c.point,rb=y.p-c.point;
    assert(std::abs(angular(a,ra)+angular(b,rb)-angular(x,ra)-angular(y,rb))<1.e-6);
    return hit;
}

void headOn(){
    double worstSpin=0.,rebound=0.;
    for(int i=0;i<shapes;++i){
        Body a{{-7.,0.},{22.,0.},0.,0.,1350.,1.24,i};
        Body b{{7.,0.},{-22.,0.},pi,0.,1350.,1.24,i};
        Contact c;
        assert(cast(a,b,a.velocity,b.velocity,0.,0.,c));
        a.p=a.p+a.velocity*c.time;b.p=b.p+b.velocity*c.time;
        auto hit=checked(a,b,c);
        assert(hit.normalImpulse>0. && std::abs(hit.tangentImpulse)<1.e-6);
        assert(std::abs(hit.closing-44.)<1.e-9 && std::abs(hit.deltaA-hit.deltaB)<1.e-9);
        assert(hit.spotA.x>.9999 && hit.spotB.x>.9999 && std::abs(hit.spotA.y)<1.e-8);
        assert(a.velocity.x<0. && b.velocity.x>0. && a.velocity.x>-2.);
        worstSpin=std::max({worstSpin,std::abs(a.omega),std::abs(b.omega)});
        rebound=b.velocity.x;
    }
    assert(worstSpin<1.e-8);
    std::printf("Symmetric head-on: 13 pairs, +/-22 m/s, rebound %.3f m/s, max |yaw rate| %.2e rad/s\n",rebound,worstSpin);
}

void playerDamage(){
    using Damage=jd::Damage;
    constexpr auto player=Damage::Owner::Player;
    const auto scaled=[](double reduced,double normal){
        assert(std::abs(reduced-.33*normal)<1.e-10);
    };
    for(auto layout:{Damage::Layout::Front,Damage::Layout::Mid,Damage::Layout::Rear}){
        Damage normal,owned;
        normal.layout=owned.layout=layout;
        for(double dv:{2.2,10.,10.,15.}){
            const double loss=normal.impact(.62,-.91,dv,1540.,12.);
            const double reduced=owned.impact(.62,-.91,dv,1540.,12.,player);
            scaled(reduced,loss);
            scaled(100.-owned.health,100.-normal.health);
            scaled(owned.engine,normal.engine);
            scaled(owned.cooling,normal.cooling);
            for(int i=0;i<4;++i)scaled(owned.wheel[i],normal.wheel[i]);
        }
        assert(normal.health<80. && owned.health>normal.health && owned.health<100.);
        for(int i=0;i<4;++i){
            scaled(owned.wheelImpact(i,2800.,1540.,player),normal.wheelImpact(i,2800.,1540.));
            scaled(owned.wheel[i],normal.wheel[i]);
        }
        normal.repair();owned.repair();
        assert(normal.health==100. && owned.health==100.);
        const double full=normal.impact(1.,0.,15.);
        assert(std::abs(full-100.*.5*1350.*(15.*15.-2.2*2.2)/560000.)<1.e-10);
        scaled(owned.impact(1.,0.,15.,1350.,0.,player),full);
    }
    // Scale before the HP cap. A very hard hit can still total the player.
    Damage normal,owned;
    assert(normal.impact(1.,0.,40.)==100.);
    const double first=owned.impact(1.,0.,40.,1350.,0.,player);
    assert(first>60. && first<65.);
    assert(owned.impact(-1.,0.,40.,1350.,0.,player)==100.-first && owned.health==0.);
    std::puts("Collision HP and parts: player x0.33, NPC x1, repeated contacts, kerbs, saturation and repair PASS");
}

void offsetAndSlide(){
    auto offset=[](double side,int i,int j){
        Body a{{-7.,side},{22.,0.},0.,0.,1350.,1.24,i};
        Body b{{7.,0.},{-18.,0.},pi,0.,1730.,1.36,j};
        Contact c;
        assert(cast(a,b,a.velocity,b.velocity,0.,0.,c));
        a.p=a.p+a.velocity*c.time;b.p=b.p+b.velocity*c.time;
        const auto hit=checked(a,b,c);
        assert(hit.normalImpulse>0. && hit.deltaA>hit.deltaB);
        if(std::abs(side)>.8)assert(hit.spotA.y*side<0.);
        return Node{a.omega,b.omega};
    };
    const auto right=offset(.86,0,12),left=offset(-.86,0,12);
    assert(std::abs(right.x)>.4 && std::abs(right.y)>.4 && length(right+left)<1.e-7);
    // Include asymmetric contact patches. A left-to-right sequential normal
    // solve used to produce 2.598 rad/s of bias on shapes 2 and 5 at 45 cm.
    double worst=0.;
    for(int i=0;i<shapes;++i)for(int j=0;j<shapes;++j)for(int k=0;k<=50;++k){
        const auto error=offset(.01*k,i,j)+offset(-.01*k,i,j);
        worst=std::max({worst,std::abs(error.x),std::abs(error.y)});
    }
    assert(worst<1.e-7);
    auto slide=[](double mu){
        Body a{{-2.,0.},{15.,23.},0.,0.,1100.,1.23};
        Body b{{2.,0.},{},0.,0.,2200.,1.31};
        const auto hit=checked(a,b,{{-1.,0.},{}},mu);
        assert(std::abs(hit.deltaA-2.*hit.deltaB)<1.e-9);
        const double rebound=.055+.15*std::exp(-15.*.11);
        assert(std::abs(hit.deltaA-10.*(1.+rebound))<1.e-8);
        assert(std::abs(hit.tangentImpulse-mu*hit.normalImpulse)<1.e-6);
        return a.at({2.,0.}).y-b.at({-2.,0.}).y;
    };
    const double smooth=slide(0.),rough=slide(.15);
    assert(smooth==23. && rough>0. && rough<smooth);
    std::printf("E46 vs patrol shape, mirrored 0.86 m offsets: yaw rates +Y %.3f / %.3f, -Y %.3f / %.3f rad/s\n",
        right.x,right.y,left.x,left.y);
    std::printf("%d mirrored pairs (offsets 0 to 50 cm by 1 cm), max yaw bias %.2e rad/s\n",
        shapes*shapes*51,worst);
    std::printf("1:2 mass, delta-v ratio 2:1, contact slip mu=0 / mu=0.15: %.3f / %.3f m/s\n",smooth,rough);
}

void pressing(){
    const double distance=hulls[0].front+hulls[12].rear;
    Body a{{-distance+.36,0.},{},0.,0.,1350.,1.24,0};
    Body b{{0.,0.},{},0.,0.,0.,1.36,12};
    jd::Damage car;
    Contact c;
    for(int i=0;i<20 && cast(a,b,{},{},0.,0.,c);++i){
        resolve(a,b,c);
        assert(energy(a)==0. && b.p.x==0. && b.p.y==0.);
    }
    assert(std::abs(a.p.x+distance)<.001);
    constexpr double dt=1./120.;
    int contacts=0;
    for(int tick=0;tick<600;++tick){
        a.velocity={.2,0.}; // sustained creep into a stationary obstacle
        const Node motion=a.velocity*dt;
        if(cast(a,b,motion,{},0.,0.,c)){
            a.p=a.p+motion*c.time;
            auto hit=resolve(a,b,c);
            assert(hit.deltaA>.199 && hit.deltaA<.201 && hit.deltaB==0.);
            car.impact(hit.spotA.x,hit.spotA.y,hit.deltaA,a.mass,hit.sliding);
            ++contacts;
        }else a.p=a.p+motion;
        car.advance(dt,0.,0.,0.);
        assert(length(b.velocity)==0. && b.omega==0. && length(b.p)==0.);
        assert(length(a.velocity)<.201 && std::abs(a.omega)<1.e-8);
    }
    assert(contacts>=590 && car.health==100. && std::abs(a.p.x+distance)<.001);
    std::printf("0.36 m initial overlap at rest, then 0.2 m/s creep: %d contacts in 5 s, final gap %.3f mm, health %.1f\n",
        contacts,(-distance-a.p.x)*1000.,car.health);
}

void mixedPairs(){
    std::mt19937 generator(798);
    auto unit=[&](){return double(generator())/generator.max();};
    constexpr double dt=.25;
    int cases=0;
    for(int i=0;i<shapes;++i)for(int j=0;j<shapes;++j)for(int k=0;k<12;++k){
        const Node origin{1800.*unit(),-1800.*unit()};
        const double side=22.*unit()-11.,speed=24.+30.*unit();
        auto vehicle=[&](int shape,double sign){
            return Body{origin+Node{-6.*sign,1.2*unit()-.6},{sign*speed,side},
                2.*pi*unit(),.65*unit()-.325,750.+1450.*unit(),.92+.65*unit(),shape};
        };
        auto a=vehicle(i,1.),b=vehicle(j,-1.);
        Contact c,d;
        auto detect=[](const Body& x,const Body& y,Contact& result){
            return cast(x,y,x.velocity*dt,y.velocity*dt,x.omega*dt,y.omega*dt,result);
        };
        assert(detect(a,b,c) && detect(b,a,d));
        assert(c.time>0. && c.time<1. && std::abs(c.time-d.time)<1.e-9);
        assert(length(c.n+d.n)<1.e-8 && length(c.point-d.point)<1.e-7);
        for(Body* car:{&a,&b}){
            car->p=car->p+car->velocity*(c.time*dt);
            car->yaw+=car->omega*(c.time*dt);
        }
        auto hit=checked(a,b,c,.6*unit());
        assert(hit.closing>0. && hit.normalImpulse>0.);
        ++cases;
    }
    std::printf("Seed 798: %d rotating two-body impacts, reciprocal sweeps, momentum, angular momentum, energy and friction cone PASS\n",cases);
}

int main(){
    footprints();
    highSpeed();
    headOn();
    playerDamage();
    offsetAndSlide();
    pressing();
    mixedPairs();
    std::puts("PASS");
}
