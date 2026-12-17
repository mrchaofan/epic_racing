#include "TyreEffects.h"
#include "TyreEmission.h"
#include "RoadSurface.h"
#include "RoadSteps.h"
#include "ProceduralMeshComponent.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include <algorithm>
#include <cmath>

void FJDTyreEffects::Prepare(AActor* Host)
{
    if(Mesh.IsValid() || !IsValid(Host))return;
    auto* material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDTyreClouds.M_JDTyreClouds"));
    if(!material)return;
    auto* component=NewObject<UProceduralMeshComponent>(Host);
    Host->AddInstanceComponent(component);
    component->SetAbsolute(true,true,true);
    component->SetWorldTransform(FTransform::Identity);
    component->SetCastShadow(false);
    component->SetCanEverAffectNavigation(false);
    component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    component->SetGenerateOverlapEvents(false);
    component->SetMaterial(0,material);
    component->SetVisibility(false);
    Active.Reserve(Capacity);
    Positions.Init(FVector::ZeroVector,4*Capacity);
    UV.Init(FVector2D::ZeroVector,4*Capacity);
    Tint.Init(FColor(0,0,0,0),4*Capacity);
    TArray<int32> triangles;
    triangles.Reserve(6*Capacity);
    for(int i=0;i<4*Capacity;i+=4)triangles.Append({i,i+1,i+2,i+1,i+3,i+2});
    component->CreateMeshSection(0,Positions,triangles,{},UV,Tint,{},false);
    component->RegisterComponent();
    Mesh=component;
}

void FJDTyreEffects::Step(const jd::Sim& c,double dt,bool westDeck,bool emit)
{
    if(!Mesh.IsValid() || dt<=0.)return;
    const FVector location(c.x,c.y,0.);
    if(LastCar!=c.car || FVector::DistSquared(location,Last)>144.){
        Active.Reset();
        for(auto& state:Source)state=FSource{};
        LastCar=c.car;
    }
    Last=location;
    Time+=dt;
    const FVector wind(.59+.24*std::sin(Time*.84),-.31+.29*std::sin(.56*Time),0.);
    for(int i=Active.Num()-1;i>=0;--i){
        FCloud& p=Active[i];
        p.Age+=dt;
        if(p.Age>=p.Life){Active.RemoveAtSwap(i,1,EAllowShrinking::No);continue;}
        const bool chip=p.Tile==15, dust=p.Tile>=11;
        const double t=p.Age/p.Life;
        if(chip){
            p.Velocity.Z-=9.81*dt;
        }else{
            // Dissipating wake, ambient crosswind, buoyancy and two travelling
            // vortices. Position is in world metres, independent of the car.
            const double swirl=std::sin(p.Position.X*1.46+.86*p.Position.Y-2.1*Time);
            const double curl=std::cos(p.Position.Y*1.83-.62*p.Position.X+1.87*Time);
            const double lift=dust?.08-.46*t:.85-.27*t;
            const FVector flow=wind+FVector(.41*swirl,.47*curl,lift+.17*swirl);
            p.Velocity+=(flow-p.Velocity)*std::min(1.,dt*(dust?2.21:1.87));
        }
        p.Position+=p.Velocity*dt;
        const double floor=jd::height(p.Position.X,p.Position.Y,p.WestDeck);
        if(chip && p.Position.Z<floor+.04){
            Active.RemoveAtSwap(i,1,EAllowShrinking::No);
            continue;
        }
        p.Position.Z=std::max(p.Position.Z,floor+.05);
        p.Angle+=p.Spin*dt;
        p.Radius+=p.Growth*dt*(1.-.61*t);
    }
    // Keep existing clouds moving during a countdown, garage visit or impact.
    if(!emit){
        for(auto& state:Source){
            state.Heat*=std::max(0.,1.-2.8*dt);
            state.CloudBudget=state.ChipBudget=0.;
        }
        return;
    }
    auto random=[&](double low,double high){return low+(high-low)*Random.FRand();};
    const FVector forward(std::cos(c.yaw),std::sin(c.yaw),0.),right(-forward.Y,forward.X,0.);
    const double speed=std::hypot(c.u,c.v);
    for(int i=0;i<4;++i){
        auto& state=Source[i];
        const double side=(i&1)?1.:-1.;
        FVector contact=location+forward*((i<2?.5:-.5)*c.setup.wheelbase)+right*(side*.5*c.setup.track);
        const bool loose=jd::looseSurface(contact.X,contact.Y);
        const auto sliding=jd::tyreEmission(c,i,loose);
        const double power=loose?sliding.dust:sliding.smoke;
        state.Heat+=(sliding.smoke-state.Heat)*std::min(1.,dt*(sliding.smoke>state.Heat?7.2:2.8));
        if(power<.008){state.CloudBudget=state.ChipBudget=0.;continue;}
        const double density=loose?power:power*(.24+.76*state.Heat);
        const double rate=loose?6.+25.*density:4.+density*(24.+std::min(33.,speed*1.6));
        state.CloudBudget+=dt*rate;
        state.ChipBudget=loose?state.ChipBudget+dt*power*10.:0.;
        auto spawn=[&](bool chip){
            if(Active.Num()>=Capacity)return;
            FCloud p;
            p.WestDeck=westDeck;
            p.Tile=chip?15:loose?Random.RandRange(11,14):Random.RandRange(0,10);
            const double scuff=std::clamp((sliding.wheel-sliding.longitudinal)*.148,-3.9,3.9);
            const double wake=std::clamp(c.u*(loose?.23:.44),-10.,10.)-scuff;
            p.Position=contact+forward*random(-.12,.08)+right*(side*random(.035,.154));
            p.Position.Z=jd::height(p.Position.X,p.Position.Y,p.WestDeck)+(westDeck?0.:jd::stepSupport({p.Position.X,p.Position.Y}))+random(.085,.185);
            p.Velocity=forward*(wake+random(-.54,.42))+
                       right*(side*random(.12,1.21)-.114*sliding.lateral);
            p.Velocity.Z=random(.48,1.24);
            p.Angle=random(0.,6.283185);
            p.Spin=random(-1.05,1.05);
            p.Aspect=random(.85,1.33);
            p.Radius=random(.19,.31);
            p.Growth=random(1.13,1.68);
            p.Life=random(1.48,2.15);
            p.Alpha=random(.31,.455)*density;
            // At road speed the air entrains the plume over a longer tyre path.
            const double running=jd::cloudRamp(speed/14.);
            p.Velocity.Z*=1.+.49*running;
            p.Growth*=1.+.36*running;
            p.Radius*=1.+.68*running;
            p.Alpha*=1.+.91*running;
            if(loose){
                p.Velocity.Z*=.64;
                p.Life*=.84;
                p.Alpha*=1.19;
                p.Growth*=.81;
                if(chip){
                    p.Radius=random(.013,.034);p.Growth=0.;
                    p.Velocity.Z=random(1.,2.53);
                    p.Velocity+=right*random(-1.6,1.6)-forward*std::clamp(c.u*.27,-7.,7.);
                    p.Life=.69;p.Alpha=.87;p.Spin*=11.;
                }
                ++DustCount;
            }else ++SmokeCount;
            Active.Add(p);
        };
        if(state.CloudBudget>=1.){state.CloudBudget-=1.;spawn(false);}
        if(state.ChipBudget>=1.){state.ChipBudget-=1.;spawn(true);}
    }
}

