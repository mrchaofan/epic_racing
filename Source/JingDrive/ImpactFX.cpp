#include "ImpactFX.h"
#include "Roads.h"
#include "ProceduralMeshComponent.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr int32 ImpactCapacity[]={88,38,32};
double impactFade(double x){
    x=std::clamp(x,0.,1.);
    return x*x*(3.-2.*x);
}
}

void FJDImpactFX::Prepare(AActor* Host){
    if(Mesh.IsValid() || !IsValid(Host))return;
    auto* metal=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDHero.M_JDHero"));
    auto* clouds=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDTyreClouds.M_JDTyreClouds"));
    if(!metal || !clouds)return;
    auto* component=NewObject<UProceduralMeshComponent>(Host);
    Host->AddInstanceComponent(component);
    component->SetAbsolute(true,true,true);
    component->SetWorldTransform(FTransform::Identity);
    component->SetCastShadow(false);
    component->SetCanEverAffectNavigation(false);
    component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    component->SetGenerateOverlapEvents(false);
    component->SetVisibility(false);
    for(int k=0;k<KindCount;++k){
        auto& bank=Batch[k];
        const int n=ImpactCapacity[k];
        bank.Live.Reserve(n);
        bank.Points.Init(FVector::ZeroVector,4*n);
        bank.Normals.Init(FVector::UpVector,4*n);
        bank.UV.Init(FVector2D::ZeroVector,4*n);
        bank.Colors.Init(FColor::White,4*n);
        TArray<int32> indices;
        indices.Reserve(6*n);
        // Clockwise front winding matches the (v x u) normal below.
        for(int j=0;j<4*n;j+=4)indices.Append({j,j+2,j+1,j+1,j+2,j+3});
        if(k==Steam)component->SetMaterial(k,clouds);
        else{
            auto* surface=UMaterialInstanceDynamic::Create(metal,component);
            const bool hot=k==Spark;
            surface->SetVectorParameterValue(TEXT("Color"),hot?FLinearColor(1.f,.32f,.045f):FLinearColor(.064f,.071f,.079f));
            surface->SetScalarParameterValue(TEXT("Emission"),hot?16.f:0.f);
            surface->SetScalarParameterValue(TEXT("Metallic"),hot?.1f:.55f);
            surface->SetScalarParameterValue(TEXT("Roughness"),hot?.8f:.33f);
            surface->SetScalarParameterValue(TEXT("Coat"),0.f);
            surface->SetScalarParameterValue(TEXT("SkyReflection"),hot?0.f:.084f);
            component->SetMaterial(k,surface);
        }
        component->CreateMeshSection(k,bank.Points,indices,bank.Normals,bank.UV,bank.Colors,{},false);
        component->SetMeshSectionVisible(k,false);
    }
    component->RegisterComponent();
    Mesh=component;
}

