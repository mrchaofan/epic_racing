#include "Driver.h"
#include "City.h"
#include "Crash.h"
#include "Chaos/Convex.h"
#include "Physics/GenericPhysicsInterface.h"
#include "Engine/World.h"

namespace {
using namespace jd::crash;
using jd::Node;
struct CarMove {
    Body car;
    Node move{};
    double turn=0.;
    jd::Bot* agent=nullptr;
    FCarArt* art=nullptr;
    bool changed=false, active=false, parked=false, westDeck=false;
    int index=0;
    void advance(double fraction){
        car.p=car.p+move*fraction;car.yaw+=turn*fraction;
        move=move*(1.-fraction);turn*=1.-fraction;
    }
};
// Keep cooked shell queries on the game thread. One reusable Chaos convex
// prism per vehicle, with clearance above the road and the same XY outline.
const FPhysicsGeometry& RoadHull(int index){
    static TUniquePtr<Chaos::FConvex> shape[13];
    if(!shape[index]){
        TArray<Chaos::FConvex::FVec3Type> vertices;
        const auto& h=hulls[index];
        for(int j=0;j<h.count;j++)for(double z:{-55.,55.})
            vertices.Emplace(h.p[j].x*100.,h.p[j].y*100.,z);
        shape[index]=MakeUnique<Chaos::FConvex>(vertices,0.);
    }
    return *shape[index];
}
enum class SceneContact { None, Structure, StreetProp };
SceneContact scenery(AJDDriver* driver,const CarMove& m,Contact& c,FHitResult* worldHit=nullptr){
    const Body& a=m.car;
    const Node next=a.p+m.move;
    if(dot(m.move,m.move)<1.e-12 && std::abs(m.turn)<.00001)return SceneContact::None;
    const double terrain=jd::height(a.p.x,a.p.y,m.westDeck);
    const auto grade=jd::groundGradient(a.p,m.westDeck);
    const double yaw=a.yaw+.5*m.turn;
    jd::StepRide startRide{},endRide{};
    if(!m.agent && !m.westDeck){
        const auto& setup=driver->Car.setup;
        startRide=jd::stepPose(setup,jd::wheelSteps(setup,a.p,a.yaw));
        endRide=jd::stepPose(setup,jd::wheelSteps(setup,next,a.yaw+m.turn));
    }
    const double cosine=std::cos(yaw),sine=std::sin(yaw);
    const double pitch=grade.x*cosine+grade.y*sine+.5*(startRide.pitch+endRide.pitch);
    const double roll=grade.x*sine-grade.y*cosine+.5*(startRide.roll+endRide.roll);
    const FQuat rotation=FRotator(FMath::RadiansToDegrees(std::atan(pitch)),FMath::RadiansToDegrees(yaw),
        FMath::RadiansToDegrees(std::atan(roll))).Quaternion();
    const FVector start(a.p.x*100.,a.p.y*100.,(terrain+startRide.heave)*100.+73.);
    const FVector end(next.x*100.,next.y*100.,(jd::height(next.x,next.y,m.westDeck)+endRide.heave)*100.+73.);
    FHitResult hit;
    if(!FGenericPhysicsInterface::GeomSweepSingle(driver->GetWorld(),RoadHull(a.shape),rotation,hit,start,end,
        ECC_WorldStatic,FCollisionQueryParams(SCENE_QUERY_STAT(JDShape),false,driver),FCollisionResponseParams::DefaultResponseParam))return SceneContact::None;
    Node n{hit.Normal.X,hit.Normal.Y};
    if(length(n)<.4)return SceneContact::None;
    n=n*(1./length(n));
    const Node centre=a.p+m.move*hit.Time;
    Node point{hit.ImpactPoint.X*.01,hit.ImpactPoint.Y*.01};
    Polygon poly(a.shape,yaw);
    const double reach=poly.farthest(n*(-1.));
    const Node t=perp(n);
    double lo,hi;
    poly.face(n*(-1.),t,lo,hi);
    // Chaos can return the trace origin for an initial overlap.
    double side=hit.bStartPenetrating?.5*(lo+hi):std::clamp(dot(point-centre,t),lo,hi);
    if(lo<0 && hi>0 && std::abs(side)<.14)side=0;
    point=centre-n*reach+t*side;
    if(dot(n,a.at(point-centre))>=-.001 && !hit.bStartPenetrating)return SceneContact::None;
    c={n,point,hit.Time,hit.bStartPenetrating?std::max(.002,double(hit.PenetrationDepth)*.01):0.,0.};
    if(worldHit)*worldHit=hit;
    return IsCityStreetProp(hit.GetComponent())?SceneContact::StreetProp:SceneContact::Structure;
}
}
void AJDDriver::Repair(){
    if(Car.damage.health>=100.)return;
    Car.damage.repair();
    MyArt.Art.Repair();
    DamageNotice=0.;RepairNotice=2.5;
    UE_LOG(LogTemp,Display,TEXT("JD service complete | health %.1f"),Car.damage.health);
}