void FJDTyreEffects::Draw(AActor* Host,FVector Eye)
{
    auto* mesh=Mesh.Get();
    if(!mesh || !IsValid(Host))return;
    if(Active.IsEmpty()){
        if(mesh->IsVisible())mesh->SetVisibility(false);
        return;
    }
    Eye*=.01;
    // Sort the visible bank, not the simulation pool. Render frame rate must
    // never influence which wheel gets the next random particle sample.
    struct FSort {double Range;int Id;};
    TArray<FSort,TInlineAllocator<Capacity>> sorted;
    for(int i=0;i<Active.Num();++i){
        const double range=FVector::DistSquared(Eye,Active[i].Position);
        if(range<110.*110.)sorted.Add({range,i});
    }
    sorted.Sort([](const FSort& a,const FSort& b){return a.Range>b.Range;});
    int k=0;
    for(const auto& row:sorted){
        const auto& p=Active[row.Id];
        FVector facing=(Eye-p.Position).GetSafeNormal();
        FVector right=(facing^FVector::UpVector).GetSafeNormal();
        if(right.IsNearlyZero())right=FVector::YAxisVector;
        const FVector up=right^facing;
        const double a=std::cos(p.Angle),b=std::sin(p.Angle);
        const FVector width=(right*a+up*b)*(p.Radius*p.Aspect);
        const FVector height=(up*a-right*b)*p.Radius;
        const double t=p.Age/p.Life;
        const bool chip=p.Tile==15,dust=p.Tile>=11;
        const double age=chip?1.:jd::cloudRamp(t/.021);
        const double nearFade=jd::cloudRamp((std::sqrt(row.Range)-.55)/1.32);
        const double fade=age*(1.-jd::cloudRamp((t-.13)/.87))*p.Alpha*nearFade;
        const FLinearColor tint=chip?FLinearColor(.32,.20,.086):
            dust?FLinearColor(.61,.395,.215):FLinearColor(.76,.805,.857);
        for(int j=0;j<4;++j){
            const double u=j&1,v=j/2;
            const FVector delta=width*(2.*u-1.)+height*(1.-2.*v);
            Positions[k]=(p.Position+delta)*100.;
            const double light=.84+.14*delta.Z/p.Radius;
            Tint[k]=FLinearColor(tint.R*light,tint.G*light,tint.B*light,fade).ToFColor(false);
            UV[k]=FVector2D((p.Tile%4+.014+.972*u)*.25,(p.Tile/4+.014+.972*v)*.25);
            ++k;
        }
    }
    if(!k){mesh->SetVisibility(false);return;}
    // Collapse unused quads to a local point. No translucent pixels are drawn.
    while(k<Positions.Num()){
        Positions[k]=Positions[0];
        Tint[k]=FColor(0,0,0,0);
        ++k;
    }
    mesh->UpdateMeshSection(0,Positions,{},UV,Tint,{});
    if(!mesh->IsVisible())mesh->SetVisibility(true);
}