void FJDImpactFX::Hit(FVector worldPointCm,FVector direction,double dv,double tangentialSpeed,bool westDeck){
    if(!Mesh.IsValid() || worldPointCm.ContainsNaN() || direction.ContainsNaN() ||
       !std::isfinite(dv) || !std::isfinite(tangentialSpeed))return;
    const double normal=std::clamp(std::abs(dv),0.,40.);
    const double sliding=std::min(std::abs(tangentialSpeed),45.);
    const double scrape=impactFade((sliding-6.)/12.)*impactFade((normal-1.5)/3.);
    const double crush=impactFade((normal-3.)/17.);
    const double amount=std::min(1.,crush+.44*scrape);
    if(amount<.008)return;
    FVector n=direction.GetSafeNormal();
    if(n.IsNearlyZero())return;
    const FVector point=worldPointCm*.01;
    // Deduplicate solver contacts. A long grinding slide may still throw
    // isolated sparks, but does not shed a fresh panel each physics step.
    const bool repeat=LastAge<.24 && FVector::DistSquared(point,LastHit)<2.25;
    if(repeat && amount<=1.35*LastStrength && (LastAge<.09 || scrape<.1))return;
    const double burst=repeat?std::max(.12*scrape,amount-LastStrength):amount;
    LastStrength=amount;
    LastAge=0.;
    LastHit=point;
    FVector tangent=(CarVelocity-n*(CarVelocity|n)).GetSafeNormal();
    if(tangent.IsNearlyZero())tangent=(FVector::UpVector^n).GetSafeNormal();
    if(tangent.IsNearlyZero())tangent=FVector::YAxisVector;
    for(int k=Spark;k<=Chip;++k){
        const bool hot=k==Spark;
        const int count=hot?int((repeat?0.:3.)+38.*burst):repeat?0:int(14.*crush+.45);
        auto& bank=Batch[k];
        for(int i=0;i<count && bank.Live.Num()<ImpactCapacity[k];++i){
            FParticle p;
            p.WestDeck=westDeck;
            p.P=point+n*Range(.016,.07)+tangent*Range(-.08,.08);
            p.P.Z=std::max(p.P.Z+Range(-.12,.12),jd::height(p.P.X,p.P.Y,p.WestDeck)+.065);
            const double spray=(hot?1.1:.48)*(1.9+std::min(8.,normal*.4));
            p.V=n*(spray*Range(.08,.54))+tangent*(spray*Range(-1.,1.)+.34*sliding);
            p.V.Z+=Range(-.65,.66)*spray+.58;
            p.Width=hot?Range(.0035,.0075):Range(.012,.043);
            p.Life=hot?Range(.15,.47):Range(.91,2.05);
            p.Angle=Range(0.,6.2831853);
            p.Spin=Range(-21.,21.);
            bank.Live.Add(p);
            if(hot)++SparkCount;else ++ChipCount;
        }
    }
}

void FJDImpactFX::Step(const jd::Sim& car,double dt,bool westDeck){
    if(!Mesh.IsValid() || dt<=0.)return;
    const FVector centre(car.x,car.y,0.);
    const FVector f(std::cos(car.yaw),std::sin(car.yaw),0.),r(-f.Y,f.X,0.);
    CarVelocity=f*car.u+r*car.v;
    if(PreviousModel>=0 && (PreviousModel!=car.car || FVector::DistSquared(centre,Previous)>144.)){
        for(auto& bank:Batch)bank.Live.Reset();
        SteamBudget=0.;LastAge=1.;
    }
    PreviousModel=car.car;Previous=centre;
    LastAge+=dt;Clock+=dt;
    for(int k=0;k<KindCount;++k){
        auto& live=Batch[k].Live;
        for(int i=live.Num()-1;i>=0;--i){
            auto& p=live[i];
            p.Age+=dt;
            if(p.Age>=p.Life){live.RemoveAtSwap(i,1,EAllowShrinking::No);continue;}
            if(k==Chip && p.Bounces>0 && p.V.IsNearlyZero())continue;
            if(k==Steam){
                const FVector flow(.53+.23*std::sin(p.P.Y+Clock),-.24+.19*std::cos(p.P.X-Clock),1.14);
                p.V+=(flow-p.V)*std::min(1.,dt*3.2);
                p.Width+=dt*(.37-.15*p.Age/p.Life);
            }else{
                p.V*=std::exp((k==Spark?-1.6:-.71)*dt);
                p.V.Z-=9.80665*dt;
            }
            p.P+=p.V*dt;
            p.Angle+=p.Spin*dt;
            const double floor=jd::height(p.P.X,p.P.Y,p.WestDeck)+(k==Chip?.027:.012);
            if(p.P.Z<floor){
                p.P.Z=floor;
                if(k!=Steam && p.V.Z<0.){
                    ++p.Bounces;
                    p.V.Z=-p.V.Z*(k==Spark?.42:.31);
                    p.V.X*=.61;p.V.Y*=.61;
                    p.Spin*=.59;
                    if(p.Bounces>2 || p.V.Z<.38){
                        if(k==Spark){live.RemoveAtSwap(i,1,EAllowShrinking::No);continue;}
                        p.V=FVector::ZeroVector;p.Spin=0.;
                    }
                }
            }
        }
    }
    const auto& d=car.damage;
    const double leak=impactFade((std::max(d.cooling,.72*d.engine)-.14)/.53);
    if(leak<=0.){SteamBudget=0.;return;}
    auto& mist=Batch[Steam].Live;
    SteamBudget+=dt*leak*(9.+6.*d.temperature);
    if(SteamBudget<1.)return;
    SteamBudget-=1.;
    if(mist.Num()>=ImpactCapacity[Steam])return;
    FParticle p;
    p.WestDeck=westDeck;
    const bool rear=d.layout!=jd::Damage::Layout::Front;
    const double longitudinal=(rear?-.52:.56)*car.setup.wheelbase;
    p.P=centre+f*(longitudinal+Range(-.15,.15))+r*Range(-.32,.32);
    p.P.Z=jd::height(p.P.X,p.P.Y,p.WestDeck)+(rear?.93:.82)+Range(-.045,.064);
    p.V=CarVelocity*.75+FVector(Range(-.2,.2),Range(-.24,.24),Range(.75,1.48));
    p.Width=Range(.105,.19);
    p.Life=Range(.75,1.26);
    p.Opacity=Range(.11,.18)*(.46+.54*leak);
    p.Angle=Range(0.,6.2831853);
    p.Spin=Range(-.69,.69);
    p.Tile=Random.RandRange(0,10);
    mist.Add(p);
    ++SteamCount;
}