void AJDDriver::ResolveTraffic(double dt,jd::Node origin,double yaw,bool fixed){
    using namespace jd::crash;
    using DamageOwner=jd::Damage::Owner;
    constexpr double playerScale=jd::Damage::impactScale(DamageOwner::Player);
    constexpr int capacity=1+jd::Street::localFleet+ParkingSlots;
    const int fleet=Fleet.Num(),world=1+fleet+Parked.Num();
    CarMove frame[capacity]{};
    auto& player=frame[0];
    const jd::Node pos{Car.x,Car.y},f=forward(Car.yaw);
    const jd::Node velocity=rotate({Car.u,Car.v},f);
    RefreshTraffic(dt,pos,velocity);
    player.car={origin,velocity,yaw,Car.r,fixed?0.:Car.setup.mass,Car.setup.yawK,Car.car};
    player.move=pos-origin;player.turn=jd::wrap(Car.yaw-yaw);
    player.art=&MyArt.Art;player.active=true;player.westDeck=Street.westDeck;
    // Key police poses by physical unit, since pursuit may swap the leader.
    for(int i=0;i<fleet;i++){
        auto& b=Street.cars[i];
        auto& q=frame[1+(b.patrolUnit?b.patrolUnit:i)];
        q.car.p=b.p;q.car.yaw=b.yaw;q.active=b.visible;
    }
    Street.tick(dt,pos,velocity,Eyes);
    for(int j=0;j<world-1;j++){
        const bool parked=j>=fleet;
        auto& b=parked?Parked[j-fleet]:Street.cars[j];
        const int id=b.patrolUnit?b.patrolUnit:j;
        if(!parked && b.outOfService && !Street.wanted() && b.disabledTime>16. && jd::dist(pos,b.p)>495.){
            // Restore a unit only after the pursuit, outside the draw range.
            b.damage.repair();b.outOfService=false;b.disabledTime=b.skid=b.stun=0.;
            b.coast={};b.spinRate=b.speed=0.;
            Fleet[id].Art.Repair();
        }
        auto& q=frame[1+id];
        const int model=parked?(j-fleet+2)%jd::Sim::count():FleetModel(j);
        if(parked){
            b.ageNotice(dt);
            q.car.p=b.p;q.car.yaw=b.yaw;q.active=true;
            if(b.skid>0 || b.outOfService)b.recover(dt,true);
            else if(b.damage.health<100.)b.damage.advance(dt,0.,0.,0.);
        }
        if(!q.active || !b.visible || std::abs(b.p.x-pos.x)>165. || std::abs(b.p.y-pos.y)>165.){
            q.active=false;continue;
        }
        q.agent=&b;q.index=j;q.parked=parked;q.westDeck=b.westDeck;
        q.art=parked?&Stationary[j-fleet].Art:&Fleet[id].Art;
        q.move=b.p-q.car.p;q.turn=jd::wrap(b.yaw-q.car.yaw);
        const auto& spec=jd::Sim::spec(model);
        q.car.shape=b.patrolUnit?12:model;
        b.damage.layout=model==2?jd::Damage::Layout::Rear:
            (model==5 || model==8 || model==11)?jd::Damage::Layout::Mid:jd::Damage::Layout::Front;
        q.car.mass=b.patrolUnit?1540.:spec.mass;
        q.car.k=spec.yawK;
        q.car.velocity=q.move*(1./dt);q.car.omega=q.turn/dt;
    }
    auto separated=[](const CarMove& a,const CarMove& b){
        return !jd::sameLevel(a.car.p,a.westDeck,b.car.p,b.westDeck);
    };
    double remaining=dt;
    int patrolEvidence=0;
    double strongest=0.,approach=0.;
    // Resolve in order of contact, including secondary strikes into another
    // vehicle or a wall in the remaining fraction of the same fixed step.
    bool paired[capacity][capacity+1]{};
    for(int pass=0;pass<8;pass++){
        int ia=-1,ib=-1;
        SceneContact worldContact=SceneContact::None;
        FHitResult worldHit;
        Contact earliest{};earliest.time=1.00001;
        for(int i=0;i<world;i++){
            const auto& x=frame[i];if(!x.active)continue;
            Contact c;
            if(!paired[i][world] && (!i || x.changed || x.agent->skid>0. || x.agent->outOfService ||
                (x.agent->patrolUnit && Street.wanted()))){
                FHitResult hit;
                const auto contact=scenery(this,x,c,&hit);
                if(contact!=SceneContact::None && c.time<earliest.time){
                    earliest=c;ia=i;ib=world;worldContact=contact;
                    worldHit=hit;
                }
            }
            for(int k=i+1;k<world;k++){
                const auto& y=frame[k];
                if(!y.active || paired[i][k] || separated(x,y) || (x.parked && y.parked && x.agent->skid==0. && y.agent->skid==0.))continue;
                if(cast(x.car,y.car,x.move,y.move,x.turn,y.turn,c) && c.time<earliest.time){
                    earliest=c;ia=i;ib=k;
                }
            }
        }
        if(ia<0)break;
        paired[ia][ib]=true;
        const double fraction=std::clamp(earliest.time,0.,1.);
        for(auto& q:frame)if(q.active)q.advance(fraction);
        remaining*=1.-fraction;
        CarMove wall{};
        auto& x=frame[ia];auto& y=ib==world?wall:frame[ib];
        const bool streetProp=ib==world && worldContact==SceneContact::StreetProp;
        const auto fixture=streetProp?CityPropContact(worldHit):FCityPropContact{};
        if(fixture.Mass>0.){
            y.car.mass=fixture.Mass;
            y.car.p=earliest.point;
        }
        const double into=std::max(0.,-dot(x.car.velocity,earliest.n));
        const auto r=resolve(x.car,y.car,earliest,fixture.Mass>0.?.25:ib==world?.41:.32);
        const auto impulse=earliest.n*(-r.normalImpulse)+perp(earliest.n)*(-r.tangentImpulse);
        const bool knocked=fixture.Mass>0. && r.normalImpulse>1. &&
            KnockDownCityProp(fixture,{impulse.x,impulse.y,0.});
        if(knocked)paired[ia][world]=false;
        auto apply=[&](CarMove& q,jd::Node spot,double dv){
            if(!q.active || !q.car.mass)return 0.;
            q.changed=true;
            q.move=q.car.velocity*remaining;
            q.car.omega=std::clamp(q.car.omega,-7.,7.);
            q.turn=q.car.omega*remaining;
            double loss=0.;
            if(!streetProp || knocked){
                auto& damage=q.agent?q.agent->damage:Car.damage;
                const auto owner=q.agent?DamageOwner::NPC:DamageOwner::Player;
                loss=damage.impact(spot.x,spot.y,dv,q.car.mass,r.sliding,owner);
                // Keep dents and impact feedback at the original physical threshold.
                if(loss>.035*jd::Damage::impactScale(owner))q.art->Dent(spot.x,spot.y,dv);
            }
            if(q.agent)q.agent->impulse(q.car.velocity,q.car.omega,dv);
            return loss;
        };
        const double lost=apply(x,r.spotA,r.deltaA),other=apply(y,r.spotB,r.deltaB);
        if(ia==0 && !fixed){
            const bool cop=y.agent && y.agent->patrolUnit;
            if(cop && r.deltaB>strongest){patrolEvidence=y.index;strongest=r.deltaB;approach=into;}
            if(knocked || (r.deltaA>.55 && (Clock-LastImpact>.15 || lost>.35*playerScale))){
                ++ImpactCount;
                LastImpact=Clock;
                CrashPulse=std::max(CrashPulse,std::clamp(r.deltaA/14.,0.,streetProp?.28:1.));
                CrashSide=std::clamp(1.3*r.spotA.y,-1.,1.);
                Crunch=std::max(Crunch,std::clamp(r.deltaA/14.,.05,streetProp?.32:1.));
                Grind=std::max(Grind,std::clamp(std::abs(r.sliding)/16.,0.,streetProp?.22:1.));
                if(!streetProp){
                    const auto p=earliest.point;
                    Impacts.Hit({p.x*100.,p.y*100.,53.+100.*jd::height(p.x,p.y,Street.westDeck)},
                        {earliest.n.x,earliest.n.y,0.},r.deltaA,r.sliding,Street.westDeck);
                }
                UE_LOG(LogTemp,Display,TEXT("JD collision at %.3f | %s | %.2f %.2f | close %.2f slide %.2f | dv %.3f %.3f | loss %.2f %.2f | health %.2f | yaw %.3f"),
                    Clock,cop?TEXT("patrol"):streetProp?TEXT("fixture"):ib==world?TEXT("wall"):y.parked?TEXT("parked"):TEXT("traffic"),
                    r.spotA.x,r.spotA.y,r.closing,r.sliding,r.deltaA,r.deltaB,lost,other,Car.damage.health,x.car.omega);
            }
            if(lost>.035*playerScale || other>.035)DamageNotice=3.5;
        }
    }
    // A collision can change yaw, and a second vehicle can press the first
    // against a rail. Project the final poses, without a second damage event.
    bool check=false;
    for(auto& q:frame)if(q.active){q.advance(1.);check|=q.changed;}
    double residual=0.;
    if(check)for(int pass=0;pass<=6;pass++){
        residual=0.;
        const bool measure=pass==6;
        for(int i=0;i<world;i++){
            auto& x=frame[i];
            if(!x.active)continue;
            for(int j=i+1;j<world;j++){
                auto& y=frame[j];
                if(!y.active || !(x.changed||y.changed) || separated(x,y))continue;
                Contact c;
                if(!sweep(x.car,y.car,{},{},c) || c.depth<.00025)continue;
                residual=std::max(residual,c.depth);
                if(measure)continue;
                const double ma=x.car.inverse(),mb=y.car.inverse();
                if(ma+mb==0.)continue;
                const double amount=std::min(.16,c.depth+.0003)/(ma+mb);
                x.car.p=x.car.p+c.n*(ma*amount);
                y.car.p=y.car.p-c.n*(mb*amount);
                x.changed|=ma>0.;y.changed|=mb>0.;
            }
        }
        for(auto& q:frame)if(q.changed){
            Contact c;
            q.move={.0001,0.}; // trigger the Chaos initial overlap / MTD query
            if(scenery(this,q,c)!=SceneContact::None && c.depth>0.){
                residual=std::max(residual,c.depth);
                if(!measure)q.car.p=q.car.p+c.n*std::min(.18,c.depth+.001);
            }
            q.move={};
        }
        if(residual<.00025)break;
    }
    MaxOverlap=std::max(MaxOverlap,residual);
    CompressionRun=residual>.002?CompressionRun+1:0;
    LongestCompression=std::max(LongestCompression,CompressionRun);
    for(auto& q:frame)if(q.changed){
        if(q.agent){
            jd::updateDeck(q.agent->westDeck,q.agent->p,q.car.p);
            q.agent->p=q.car.p;q.agent->yaw=q.car.yaw;
        }
        else{
            Car.x=q.car.p.x;Car.y=q.car.p.y;Car.yaw=q.car.yaw;Car.r=q.car.omega;
            const auto v=local(q.car.velocity,forward(Car.yaw));
            Car.u=v.x;Car.v=v.y;
        }
    }
    if(patrolEvidence)Street.policeImpact(patrolEvidence,strongest,approach,Eyes);
}

