#include "TyreTracks.h"
#include "RoadSteps.h"
#include "RoadSurface.h"
#include "ProceduralMeshComponent.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include <algorithm>
#include <cmath>

void FJDTyreTracks::Prepare(AActor* Host){
    Rubber=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDSkid.M_JDSkid"));
    if(!Rubber.IsValid())return;
    Triangles.Reserve(6*Capacity);
    for(int i=0;i<Capacity*4;i+=4)
        Triangles.Append({i,i+1,i+2,i+1,i+3,i+2});
    // A registered component owns the material through GC even before braking.
    auto* G=NewObject<UProceduralMeshComponent>(Host);
    G->SetMaterial(0,Rubber.Get());
    Host->AddInstanceComponent(G);
    Tiles[0].Geometry=G;
}
void FJDTyreTracks::ResetContacts(){
    for(auto& tip:Contact)tip=FTip{};
}
void FJDTyreTracks::Ribbon(const FTip& A,const FTip& B){
    FTile& tile=Tiles[Next/Capacity];
    int first=(Next%Capacity)*4;
    if(!first){
        tile.XYZ.Init(A.Position*100.,4*Capacity);
        tile.UV.Init(FVector2D(0.,0.),4*Capacity);
        tile.Tint.Init(FColor(0,0,0,0),4*Capacity);
    }
    for(int j=0;j<4;j++){
        const auto& knot=j<2?A:B;
        auto P=knot.Position+knot.Half*((j&1)?1.:-1.);
        // Re-evaluate each edge across the crowned grade. Clear the road
        // paint at 23 mm and avoid projecting onto walls, wheels or the body.
        P.Z=jd::height(P.X,P.Y,knot.WestDeck)+(knot.WestDeck?0.:jd::stepSupport({P.X,P.Y}))+.029;
        tile.XYZ[first+j]=P*100.;
        tile.UV[first+j]=FVector2D(j&1,knot.Distance*.64);
        tile.Tint[first+j]=FColor(255,255,255,uint8(knot.Strength*255.));
    }
    tile.Dirty=true;
    Next=(Next+1)%(Capacity*Count);
    ++Segments;
}
void FJDTyreTracks::Record(const jd::Sim& c,const jd::Input& input,double dt,bool westDeck){
    const double speed=std::hypot(c.u,c.v);
    if(!Rubber.IsValid())return;
    if(speed<.4){ResetContacts();return;}
    const FVector F(std::cos(c.yaw),std::sin(c.yaw),0.),R(-F.Y,F.X,0.);
    auto ramp=[](double x){return std::clamp(x,0.,1.);};
    for(int i=0;i<4;i++){
        FTip& prev=Contact[i];
        const bool rear=i>=2;
        const double side=(i&1)?1.:-1.,halfTrack=side*c.setup.track*.5;
        const double longSlip=c.slip[i]*(c.u<0.?-1.:1.);
        const double lateral=std::abs(c.angle[i]);
        const double pressure=std::clamp(c.load[i]/(c.setup.mass*2.4525),0.,1.4);
        // Near-peak braking leaves lighter deposits. Locked wheels and
        // loaded, power-sliding tyres leave broader, darker ones.
        const double brake=ramp((c.brake-.53)*2.7)*ramp((-longSlip-.048)/.079);
        const double lock=ramp((-longSlip-.16)/.54)*std::max(c.brake,rear?input.handbrake:0.);
        const double drift=ramp((lateral-.163)/.26)*ramp((speed-3.)/6.);
        const double spin=ramp((longSlip-.179)/.46)*c.throttle;
        const double abrasion=std::max({brake*.36,lock*.81,drift*.71,spin*.66});
        const double target=std::min(.9,abrasion*std::sqrt(pressure)*ramp((speed-1.2)/2.8));
        if(target<.018 && !prev.Live)continue;
        FVector p=FVector(c.x,c.y,0.)+F*(c.setup.wheelbase*(rear?-.5:.5))+R*halfTrack;
        if(jd::looseSurface(p.X,p.Y)){prev.Live=false;continue;}
        const double steer=rear?0.:std::atan2(c.setup.wheelbase*std::tan(c.steer),c.setup.wheelbase-halfTrack*std::tan(c.steer));
        FVector half=(R*std::cos(steer)-F*std::sin(steer))*(c.car==6?.086:.111);
        const double distance=FVector::Dist2D(prev.Position,p);
        if(!prev.Live || distance>1.8){
            prev={p,half,0.,0.,target>=.018,westDeck};
            continue;
        }
        if(distance<.17 && target>.018)continue;
        double a=target>0.?prev.Strength+(target-prev.Strength)*ramp(std::max(dt*22.,distance*2.7)):0.;
        FTip now{p,half,prev.Distance+distance,a,target>=.018,westDeck};
        if(distance>.007 && (prev.Strength>.012||a>.012)){
            Ribbon(prev,now);
            Deposited[i]+=distance;
        }
        prev=now;
    }
}
void FJDTyreTracks::Render(AActor* Host){
    for(auto& tile:Tiles){
        if(!tile.Dirty)continue;
        auto* G=tile.Geometry.Get();
        if(!G){
            G=NewObject<UProceduralMeshComponent>(Host);
            Host->AddInstanceComponent(G);
            tile.Geometry=G;
        }
        if(!G->IsRegistered()){
            G->SetAbsolute(true,true,true);
            G->SetWorldTransform(FTransform::Identity);
            G->SetCastShadow(false);
            G->SetCanEverAffectNavigation(false);
            G->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            G->SetGenerateOverlapEvents(false);
            G->SetCullDistance(18500.f);
            G->SetMaterial(0,Rubber.Get());
            G->CreateMeshSection(0,tile.XYZ,Triangles,{},tile.UV,tile.Tint,{},false);
            G->RegisterComponent();
        }else G->UpdateMeshSection(0,tile.XYZ,{},tile.UV,tile.Tint,{});
        tile.Dirty=false;
    }
}