void FJDImpactFX::Draw(AActor* Host,FVector Eye){
    auto* mesh=Mesh.Get();
    if(!mesh || !IsValid(Host))return;
    Eye*=.01;
    bool visible=false;
    for(int k=0;k<KindCount;++k){
        auto& bank=Batch[k];
        int j=0;
        for(const FParticle& p:bank.Live){
            const FVector delta=Eye-p.P;
            const double range=delta.Size();
            if(range<.38 || range>82.)continue;
            const FVector normal=delta/range;
            const double t=p.Age/p.Life;
            const double fade=impactFade((range-.38)/.88)*(1.-impactFade((t-.55)/.45));
            if(fade<.01)continue;
            FVector a=(normal^FVector::UpVector).GetSafeNormal();
            if(a.IsNearlyZero())a=FVector::YAxisVector;
            const FVector b=a^normal;
            const double co=std::cos(p.Angle),si=std::sin(p.Angle);
            FVector u=(a*co+b*si)*p.Width,v=(b*co-a*si)*p.Width;
            FVector center=p.P;
            double tail=1.;
            if(k==Spark){
                const FVector tangent=p.V-normal*(p.V|normal);
                if(!tangent.IsNearlyZero()){
                    v=tangent.GetSafeNormal()*(.011+.007*std::min(15.,tangent.Size()))*fade;
                    u=(normal^v).GetSafeNormal()*p.Width*fade;
                    center-=v;
                }
                tail=.12;
            }else if(k==Chip){
                // A tumbling fragment with a moving specular normal.
                const double pitch=.99*std::sin(p.Angle*1.63);
                u*=1.21*fade;
                v=(v*std::cos(pitch)+normal*(p.Width*std::sin(pitch)))*(.62*fade);
                tail=.48;
            }
            const FVector lit=(v^u).GetSafeNormal();
            const FColor color=k==Steam?
                FLinearColor(.74f,.79f,.82f,p.Opacity*fade*impactFade(t/.12)).ToFColor(false):FColor::White;
            for(int index=0;index<4;++index){
                const double s=index&1,q=index/2;
                bank.Points[j]=100.*(center+u*((2.*s-1.)*(q==0.?1.:tail))+v*(1.-2.*q));
                bank.Normals[j]=lit;
                bank.Colors[j]=color;
                bank.UV[j]=FVector2D((p.Tile%4+.018+.964*s)*.25,(p.Tile/4+.018+.964*q)*.25);
                ++j;
            }
        }
        if(j){
            for(int n=j;n<bank.Points.Num();++n)bank.Points[n]=bank.Points[0];
            mesh->UpdateMeshSection(k,bank.Points,bank.Normals,bank.UV,bank.Colors,{});
            visible=true;
        }
        if(bank.Visible!=(j>0)){
            bank.Visible=j>0;
            mesh->SetMeshSectionVisible(k,bank.Visible);
        }
    }
    if(visible!=mesh->IsVisible())mesh->SetVisibility(visible);
}