namespace {
constexpr float cameraRadius=23.f;
constexpr double cameraSkin=4.;
}

// The camera sweep covers scenery. Use the rendered poses for traffic
// because a fast patrol is drawn between physics ticks.
double AJDDriver::CameraVehicleFloor(FVector eye) const{
    double floor=-1.e9;
    auto cover=[&](const FJDVisual& visual,int model){
        const AActor* actor=visual.Owner;
        if(!actor || actor->IsHidden())return;
        const FVector delta=eye-actor->GetActorLocation();
        if(delta.Z< -220. || delta.SizeSquared2D()>FMath::Square(335.))return;
        const FVector local=FRotator(0.,actor->GetActorRotation().Yaw,0.).UnrotateVector(delta);
        const auto& hull=jd::crash::hulls[model];
        const double padding=cameraRadius+cameraSkin;
        if(local.X < -100.*hull.rear-padding || local.X > 100.*hull.front+padding ||
           std::abs(local.Y)>100.*hull.half+padding+16.)return;
        const double roof=model==12?174.:168.;
        floor=std::max(floor,actor->GetActorLocation().Z+roof+padding);
    };
    for(int i=0;i<Fleet.Num();++i)cover(Fleet[i],i>0 && i<jd::Street::firstCivilian?12:FleetModel(i));
    for(int i=0;i<Stationary.Num();++i)cover(Stationary[i],(i+2)%12);
    return floor;
}

FVector AJDDriver::CameraClearance(FVector eye,FVector centre,float dt){
    const auto pivot=centre+FVector(0,0,135.);
    auto d=eye-pivot;
    double need=0.;
    auto avoid=[&](const jd::Bot& b){
        if(!b.visible)return;
        const double dx=100.*b.p.x-pivot.X,dy=100.*b.p.y-pivot.Y;
        if(std::abs(dx)>1200. || std::abs(dy)>1200.)return;
        const FVector r(dx,dy,100.*jd::height(b.p.x,b.p.y,b.westDeck)-pivot.Z);
        if(r.Z>220.)return;
        const double t=FMath::Clamp(FVector::DotProduct(FVector(r.X,r.Y,0.),d)/std::max(1.,d.SizeSquared2D()),0.,1.);
        if(t<.17)return;
        auto delta=r-d*t;
        double near=delta.Size2D();
        if(near>310)return;
        double rise=FMath::Clamp((r.Z+193.-d.Z*t)/std::max(.34,t),0.,188.);
        need=std::max(need,rise*(1.-FMath::SmoothStep(178.,310.,near)));
    };
    for(const auto& q:Street.cars)avoid(q);
    for(const auto& q:Parked)avoid(q);
    ChaseLift=FMath::Lerp(ChaseLift,need,1.-std::exp(-dt*(need>ChaseLift?22.:6.)));
    eye.Z+=ChaseLift;
    // If the boom is forced inside the player, pivot up over the roof.
    eye.Z=std::max(eye.Z,centre.Z+265.-.27*(eye-centre).Size2D());
    const auto sphere=FCollisionShape::MakeSphere(cameraRadius);
    auto retract=[&](FVector from,FVector to){
        FHitResult hit;
        if(!GetWorld()->SweepSingleByChannel(hit,from,to,FQuat::Identity,ECC_Camera,sphere))return to;
        if(hit.bStartPenetrating)
            return hit.Location+hit.Normal*(hit.PenetrationDepth+cameraSkin);
        return hit.Location-(to-from).GetSafeNormal()*cameraSkin;
    };
    eye=retract(pivot,eye);
    // The soft boom lift keeps the car in view. Apply an immediate minimum
    // if the final eye enters a roof envelope, including after wall retraction.
    const double floor=CameraVehicleFloor(eye);
    if(eye.Z<floor){
        eye=retract(eye,FVector(eye.X,eye.Y,floor));
        if(eye.Z<floor)
            eye=retract(pivot,centre+FVector(0,0,260.));
    }
    return eye;
}

#if !UE_BUILD_SHIPPING
bool AJDDriver::CheckCameraClearance(){
    const double lift=ChaseLift;
    ChaseLift=0.;
    const auto sphere=FCollisionShape::MakeSphere(cameraRadius);
    // The concrete practice gate is a positive control for scenery sweeps.
    const FVector gate(16851.,33400.,100.*jd::height(168.51,334.)+2.4);
    const FVector beyond=gate+FVector(0,-800,172);
    FHitResult wall;
    const bool wallControl=GetWorld()->SweepSingleByChannel(wall,gate+FVector(0,0,135),
        beyond,FQuat::Identity,ECC_Camera,sphere);
    const FVector wallEye=CameraClearance(beyond,gate,0.);
    const bool wallClear=wallEye.Y>beyond.Y+100. &&
        !GetWorld()->OverlapBlockingTestByChannel(wallEye,FQuat::Identity,ECC_Camera,sphere);
    // Place a candidate eye at the staged patrol's actual pose. Zero blend
    // time isolates immediate clearance from the smooth presentation lift.
    const FVector parked=Fleet[1].Owner->GetActorLocation();
    const FVector near=parked+FVector(0,0,151);
    const double needed=CameraVehicleFloor(near)-near.Z;
    const FVector carEye=CameraClearance(near,parked+FVector(600,0,0),0.);
    const bool carClear=carEye.Z>=near.Z+needed-.01 &&
        carEye.Z>=CameraVehicleFloor(carEye)-.01 &&
        !GetWorld()->OverlapBlockingTestByChannel(carEye,FQuat::Identity,ECC_Camera,sphere);
    ChaseLift=lift;
    const bool pass=wallControl && wallClear && needed>20. && carClear;
    UE_LOG(LogTemp,Display,TEXT("JD camera clearance %s | gate sweep %d | retract %.1f cm | parked car needs %.1f cm | rise %.1f cm"),
        pass?TEXT("PASS"):TEXT("FAIL"),int(wallControl),wallEye.Y-beyond.Y,needed,carEye.Z-near.Z);
    return pass;
}
#endif
