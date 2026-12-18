#include "CarArt.h"
#include "Crash.h"
#include "DriveSim.h"
#include "TireProfile.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Misc/FileHelper.h"
#include "Engine/Texture2D.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Misc/Paths.h"
#include "Misc/Crc.h"
#include "Misc/CommandLine.h"
#include <cmath>

namespace jdcar
{
using V=FVector;
using C=FLinearColor;
using MID=UMaterialInstanceDynamic;
constexpr double Tau = 6.283185307179586;
const V X(1,0,0), Y(0,1,0), Z(0,0,1);
enum Finish { Paint, Navy, Ink, Tire, Window, Alloy, Bright, Tail, Stop, Lamp, Red, Blue, Rim, Gold, Sidewall, Weave, Plate, Roundel, Signature, RoadsterLens,
    E46Glass, E46Cover, E46Disc, E46Clear, E46Reverse, E46Amber, E46Interior,
    E46Bowl, E46Projector, E46Bezel, Dipped, FrontCover, TailCover, Count };
double mix(double a,double b,double s) { return a+(b-a)*s; }
double sat(double a) { return FMath::Clamp(a,0.,1.); }
double sq(double a) { return a*a; }
double ease(double a) { a=sat(a); return a*a*(3.-2.*a); }
void color(MID* m,C c) { m->SetVectorParameterValue(TEXT("Color"),c); }
void glow(MID* m,float amount) { m->SetScalarParameterValue(TEXT("Emission"),amount); }

template<class T> T* mount(AActor* owner,USceneComponent* parent,const TCHAR* label,V at=V::ZeroVector)
{
    auto* component=NewObject<T>(owner,MakeUniqueObjectName(owner,T::StaticClass(),FName(label)));
    owner->AddInstanceComponent(component);
    component->SetupAttachment(parent);
    component->SetRelativeLocation(at);
    component->SetMobility(EComponentMobility::Movable);
    component->ComponentTags.Add(FName(label));
    if constexpr (std::is_same_v<T,USceneComponent>) component->RegisterComponent();
    return component;
}

struct Section
{
    TArray<V> p,n;
    TArray<int32> tris;
    TArray<FProcMeshTangent> tangents;
    TArray<FVector2D> uv;
    TArray<FColor> colors;

    // UE front faces wind clockwise. Use the requested exterior to orient
    // the two triangles together, including on reflected passenger panels.
    template<class Surface>
    void grid(V outside,int nu,int nv,Surface point,bool radial=false)
    {
        int start=p.Num();
        for (int j=0;j<=nv;++j)
        for (int i=0;i<=nu;++i)
        {
            const double u=double(i)/nu, v=double(j)/nv;
            const V a=point(u,v);
            const V du=point(sat(u+.0005),v)-point(sat(u-.0005),v);
            const V dv=point(u,sat(v+.0005))-point(u,sat(v-.0005));
            V nn=(du^dv).GetSafeNormal(1e-22);
            const V ref=radial?a-outside:outside;
            if (nn.IsNearlyZero()) nn=ref.GetSafeNormal();
            const bool reverse=(nn|ref)<0;
            if(reverse) nn=-nn;
            p.Add(a); n.Add(nn);
            tangents.Emplace(du.GetSafeNormal(1e-22),reverse);
            uv.Emplace(u,v);
            if(!i||!j) continue;
            const int d=start+j*(nu+1)+i,b=d-nu-1,c=d-1,b1=b-1;
            tris.Add(b1); tris.Add(reverse?b:c); tris.Add(d);
            tris.Add(b1); tris.Add(d); tris.Add(reverse?c:b);
        }
    }
    void box(V center,V half,FRotator r=FRotator::ZeroRotator)
    {
        V axes[]={r.RotateVector(X)*half.X,r.RotateVector(Y)*half.Y,r.RotateVector(Z)*half.Z};
        for(int i=0;i<3;++i) for(double s : {-1.,1.})
        {
            V out=axes[i]*s;
            grid(out,1,1,[&](double u,double v){
                return center+out+axes[(i+1)%3]*(2*u-1)+axes[(i+2)%3]*(2*v-1);
            });
        }
    }
    void rod(V a,V b,double radius,int seg=10,bool caps=true)
    {
        V axis=(b-a).GetSafeNormal(),m,l;
        axis.FindBestAxisVectors(m,l);
        auto circle=[&](double u){return radius*(cos(Tau*u)*m+sin(Tau*u)*l);};
        grid((a+b)*.5,seg,1,[&](double u,double v){return a+(b-a)*v+circle(u);},true);
        if(caps) for(double t:{0.,1.})
            grid((2*t-1)*axis,seg,1,[&](double u,double v){return a+(b-a)*t+circle(u)*(.0001+v*.9999);});
    }
    void blob(V center,V radius)
    {
        grid(center,20,10,[&](double u,double v){
            double phi=(v-.5)*3.1415;
            return center+radius*V(cos(Tau*u)*cos(phi),sin(Tau*u)*cos(phi),sin(phi));
        },true);
    }
};

struct Factory
{
    AActor* owner;
    USceneComponent* root;
    MID* material[Count]={};
    Section batch[Count];
    bool hero;
    TArray<TWeakObjectPtr<MID>> probes;
    int model;
    double base,track,radius;
    Factory(AActor* a,USceneComponent* p,int index,int style):owner(a),root(p),hero(style==0||style==1),model(index),
        base(jd::Sim::wheelbase(index)*50.),track(jd::Sim::track(index)*50.),radius(jd::Sim::radius(index)*100.)
    {
        UMaterialInterface* parent=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDCar.M_JDCar"),nullptr,LOAD_NoWarn);
        if(!parent) parent=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
        {
            if(auto* coated=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDHero.M_JDHero"),nullptr,LOAD_NoWarn)) parent=coated;
        }
        // Traffic and patrol paint also receives the local abrasion mask.
        auto* panel=(!hero || index!=0) ?
            LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDFleetPanel.M_JDFleetPanel"),nullptr,LOAD_NoWarn) : nullptr;
        auto finish=[&](Finish id,C rgb,float roughness,float metal=0,float emission=0)
        {
            MID* m=MID::Create(panel && (id==Paint || id==Navy) ? panel : parent,owner);
            material[id]=m;
            color(m,rgb); glow(m,emission);
            m->SetScalarParameterValue(TEXT("Roughness"),roughness);
            m->SetScalarParameterValue(TEXT("Metallic"),metal);
        };
        const C paints[]={{.66,.7,.77},{.278,.021,.013},{.85,.85,.84},{.13,.16,.17}};
        finish(Paint,paints[FMath::Clamp(style,0,3)],.215,.48);
        finish(Navy,{.009,.038,.139},.24,.32);
        finish(Ink,{.008,.009,.012},.38,.13);
        finish(Tire,{.014,.015,.016},.82);
        finish(Window,{.008,.019,.023},.083,.46);
        finish(Alloy,{.22,.239,.255},.28,.56);
        finish(Bright,{.76,.785,.82},.2,.48);
        finish(Tail,{.157,.002,.004},.175,.33);
        finish(Stop,{.93,.016,.008},.15,.05);
        finish(Lamp,{.91,.962,1.0},.17,.08);
        finish(Red,{1,.006,.003},.21);
        finish(Blue,{.011,.082,1.},.21);
        finish(Rim,{.55,.6,.635},.23,.58);
        finish(Gold,{.74,.245,.009},.24,.39);
        {
            finish(Sidewall,{.047,.046,.048},.69);
            finish(Weave,{.045,.047,.054},.24,.42);
            finish(Plate,{.95,.95,.95},.33,.14);
            finish(Roundel,{.75,.78,.83},.17,.38);
            finish(Signature,{.86,.89,.92},.2,.4);
            auto surface=[&](Finish id,float coat,float clearRough,float reflect,const TCHAR* texture=nullptr){
                MID* m=material[id];
                m->SetScalarParameterValue(TEXT("Coat"),coat);
                m->SetScalarParameterValue(TEXT("CoatRoughness"),clearRough);
                m->SetScalarParameterValue(TEXT("SkyReflection"),reflect);
                if(texture)
                {
                    if(auto* tile=LoadObject<UTexture2D>(nullptr,texture)) m->SetTextureParameterValue(TEXT("Surface"),tile);
                }
            };
            surface(Paint,1,.096,.17,TEXT("/Game/Art/T_JDFlake.T_JDFlake"));
            material[Paint]->SetScalarParameterValue(TEXT("Metallic"),.735);
            material[Paint]->SetScalarParameterValue(TEXT("Roughness"),.265);
            surface(Navy,.95,.099,.115);
            surface(Ink,0,.32,.002);
            surface(Tire,0,.7,0);
            surface(Window,1,.061,.29);
            surface(Alloy,.4,.15,.085);
            surface(Bright,.52,.132,.087);
            surface(Tail,.92,.078,.105,TEXT("/Game/Art/T_JDLens.T_JDLens"));
            surface(Stop,.82,.079,.081,TEXT("/Game/Art/T_JDLens.T_JDLens"));
            surface(Lamp,.69,.072,.125);
            surface(Gold,.57,.12,.08);
            surface(Rim,.66,.11,.148);
            surface(Sidewall,0,.62,0);
            if(auto* rubber=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDTire.M_JDTire"),nullptr,LOAD_NoWarn)){
                material[Sidewall]=MID::Create(rubber,owner);
                material[Sidewall]->SetScalarParameterValue(TEXT("RadiusCm"),float(radius));
            }
            surface(Weave,.92,.145,.054,TEXT("/Game/Art/T_JDWeave.T_JDWeave"));
            const FString registration=index==0?TEXT("T_JDRegistration"):index==1?TEXT("T_JDRival"):
                FString::Printf(TEXT("T_JDPlate%02d"),index);
            surface(Plate,.26,.20,.015,*FString::Printf(TEXT("/Game/Art/%s.%s"),*registration,*registration));
            if(index==0 && hero) e46Finishes();
            if(index==6){
                if(auto* glass=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDRoadsterGlass.M_JDRoadsterGlass")))
                    material[Window]=MID::Create(glass,owner);
                if(auto* lens=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDNAOptic.M_JDNAOptic")))
                    material[RoadsterLens]=MID::Create(lens,owner);
            }
            float roadFilm=.57f;
            if(style==3){
                static const C fleetPaint[]={{.31,.355,.405},{.048,.11,.232},{.41,.071,.024},{.063,.065,.079},
                    {.465,.431,.352},{.22,.016,.022},{.072,.207,.195},{.154,.193,.235},{.391,.413,.439},
                    {.45,.452,.461},{.12,.17,.221},{.342,.261,.046}};
                color(material[Paint],fleetPaint[index]);
                roadFilm=.49f+.043f*float((index*7)%5);
            }else if(style==2 || style==4 || style==5)roadFilm=.45f;
            for(Finish id:{Paint,Navy})material[id]->SetScalarParameterValue(TEXT("RoadFilm"),roadFilm);
            surface(Roundel,.85,.12,.056,TEXT("/Game/Art/T_JDRoundel.T_JDRoundel"));
            surface(Signature,.8,.1,.056,TEXT("/Game/Art/T_JDSignature.T_JDSignature"));
        }
    }
    void e46Finishes()
    {
        auto* enamel=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDE46Finish.M_JDE46Finish"),nullptr,LOAD_NoWarn);
        auto* glass=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDE46Glass.M_JDE46Glass"),nullptr,LOAD_NoWarn);
        if(!enamel || !glass) return;
        auto* panel=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDE46Panel.M_JDE46Panel"),nullptr,LOAD_NoWarn);
        auto finish=[&](Finish id,const TCHAR* map,C rgb,float rough,float metal,float coat,float clear,float reflection,float relief)
        {
            auto* m=MID::Create(panel && (id==Paint || id==Navy) ? panel : enamel,owner);
            material[id]=m;
            probes.Emplace(m);
            color(m,rgb);
            m->SetScalarParameterValue(TEXT("Roughness"),rough);
            m->SetScalarParameterValue(TEXT("Metallic"),metal);
            m->SetScalarParameterValue(TEXT("Coat"),coat);
            m->SetScalarParameterValue(TEXT("CoatRoughness"),clear);
            m->SetScalarParameterValue(TEXT("SkyReflection"),reflection);
            m->SetScalarParameterValue(TEXT("Relief"),relief);
            const bool optics=id==E46Bowl || id==E46Projector || id==E46Amber;
            const FString tileBase=FString(optics?TEXT("T_JDOptic"):TEXT("T_JDE46"))+map;
            for(bool normal:{false,true})
            {
                const FString name=normal?tileBase+TEXT("N"):tileBase;
                const FString path=FString::Printf(TEXT("/Game/Art/%s.%s"),*name,*name);
                if(auto* texture=LoadObject<UTexture2D>(nullptr,*path))
                    m->SetTextureParameterValue(normal?TEXT("MicroNormal"):TEXT("Surface"),texture);
            }
        };
        finish(Paint,TEXT("Paint"),{.532,.571,.631},.257,.688,1.,.094,.163,.074);
        finish(Navy,TEXT("Paint"),{.008,.032,.136},.273,.381,.95,.104,.128,.061);
        finish(Rim,TEXT("Paint"),{.494,.535,.581},.265,.638,.64,.144,.163,.083);
        finish(E46Disc,TEXT("Disc"),{.635,.642,.648},.337,.708,.19,.214,.097,.285);
        finish(Stop,TEXT("Stop"),{.438,.009,.005},.24,.14,1.,.085,.115,.13);
        finish(E46Clear,TEXT("Clear"),{.84,.84,.81},.225,.32,.96,.092,.086,.19);
        finish(E46Reverse,TEXT("Clear"),{.89,.851,.75},.205,.29,.96,.095,.085,.19);
        finish(E46Amber,TEXT("Signal"),{.665,.277,.064},.247,.27,.89,.096,.133,.197);
        finish(E46Bowl,TEXT("Bowl"),{.728,.747,.76},.184,.749,.42,.113,.39,.245);
        finish(E46Projector,TEXT("Lens"),{.24,.32,.409},.144,.51,1.,.073,.506,.12);
        finish(E46Bezel,TEXT("Paint"),{.402,.428,.45},.226,.764,.51,.124,.265,.041);
        // Only the cutoff caustic receives a soft fill. The high beams,
        // fog lamps and their glass covers are unlit in daylight.
        glow(material[E46Projector],.34f);
        finish(E46Interior,TEXT("Paint"),{.034,.037,.042},.61,0.,0.,.36,0.,.33);
        auto* outer=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDOpticalCover.M_JDOpticalCover"),nullptr,LOAD_NoWarn);
        for(Finish id:{E46Glass,E46Cover})
        {
            auto* m=MID::Create(id==E46Cover && outer?outer:glass,owner);
            material[id]=m;
            probes.Emplace(m);
            m->SetScalarParameterValue(TEXT("TintDensity"),id==E46Glass?.55f:.105f);
            m->SetVectorParameterValue(TEXT("Reflectance"),id==E46Glass?C(.346,.422,.484):C(.735,.8,.865));
            if(id==E46Cover && outer){
                m->SetScalarParameterValue(TEXT("Detail"),1.f);
                m->SetScalarParameterValue(TEXT("EdgeTint"),1.f);
            }
        }

    }
    Section& operator[](Finish f) {return batch[f];}
    UProceduralMeshComponent* commit(const TCHAR* label,USceneComponent* parent=nullptr,bool force=false,Section* source=nullptr)
    {
        if(!hero && !force) return nullptr;
        auto* mesh=mount<UProceduralMeshComponent>(owner,parent?parent:root,label);
        mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        mesh->SetCanEverAffectNavigation(false);
        mesh->SetGenerateOverlapEvents(false);
        int index=0;
        TArray<FVector2D> dustUV;
        for(int i=0;i<Count;++i)
        {
            auto& b=source?source[i]:batch[i];
            if(b.p.IsEmpty()) continue;
            dustUV.Reset();
            if((i==Paint || i==Navy) && b.colors.Num()==b.p.Num()){
                dustUV.Reserve(b.p.Num());
                // UV2 follows the shell across panels and independent livery charts.
                for(const auto& p:b.p)dustUV.Emplace((p.X+.79*p.Y)/125.,(p.Z+.24*p.Y)/125.);
            }
            mesh->CreateMeshSection(index,b.p,b.tris,b.n,b.uv,{},dustUV,{},b.colors,b.tangents,false);
            mesh->SetMaterial(index++,material[i]);
            b=Section();
        }
        mesh->RegisterComponent();
        return mesh;
    }
};
}

namespace jdcar
{
struct Shell
{
    Factory& f;
    int id;
    double rear,front,cowl,back,roofA,roofB,height;
    // Base shell in centimetres in the E46's axle space. The other body bucks
    // are deliberately parametric, pending individually surveyed exterior panels.
    explicit Shell(Factory& maker):f(maker),id(f.model)
    {
        struct Profile {double tail,nose,windshield,rearGlass,roofFront,roofRear,top;};
        const Profile profiles[]={
            {-213,213,78,-149,12,-78,134}, {-224,217,86,-157,19,-76,136},
            {-238,221,110,-213,35,-57,127}, {-219,222,68,-194,0,-66,123},
            {-225,225,75,-192,4,-68,127}, {-231,229,117,-166,40,-32,119},
            {-219,216,83,-147,25,-85,145}, {-218,221,62,-168,-3,-86,132},
            {-234,218,118,-174,44,-38,122}, {-196,210,99,-190,43,-139,144},
            {-223,220,74,-180,6,-78,136}, {-222,217,87,-176,10,-72,134}
        };
        Profile p=profiles[FMath::Clamp(id,0,11)];
        rear=p.tail; front=p.nose; cowl=p.windshield; back=p.rearGlass;
        roofA=p.roofFront; roofB=p.roofRear; height=p.top;
    }

    static constexpr double axle=136.55;
    static constexpr double lip=39.;
    double width(double x,double z) const
    {
        const double arch=std::exp(-sq((std::abs(x)-axle)/49.));
        const double round=ease((x-front+44)/44)+ease((rear+40-x)/40);
        return 89.7 + arch*(4.8+1.1*ease((z-40)/26.)) - round*6
            - 3.7*ease((34-z)/25.) - 5.6*ease((z-71)/20.)+.68*std::exp(-sq((z-68)/2.3));
    }
    double edge(double x) const
    {
        return 89.7 - 7.5*sq(sat((x-cowl)/(front-cowl)))
            - 1.6*sq(sat((back-x)/(back-rear))) + 1.05*std::exp(-sq((x+axle)/45));
    }
    double floor(double x) const
    {
        double d=std::abs(std::abs(x)-axle);
        return 33.1+39.2*sqrt(FMath::Max(0.,1.-sq(d/lip)));
    }
    V side(double x,double z,double s,double depth=0) const {return {x,s*(width(x,z)+depth),z};}
    V deck(double x,double t,double depth=0) const
    {
        double z=edge(x), power=ease((x-cowl)/23)*ease((front-x)/33);
        return {x,t*width(x,z),z+depth+2.25*(1.-sq(sq(t)))+power*(2.35*std::exp(-sq(t/.37))+.7*std::exp(-sq((std::abs(t)-.68)/.052)))};
    }
    V face(double s,double y,double z,double depth=0) const
    {
        const double x=s>0?front:rear, t=FMath::Clamp(y/width(x,z),-1.,1.);
        double curve=(s>0?11.:10.)+2.5*std::exp(-sq((z-45)/8.))-5.*ease((29.-z)/18.);
        return {x+s*(depth+curve*(1.-sq(sq(t)))),y,z};
    }
    void sides()
    {
        f[Ink].box({0,0,17},{177,58,4});
        f[Ink].box({0,0,47},{110,75,27});
        f.commit(TEXT("Unibody"));
        for(double s : {-1.,1.})
        {
            const V out=s*Y;
            auto skin=[&](double x0,double x1,bool cut,int resolution)
            {
                auto at=[&](double u){return mix(x0,x1,cut?.5-.5*cos(u*Tau/2):u);};
                f[Paint].grid(out,f.hero?resolution:resolution/2,f.hero?20:7,[&](double u,double v){
                    double x=at(u);
                    return side(x,mix(cut?floor(x):12.5,edge(x),v),s);
                });
            };
            skin(-66,74,false,44);
            auto strip=[&](Finish m,double a,double b,double za,double zb,double thick,double offset)
            {
                f[m].grid(out,f.hero?44:11,3,[&](double u,double v){
                    double x=mix(a,b,u),z=mix(za,zb,u)+thick*v;
                    return side(x,z,s,offset);
                });
            };
            strip(Ink,-66,74,22,22,1.05,.29);
            for(double x:{-66.,74.})
                f[Ink].grid(out,1,22,[&](double u,double v){return side(x+u*.72,mix(22.,89.4,v),s,.48);});
            if(f.hero)
            {
                f[Ink].blob(side(-47,73,s,.12),{10,1.6,2.65});
                f[Paint].blob(side(-47,73.5,s,1.35),{9.2,1.55,1.62});
                f[Bright].box(side(-40,73.2,s,3),{.95,.3,.87});
            }
            f.commit(s<0?TEXT("Door_L"):TEXT("Door_R"));
            for(double k:{-1.,1.})
            {
                const double x=k*axle;
                skin(x-lip,x+lip,true,46);
                skin(k<0?rear:74,x-lip,false,24);
                skin(x+lip,k<0?-66:front,false,24);
                for(double a:{x-lip,x+lip})
                    f[Ink].grid(out,1,2,[&](double u,double v){return side(a+u*.18,mix(12.5,33.1,v),s,-19.*u);});
                auto arc=[&](double u){
                    double t=Tau*.5*u;
                    return side(x+lip*cos(t),33.1+39.2*sin(t),s);
                };
                f[Paint].grid(out,46,2,[&](double u,double v){
                    double t=u*Tau*.5;
                    return arc(u)+V(cos(t)*v*2.8,s*(1.-v*.65),sin(t)*v*2.8);
                });
                f[Ink].grid({x,s*70,33.1},46,1,[&](double u,double v){
                    return arc(u)-out*(42.*v);
                },true);
                // Inner tub, visible only when looking through the spokes.
                f[Ink].rod({x,s*48,34},{x,s*56,34},37,28);
                if(k>0&&f.hero)
                {
                    f[Ink].box(side(86,64,s,.55),{8.3,1.1,3.6});
                    for(int j=0;j<3;++j) f[Alloy].box(side(86,61.5+j*2.5,s,1.85),{7.7,.25,.36});
                }
                f.commit(k<0?(s<0?TEXT("Quarter_L"):TEXT("Quarter_R")):(s<0?TEXT("Fender_L"):TEXT("Fender_R")));
            }
            // Original offset blue ribbon, clipped at the rear arch.
            if(f.hero||f.model==0)
            {
                strip(Navy,-96,96,46,13,16,.68);
                strip(Navy,-96,96,66,33,2.4,.74);
                strip(Navy,-95,19,39,19.4,3,.72);
            }
            f[Navy].box({0,s*88,14.1},{97,4,3.3});
            f[Ink].box({0,s*87,10.5},{98,7,1.2});
            f.commit(s<0?TEXT("Sill_L"):TEXT("Sill_R"));
            if(f.hero)
            {
                for(double x:{-84.,-74.})
                {
                    V origin={x,s*89,17};
                    f[Alloy].rod(origin,origin+out*5,4.7,24);
                    f[Ink].rod(origin+out*5,origin+out*5.24,4.08,24);
                }
                f.commit(s<0?TEXT("SidePipes_L"):TEXT("SidePipes_R"));
            }
        }
        for(double k:{-1.,1.})
        {
            const double a=k>0?cowl:rear,b=k>0?front:back;
            f[Paint].grid(Z,f.hero?32:10,f.hero?48:16,[&](double u,double v){return deck(mix(a,b,u),v*2.-1.);});
            if(k>0&&f.hero)
            {
                for(double s:{-1.,1.})
                {
                    f[Ink].grid(Z,32,1,[&](double u,double v){return deck(mix(a,b,u),s*(.79+.008*v),.32);});
                    for(int j=0;j<6;++j)
                    {
                        f[Ink].grid(Z,2,10,[&](double u,double v){
                            return deck(cowl+22+j*7+u*4.8+v*4,s*(.23+v*.335),.64+u*.5);
                        });
                        f[Navy].grid(Z,2,10,[&](double u,double v){
                            return deck(cowl+23+j*7+u*2.2+v*4,s*(.23+v*.335),1.25+u*.85);
                        });
                    }
                }
                for(double t:{-.14,.016})
                    f[Navy].grid(Z,32,6,[&](double u,double v){return deck(mix(a,b,u),t+v*(t<0?.13:.035),.45);});
            }
            f.commit(k<0?TEXT("Decklid"):TEXT("Bonnet"));
        }
    }

    void cabin()
    {
        // Longitudinal profiles smoothly blend to a crowned roof between the pillars.
        auto profile=[&](double x){
            double q=x<roofB?sat((x-back)/(roofB-back)):x>roofA?sat((cowl-x)/(cowl-roofA)):1;
            return q+.19*sin(q*Tau/2);
        };
        auto glass=[&](double x,double t,double depth=0){
            double q=profile(x);
            V bottom=deck(x,t);
            return V(x,t*mix(width(x,edge(x)),63.5,q),
                mix(bottom.Z,height-4-2.2*sq((x-(roofA+roofB)*.5)/72)+4*(1-sq(t)),q)+depth);
        };
        auto corner=[&](double x,double v,double s,double depth=0){
            V p=deck(x,s),q=glass(x,s);
            return p+(q-p)*v+s*Y*(depth+profile(x)*1.66*sin(v*Tau/2.));
        };
        f[Paint].grid(Z,24,22,[&](double u,double v){return glass(mix(roofB,roofA,u),v*2.-1.);});
        f.commit(TEXT("Roof"));
        for(double s:{-1.,1.})
        {
            double a=s<0?back:cowl,b=s<0?roofB:roofA;
            for(int i=0;i<3;++i)
            {
                double range[]={-1.,-.937,.937,1.};
                f[i==1?Window:Paint].grid(Z+s*X,16,20,[&](double u,double v){
                    return glass(mix(a,b,u),mix(range[i],range[i+1],v));
                });
            }
            if(f.hero)
            {
                for(double u:{0.,.976})
                    f[Ink].grid(Z+s*X,2,20,[&](double v,double t){
                        return glass(mix(a,b,u+v*.024),mix(-.94,.94,t),.25);
                    });
                if(s<0) for(int i=1;i<11;++i)
                    f[Alloy].grid(Z-X,1,20,[&](double u,double v){
                        return glass(mix(a,b,(i+.037*u)/11.),(2.*v-1.)*.901,.24);
                    });
                if(s>0) f[Ink].grid(Z+X,5,20,[&](double v,double t){
                    return glass(mix(a,b,.805+v*.17),mix(-.94,.94,t),.2);
                });
            }
            f[Window].grid(Y*s,72,10,[&](double u,double v){return corner(mix(back,cowl,u),v,s);});
            f.commit(s<0?TEXT("Glass_RearLeft"):TEXT("Glass_FrontRight"));
            auto panel=[&](Finish m,double x0,double x1,double v0,double v1,double depth) {
                f[m].grid(Y*s,34,6,[&](double u,double v){return corner(mix(x0,x1,u),mix(v0,v1,v),s,depth);});
            };
            panel(Ink,back,cowl,0,.058,.53);
            panel(Ink,back,cowl,.925,1.,.4);
            panel(Paint,back,cowl,.966,1.,.8);
            panel(Ink,mix(roofB,roofA,.43)-4,mix(roofB,roofA,.43)+3,0,1,.9);
            panel(Paint,cowl-15,cowl,0,1,.77);
            f[Paint].grid(Y*s,23,12,[&](double u,double v){
                return corner(mix(back,mix(back,roofB,.61+.46*sq(v)+.12*std::exp(-sq(v/.14))),u),v,s,1.);
            });
            f.commit(s<0?TEXT("Pillars_L"):TEXT("Pillars_R"));
            if(f.hero)
            {
                V m={cowl-17,s*99,99.4};
                f[Ink].rod({cowl-16,s*80,92},m,2.1);
                f[Paint].blob(m,{7.6,11,5.1});
                f[Window].blob(m-X*4.,{4.,9.,4.2});
                f.commit(s<0?TEXT("Mirror_L"):TEXT("Mirror_R"));
                f[Ink].box({-13,s*37,74},{9,21,22},FRotator(13,0,0));
                f[Ink].blob({-20,s*37,101},{7,12,10});
                f[Alloy].rod({roofB,s*54,116},{back,s*57,71},2.3);
            }
        }
        if(f.hero)
        {
            f[Ink].box({cowl-12,0,84},{15,67,5});
            f[Alloy].rod({roofB,-54,116},{roofB,54,116},2.);
            f.commit(TEXT("Interior"));
        }
    }

    // Project lenses, grille inserts and trim onto the compound bumper surface.
    void patch(Finish mat,double sign,double y0,double y1,double z0,double z1,double depth,double radius=0,double sweep=0)
    {
        f[mat].grid(sign*X,f.hero?14:6,radius>0?(f.hero?14:8):2,[&](double u,double v){
            double z=mix(z0,z1,v),d=FMath::Min(z1-z,z-z0);
            double corner=d<radius?radius-sqrt(FMath::Max(0.,sq(radius)-sq(radius-d))):0;
            if(y0>y1) corner=-corner;
            return face(sign,mix(y0+corner,y1-corner,u),z+u*sweep,depth);
        });
    }
    void badge(double sign)
    {
        V a=face(sign,0,79.5,.2);
        f[Bright].rod(a,a+X*sign*.7,4.35,28);
        f[Ink].rod(a+X*sign*.7,a+X*sign*1.1,3.9,28);
        // Original two-bar insignia, no copied brand artwork.
        f[Navy].rod(a+X*sign*1.1,a+X*sign*1.2,2.9,28);
        for(double y:{-1.,1.}) f[Bright].box(a+X*sign*1.28+Y*y,{.1,.53,2.05},FRotator(0,0,24));
    }
    void plate()
    {
        patch(Ink,-1,-32,32,54.,72.,1.,2.7);
        patch(Alloy,-1,-29,29,55.,69.8,1.45,2.);
        f[Plate].grid(-X,8,3,[&](double u,double v){
            return face(-1,mix(-27.,27.,u),mix(69.,55.8,v),1.82);
        });
    }
    void ends()
    {
        for(double k:{-1.,1.})
        {
            double x=k>0?front:rear,top=edge(x);
            f[Paint].grid(X*k,f.hero?50:20,f.hero?24:8,[&](double u,double v){
                double z=mix(12.5,top,v);
                return face(k,(2.*u-1)*width(x,z),z);
            });
            f[Paint].grid(Z,f.hero?50:20,5,[&](double u,double v){
                V p=deck(x,u*2.-1.);
                V q=face(k,p.Y,top);
                V m=p+(q-p)*v;
                m.Z=mix(p.Z,q.Z,sq(v))+.4*sin(Tau*.5*v);
                return m;
            });
            patch(Ink,k,-81,81,48.,49.,.37);
            patch(k>0?Ink:Navy,k,-82,82,12.8,20.,.63);
            if(k>0)
            {
                patch(Ink,k,-48,48,20,40,1.3,5.);
                if(f.hero)
                {
                    for(int i=-12;i<=12;++i)
                        patch(Alloy,k,i*3.4-.28,i*3.4+.28,21,39,1.65);
                    for(int i=0;i<4;++i) patch(Ink,k,-47,47,22+i*5,23+i*5,1.98);
                }
            }
            else
            {
                patch(Ink,k,-64,64,13.,32.,1.1,5.);
                patch(Navy,k,-81,81,34.,38.,.86);
                patch(Ink,k,-42,42,51.1,51.85,.7);
                if(f.hero)
                {
                    for(int j=-3;j<=3;++j)
                        f[Ink].box(face(-1,j*17.,17,1.),{6.,.87,8.7},FRotator(-18,0,0));
                    for(double y:{-42.,42.}) patch(Ink,k,y-.46,y+.46,51.1,84,.67);
                    patch(Ink,k,-30,30,70.9,73.,1.8,.97);
                    patch(Stop,k,-15,15,86.,87.3,.63);
                    badge(k);
                }
                plate();
            }
            for(double s:{-1.,1.})
            {
                if(k>0)
                {
                    patch(Ink,k,s*55,s*75,23,38,.9,5.1);
                    if(f.hero) patch(Alloy,k,s*57,s*73,30,31.6,1.41);
                }
                else patch(Tail,k,s*63,s*75,40.8,43.5,1.2,1.);
            }
            f[Ink].grid(Z,36,2,[&](double u,double v){
                V a=face(k, (2*u-1)*width(x,13),13.,4.);
                return a-X*k*(21.*v);
            });
            f[Ink].grid(k*X,36,1,[&](double u,double v){
                return face(k, (2*u-1)*width(x,13),13.,4.)-Z*(2.3*v);
            });
            f.commit(k>0?TEXT("FrontFascia"):TEXT("RearFascia"));
        }

        for(double s:{-1.,1.})
        {
            if(id==0||id==10)
            {
                patch(Bright,1,s*1.3,s*28.1,55.8,75.4,1.25,7.8);
                patch(Ink,1,s*3.1,s*26.3,57.5,73.8,1.68,6.);
                if(f.hero) for(int i=0;i<7;++i)
                    patch(Alloy,1,s*(6.+i*2.85),s*(6.85+i*2.85),59,72.6,2.01);
            }
            else patch(Ink,1,s*.02,s*29.,55.,67.,1.55,2.);
            patch(Ink,1,s*30,s*78,56.8,74.6,1.3,5.,1.6);
            patch(Window,1,s*31,s*77,57.6,73.7,1.66,4.,1.6);
            if(f.hero)
            {
                for(double y:{42.,61.})
                {
                    V a=face(1,s*y,66.,2.4);
                    FRotator r(0,-s*y*.135,0);
                    const V axis=r.RotateVector(X);
                    f[Alloy].rod(a-axis*2,a+axis,7.8,28);
                    f[Lamp].rod(a+axis,a+axis*1.5,6.85,28);
                    f[Window].rod(a+axis*1.5,a+axis*1.9,5.82,28);
                    f[Bright].rod(a+axis*1.9,a+axis*2.38,3.6,28);
                }
                patch(Gold,1,s*71,s*76,62.,72.4,2.1,2.);
            }
            else patch(Lamp,1,s*32,s*74,62,69.,2.5,2.,1.);
            if(id==1||id==11||id==8)
            {
                for(double y:{48.,68.})
                {
                    V a=face(-1,s*y,71,1.);
                    f[Ink].rod(a+X*4,a-X*2,9.4,24);
                    f[Tail].rod(a-X*2,a-X*2.5,8.5,24);
                    f[Stop].rod(a-X*2.5,a-X*2.9,6.9,24);
                    f[Ink].rod(a-X*2.9,a-X*3,5.,24);
                }
            }
            else
            {
                patch(Ink,-1,s*34,s*79,59.8,79.7,1.05,3.2,1.5);
                patch(Tail,-1,s*35,s*78,60.7,78.9,1.36,2.95,1.5);
                patch(Stop,-1,s*36,s*77,62.1,67.4,1.82,1.7,1.5);
                patch(Stop,-1,s*44,s*77,73.8,77.6,1.83,1.4,.96);
                patch(Bright,-1,s*35.5,s*77,68.8,73.5,1.92,1.8,1.5);
                if(f.hero)
                {
                    patch(Ink,-1,s*41.5,s*42.46,60.7,79.5,2.1);
                    for(int i=0;i<4;++i) patch(Tail,-1,s*36,s*76.55,63.+i*1.3,63.33+i*1.3,1.98,0,1.5);
                    // Tail lens wraps around the rear quarter and follows the shoulder.
                    f[Tail].grid(Y*s,8,8,[&](double u,double v){return side(rear+u*14.,mix(61.+u*2,80.-u*2,v),s,.5);});
                    f[Bright].grid(Y*s,8,4,[&](double u,double v){return side(rear+u*14.,mix(69.8+u,74.,v),s,.74);});
                }
            }
            f.commit(s<0?TEXT("Optics_L"):TEXT("Optics_R"));
        }
        if(f.hero && id==0)
        {
            badge(1);
            f.commit(TEXT("NoseBadge"));
        }
    }
    void spoiler()
    {
        const double cx=rear+18.,baseHeight=92.,z=124.;
        for(double s:{-1.,1.})
        {
            f[Ink].box({cx+6,s*49,baseHeight},{12,3,1.5});
            f[Alloy].box({cx+2.4,s*49,z-17},{6.,1.18,16.6},FRotator(-12,0,0));
            f[Ink].box({cx+5,s*49,z-17},{1.68,1.25,16.7},FRotator(-12,0,0));
            f[Ink].box({cx,s*91,z+1.2},{17.6,1.,6.35},FRotator(-7.,0,0));
            if(f.hero)
            {
                f[Navy].box({cx,s*92.08,z+1.2},{15.9,.22,5.26},FRotator(-7.,0,0));
                for(double d:{-4.,.8,5.6}) f[Bright].box({cx+d,s*92.48,z+1.2},{1.38,.19,3.84},FRotator(30.,0,0));
            }
        }
        auto blade=[&](double u,double v,double t){
            double y=2.*u-1.;
            return V(cx+mix(-14.,14.,v)+sq(y)*2.,y*91.,z+sq(y)*1.8 + 4.2*sq(1.-v) - 1.3*v + t*(1.35+1.7*sin(v*Tau*.5)));
        };
        for(double s:{-1.,1.})
        {
            f[s>0?Navy:Ink].grid(s*Z,24,12,[&](double u,double v){return blade(u,v,.5*s);});
            f[Ink].grid(s*X,24,1,[&](double u,double v){return blade(u,s>0?1.:0.,v-.5);});
        }
        f[Bright].grid(-X,24,1,[&](double u,double v){return blade(u,.001,v*.53-.24)-X*.2;});
    }
};
}

namespace jdcar
{
V radial(double u) {return X*cos(Tau*u)+Z*sin(Tau*u);}
#include "Patrol.inl"
#include "Headlamps.inl"
#include "TailOptics.inl"
// Optional high-resolution bodywork, prepared offline. Each file contains sections
// grouped by named part with outward vertex normals and material slot indices.
// Validate all ranges before committing the first component to the actor.
struct Header { ANSICHAR label[32]; uint32 finish,points,indices; };
static_assert(sizeof(Header)==44);
struct MeshData
{
    TArray<uint8> bytes;
    uint32 sections=0;
    int32 points=0;
};
static bool readMesh(const FString& path,MeshData& data)
{
    auto& bytes=data.bytes;
    uint32& sections=data.sections;
    if(!UE_BUILD_SHIPPING && FParse::Param(FCommandLine::Get(),TEXT("JDProcedural")))return false;
    if(!FPaths::FileExists(path))return false;
    if(!FFileHelper::LoadFileToArray(bytes,*path) || bytes.Num()<8 || FMemory::Memcmp(bytes.GetData(),"JD01",4)) return false;

    FMemory::Memcpy(&sections,bytes.GetData()+4,4);
    if(!sections||sections>256) return false;
    int32 pos=8;
    for(uint32 i=0;i<sections;++i)
    {
        Header h;
        if(bytes.Num()-pos<44) return false;
        FMemory::Memcpy(&h,bytes.GetData()+pos,sizeof(Header));
        pos+=44;
        if(h.label[31]!=0||!h.label[0]||h.finish>Gold||h.points>1000000||h.indices>3000000
            ||h.indices%3||h.points<3||h.indices<3||uint32(bytes.Num()-pos)<24*h.points+4*h.indices) return false;
        data.points+=h.points;
        for(uint32 j=0;j<h.points*6;++j,pos+=4)
        {
            float value;
            FMemory::Memcpy(&value,bytes.GetData()+pos,4);
            if(!FMath::IsFinite(value)||FMath::Abs(value)>1000.f) return false;
        }
        for(uint32 j=0;j<h.indices;++j,pos+=4)
        {
            uint32 value;
            FMemory::Memcpy(&value,bytes.GetData()+pos,4);
            if(value>=h.points) return false;
        }
    }
    return pos==bytes.Num();
}
// Body-local centimetres. Dust collects under the doors and in a thin fan
// thrown aft of each wheel. The green vertex byte stores the clean fraction
// so uncoloured fallback geometry (white) stays free of dirt.
static uint8 cleanPanel(const Factory& f,const V& p)
{
    if(p.Z>=83.) return 255;
    const double x=FMath::Abs(p.X),side=ease((FMath::Abs(p.Y)-f.track+23.)/30.);
    const double end=ease((x-f.base-22.)/40.);
    if(side==0. && end==0.) return 255;
    const double low=ease((63.-p.Z)/44.);
    const double archDistance=std::sqrt(sq(x-f.base)+sq(p.Z-f.radius));
    const double arch=ease((f.radius+32.-archDistance)/26.);
    const double behind=(p.X>-f.base ? f.base : -f.base)-p.X-.48*f.radius;
    const double spray=ease((behind+13.)/28.)*ease((121.-behind)/88.)*
                       ease((69.-p.Z-.18*behind)/33.);
    const double deposit=side*(.58*low+.32*arch+.48*spray)+end*low*(p.X<0.?.66:.47);
    return uint8(FMath::RoundToInt(255.*(1.-sat(deposit*ease((83.-p.Z)/27.)))));
}
static bool detailed(Factory& f,USceneComponent*& wing,USceneComponent*& carrier,bool& hasStop,bool patrol)
{
    FString path=FPaths::ProjectContentDir()/(patrol?FString(TEXT("Art/Patrol.jdmesh")):
        FString::Printf(TEXT("Art/Car%d.jdmesh"),f.model));
    MeshData data;
    if(!readMesh(path,data)) return false;
    auto& bytes=data.bytes;
    const uint32 sections=data.sections;
    const bool e46=f.model==0 && f.material[E46Glass];
    prepareTailOptics(f);
    prepareHeadlamps(f,e46);
    const auto& lamp=LowBeamMounts[f.model];
    const V pivot(lamp.hingeX,0.,lamp.hingeZ);
    const FQuat deployed=FRotator(lamp.lift,0.,0.).Quaternion();
    // Keep caps and buckets together on a single hinge even on batched traffic.
    Section hinged[Count];
    auto onHinge=[&](const FString& name){
        return lamp.lift>0. && (name==TEXT("Headlights") || name==TEXT("Pop_Up_Lids"));
    };
    TArray<uint8> ao;
    int32 aoStart=8;
    if(e46)
    {
        uint32 crc=0;
        FString sidecar=FPaths::ChangeExtension(path,TEXT("jdao"));
        if(FPaths::FileExists(sidecar) && FFileHelper::LoadFileToArray(ao,*sidecar) &&
           ao.Num()==data.points+8 && !FMemory::Memcmp(ao.GetData(),"AO01",4))
            FMemory::Memcpy(&crc,ao.GetData()+4,4);
        if(!crc || crc!=FCrc::MemCrc32(bytes.GetData(),bytes.Num())) ao.Reset();
    }
    int32 pos=8;
    FString last;
    auto flush=[&](){
        if(last.IsEmpty() || onHinge(last)) return;
        auto* component=f.commit(*last);
        if(last==TEXT("GT_Wing")) wing=component;
    };
    for(uint32 i=0;i<sections;++i)
    {
        Header h;
        FMemory::Memcpy(&h,bytes.GetData()+pos,sizeof(Header));
        pos+=44;
        FString name=ANSI_TO_TCHAR(h.label);
        const int32 aoOffset=aoStart;
        aoStart+=h.points;
        if(f.model==0)
        {
            if(name==TEXT("FrontOptics") && h.finish==Window)
            {
                if(!e46){pos+=24*h.points+4*h.indices;continue;}
                h.finish=E46Cover;
            }
            if(name==TEXT("RearOptics") && h.finish==Lamp) h.finish=e46?E46Reverse:Bright;
            if(name==TEXT("Projectors"))
            {
                if(h.finish==Alloy) h.finish=e46?E46Bowl:Alloy;
                else if(h.finish==Ink) h.finish=e46?E46Projector:f.material[Dipped]?Dipped:Window;
                else if(h.finish==Bright) h.finish=e46?E46Bezel:Alloy;
                else if(h.finish==Gold) h.finish=Bright;
            }
            if(e46)
            {
                if(name==TEXT("RearOptics") && h.finish==Bright)h.finish=E46Clear;
                if(name==TEXT("FrontOptics") && h.finish==Gold)h.finish=E46Amber;
                if(name==TEXT("Glass") && h.finish==Window)h.finish=E46Glass;
                if(name==TEXT("Interior") && h.finish==Ink)h.finish=E46Interior;
                if((name==TEXT("AirDam") || name==TEXT("Diffuser")) && h.finish==Ink)h.finish=Weave;
            }
        }
        if(f.material[Dipped] && h.finish==Lamp && (name==TEXT("Headlights") || name==TEXT("Sealed_Beams")))
            h.finish=Dipped;
        if((f.model==0 && name==TEXT("Registration") && h.finish!=Ink) ||
           (f.model==6 && !f.hero && (name==TEXT("Driver") || name.StartsWith(TEXT("Visor")) || name==TEXT("Helmet_Trim"))))
        {
            pos+=24*h.points+4*h.indices;
            continue;
        }
        if((f.model==0||f.model==8) && name==TEXT("GT_Wing") && h.finish==Ink) h.finish=Weave;
        if(f.model==8 && name==TEXT("Side_Blades") && h.finish==Window) h.finish=Weave;
        if(f.model==6 && name==TEXT("Rear_Lenses") && f.material[RoadsterLens]) h.finish=RoadsterLens;
        if(last!=name) {flush(); last=name;}
        auto& b=onHinge(name)?hinged[h.finish]:f.batch[h.finish];
        hasStop|=h.finish==Stop;
        // Traffic combines parts by surface. Rebase every incoming section,
        // including a second part sharing the same finish as the first.
        const int32 baseVertex=b.p.Num();
        const bool painted=h.finish==Paint || h.finish==Navy;
        if(f.hero){
            b.p.Reserve(h.points); b.n.Reserve(h.points); b.tangents.Reserve(h.points);
        }
        if(painted)b.colors.Reserve(h.points);
        for(uint32 j=0;j<h.points;++j,pos+=24)
        {
            float a[6];
            FMemory::Memcpy(a,bytes.GetData()+pos,24);
            b.p.Emplace(a[0],a[1],a[2]);
            const double size=h.finish==Weave?12.:(h.finish==Tail||h.finish==Stop)?15.:33.;
            if(painted)
                b.colors.Emplace(ao.IsEmpty()?255:ao[aoOffset+j],cleanPanel(f,b.p.Last()),255,255);
            if(patrol && h.finish==Paint)
                b.uv.Add(patrolUV(name,a));
            else if(patrol && h.finish==Lamp)
            {
                const bool fog=name==TEXT("Fog_Lamps");
                b.uv.Emplace(fog?.20+(FMath::Abs(a[1])-69.)/82.:(FMath::Abs(a[1])-40.)/48.,
                             fog?.70+(38.65-a[2])/43.:(84.-a[2])/27.);
            }
            else if(e46 && (h.finish==Stop || h.finish==E46Clear || h.finish==E46Reverse))
                b.uv.Emplace((FMath::Abs(a[1])-34.)/44.,(92.-a[2])/22.);
            else if(h.finish==E46Cover){
                const auto& point=b.p.Last();
                b.uv.Add(point.Z<50.?coverUV(point,60.823,70.417,30.999,39.637):
                                     coverUV(point,32.384,70.237,58.194,72.617));
            }
            else if(h.finish==E46Amber)
                b.uv.Emplace((FMath::Abs(a[1])-66.5)/16.,(72.8-a[2])/15.);
            else if(h.finish==E46Projector || h.finish==Dipped){
                // Clamp shared meshes to the non-emissive edge of the map.
                const V front=pivot+deployed.RotateVector(b.p.Last()-pivot);
                b.uv.Emplace(FMath::Clamp(.5+(FMath::Abs(front.Y)-lamp.y)/lamp.width,.002,.998),
                             FMath::Clamp(.5+(lamp.z-front.Z)/lamp.height,.002,.998));
            }
            else if(h.finish==E46Bowl)
            {
                const bool fog=a[2]<50.f;
                b.uv.Emplace(.5+(FMath::Abs(a[1])-(fog?65.64:44.6))/(fog?11.:10.6),
                             .5+((fog?35.32:65.3)-a[2])/(fog?9.8:10.7));
            }
            else if(h.finish==RoadsterLens)
                b.uv.Emplace((FMath::Abs(a[1])-33.25)/38.,(75.25-a[2])/17.);
            else b.uv.Emplace((a[0]+a[1]*.79)/size,(a[2]+a[1]*.48)/size);
            V n(a[3],a[4],a[5]);
            b.n.Add(n);
            b.tangents.Emplace((n^(FMath::Abs(n.Z)<.9?Z:X)).GetSafeNormal(),false);
        }
        const int32 first=b.tris.AddUninitialized(h.indices);
        FMemory::Memcpy(b.tris.GetData()+first,bytes.GetData()+pos,4*h.indices);
        if(baseVertex)for(uint32 k=0;k<h.indices;k++) b.tris[first+k]+=baseVertex;
        if(h.finish==Dipped){
            auto& cover=onHinge(name)?hinged[FrontCover]:f.batch[FrontCover];
            layerHeadlamp(f,b,cover,baseVertex,first,deployed,pivot);
        }
        layerTailOptics(f,name,h.finish,b,baseVertex,first);
        pos+=4*h.indices;
    }
    flush();
    if(lamp.lift>0.)carrier=f.commit(TEXT("RetractableLamps"),nullptr,true,hinged);
    if(f.model==0)
    {
        f[Plate].grid(-X,8,3,[](double u,double v){
            return V(-228.92+.45*sq(u*2.-1.)+v*.1,50.*(u-.5),84.9-13.9*v);
        });
        f.commit(TEXT("RearPlate"));
        auto badge=[&](V center,V horizontal,V up){
            auto& emblem=f[Roundel];
            int32 begin=emblem.p.Num();
            emblem.grid(center.X>0?X+Z:-X,40,3,[&](double u,double v){
                return center+(horizontal*cos(Tau*u)+up*sin(Tau*u))*(.0001+v)*3.94;
            });
            for(int32 i=begin;i<emblem.uv.Num();++i)
            {
                auto& q=emblem.uv[i];
                q=FVector2D(.5+.5*q.Y*cos(Tau*q.X),.5-.5*q.Y*sin(Tau*q.X));
            }
        };
        badge({-228.66,0,94.},Y,Z);
        badge({199.,0,76.65},-Y,V(-.913,0,.406));
        f[Signature].grid(-X,16,2,[](double u,double v){
            const double y=23.+u*18.;
            return V(-227.8+.00123*sq(y)-v*.65,y,98.-v*4.5);
        });
        f.commit(TEXT("HeritageBadges"));
    }
    else if(f.model==1)
    {
        f[Ink].box({-232.95,0.,50.},{1.21,21.25,6.6});
        f[Plate].grid(-X,4,2,[](double u,double v){
            return V(-234.25,40.5*(u-.5),56.-12.*v);
        });
        f.commit(TEXT("RivalPlate"));
    }
    else
    {
        // Surveyed centres of rear recesses, including the local panel rake.
        struct Mount {double x,z,w,h,slope;};
        static constexpr Mount fascia[]={
            {},{}, {-216.75,36.,47.,11.5,-.04}, {-214.8,44.,40.,12.,-.12},
            {-219.04,52.1,31.,10.5,0.}, {-219.61,45.,37.,11.,.13},
            {-188.1,64.,39.,12.8,.074}, {-229.14,52.,35.,10.,-.70},
            {-204.1,62.2,48.,12.,0.}, {-217.22,76.,45.,13.,.27},
            {-242.99,48.8,38.,12.,.17}, {-179.89,65.4,41.,9.5,.01}
        };
        const Mount m=fascia[f.model];
        auto plate=[&](double x,double z,double w,double h,double tilt,double sign){
            auto panel=[&](double u,double v,double margin,double depth){
                const double dz=(.5-v)*(h+margin);
                return V(x+dz*tilt+depth*sign,sign*(.5-u)*(w+margin),z+dz);
            };
            f[Ink].grid(X*sign,4,2,[&](double u,double v){return panel(u,v,0.,0.);});
            f[Plate].grid(X*sign,4,2,[&](double u,double v){return panel(u,v,-.89,.21);});
        };
        plate(m.x,m.z,m.w,m.h,m.slope,-1.);
        if(patrol)plate(227.56,44.4,44.5,14.1,-.069,1.);
        if(f.model==8)plate(230.6,42.7,48.,12.,0.,1.);
        f.commit(TEXT("Registration"));
    }
    UE_LOG(LogTemp,Display,TEXT("JingDrive vehicle art %s, %u material sections, %s"),*path,sections,
           f.hero?TEXT("individual parts"):TEXT("batched body"));
    return true;
}

// JD01 contains the right-hand assembly. Rotate the whole hub a half turn
// about local X on the left, retaining normals, winding and caliper position.
static void castWheel(Factory& f,const MeshData& data,double s,USceneComponent* knuckle,
                      USceneComponent* rolling,USceneComponent*& rimMesh)
{
    int32 pos=8;
    for(uint32 i=0;i<data.sections;++i)
    {
        Header h;
        FMemory::Memcpy(&h,data.bytes.GetData()+pos,sizeof(h));
        pos+=44;
        const FString part=ANSI_TO_TCHAR(h.label);
        const bool rimPart=part==TEXT("Rim");
        const bool caliper=part==TEXT("Caliper");
        const bool disc=h.finish==Alloy && f.material[E46Disc];
        auto& b=f.batch[disc?uint32(E46Disc):h.finish];
        b.p.Reserve(h.points);
        b.n.Reserve(h.points);
        b.tangents.Reserve(h.points);
        b.uv.Reserve(h.points);
        for(uint32 j=0;j<h.points;++j,pos+=24)
        {
            float a[6];
            FMemory::Memcpy(a,data.bytes.GetData()+pos,24);
            b.p.Emplace(a[0],s*a[1],s*a[2]);
            const V normal(a[3],s*a[4],s*a[5]);
            b.n.Add(normal);
            const V basis=FMath::Abs(normal.X)<.97?X:Z;
            b.tangents.Emplace((basis-normal*(normal|basis)).GetSafeNormal(),false);
            b.uv.Emplace(.5+a[0]/37.,.5-a[2]/37.);
        }
        const int32 start=b.tris.AddUninitialized(h.indices);
        FMemory::Memcpy(b.tris.GetData()+start,data.bytes.GetData()+pos,h.indices*4);
        pos+=h.indices*4;
        if(rimPart)
        {
            auto& badge=f[Roundel];
            badge.grid(Y*s,36,2,[&](double u,double v){
                return radial(u)*(.001+2.62*v)+Y*s*(11.94-.054*v*v);
            });
            for(auto& uv:badge.uv)
                uv=FVector2D(.5+.5*s*uv.Y*cos(Tau*uv.X),.5-.5*uv.Y*sin(Tau*uv.X));
            rimMesh=f.commit(TEXT("Rim"),rolling);
        }
        else if(caliper) f.commit(TEXT("Caliper"),knuckle);
        else f.commit(TEXT("VentedRotor"),rolling);
    }
}

void tire(Factory& f,double side,bool patrol)
{
    auto& mesh=f[Sidewall];
    const int steps=f.hero?112:patrol?64:36;
    const bool detailedTread=f.hero||patrol;
    auto sweep=[&](const jd_tire::Profile& profile,double sign,bool across){
        const int start=mesh.p.Num();
        const int n=profile.count*(steps+1);
        mesh.p.Reserve(start+n);mesh.n.Reserve(start+n);
        mesh.tangents.Reserve(start+n);mesh.uv.Reserve(start+n);
        mesh.tris.Reserve(mesh.tris.Num()+6*steps*(profile.count-1));
        for(int row=0;row<profile.count;++row){
            const auto& ring=profile.rings[row];
            const auto& prev=profile.rings[std::max(0,row-1)];
            const auto& next=profile.rings[std::min(profile.count-1,row+1)];
            const double dr=prev.inset-next.inset,dy=prev.lateral-next.lateral;
            const bool join=across?(row==0||row==profile.count-1):row==profile.count-1;
            for(int i=0;i<=steps;++i){
                const double u=double(i)/steps;
                const V radialDir=radial(u),around=radial(u+.25);
                mesh.p.Add(radialDir*(f.radius-ring.inset)+Y*(sign*ring.lateral));
                mesh.n.Add(join?radialDir:(radialDir*dy+Y*(sign*dr)).GetSafeNormal());
                // Left and right outboards both read correctly at the crown.
                const double coord=across?u:.5+sign*(.25-u);
                mesh.uv.Emplace(coord,ring.pixel/1024.);
                mesh.tangents.Emplace(across?around:around*(-sign),false);
                if(!row || !i)continue;
                int d=start+row*(steps+1)+i,b=d-steps-1,c=d-1,a=b-1;
                if(sign>0)mesh.tris.Append({a,c,d,a,d,b});
                else mesh.tris.Append({a,b,d,a,d,c});
            }
        }
    };
    // The tread never extends above the rolling radius. The four main
    // drainage grooves are negative relief, with a 5.18 mm-deep floor.
    sweep(jd_tire::shoulder(detailedTread),side,false);
    sweep(jd_tire::shoulder(false),-side,false);
    sweep(jd_tire::tread(detailedTread),1.,true);
}
void rim(Factory& f,double s,int design)
{
    double r=f.radius-9.;
    const bool roadster=f.model==6 && design==0;
    int spokes=design==0?10:design==1?6:14;
    int steps=f.hero?80:36;
    f[Rim].grid(s*Y,steps,3,[&](double u,double v){
        return radial(u)*(r-2.15+v*2.95)+Y*s*(12.32+sin(Tau*v*.5)*.6);
    });
    f[Ink].grid(V::ZeroVector,steps,1,[&](double u,double v){
        return radial(u)*(r-.48)+Y*s*(12.-v*22.);
    },true);
    if(!f.hero)
    {
        f[Ink].rod(s*Y*9.,s*Y*9.2,r-1.,32);
        spokes=6;
    }
    if(roadster)spokes=8;
    for(int i=0;i<spokes;++i)
    {
        double u=double(i)/spokes;
        V axis=radial(u);
        if(roadster)
        {
            const V tangent=radial(u+.25);
            // Tapered cast spokes blend into the dished barrel.
            auto spoke=[&](double t,double v){
                double angle=v*Tau;
                return axis*(4.3+t*(r-5.6))+s*Y*(10.75+.9*sq(t)+1.38*cos(angle))
                    +tangent*((1.85+.63*sq(2*t-1))*sin(angle)+.67*sin(t*Tau*.5));
            };
            for(double side:{-1.,1.})
                f[Rim].grid(s*Y*side,f.hero?10:4,f.hero?8:4,[&](double t,double v){
                    return spoke(t,(side<0?.25:-.25)+.5*v);
                });
        }
        else
        {
            // Smoothed cast sections taper into the barrel. Stay inside the
            // existing centre cap, rotor and rolled rim lip envelope.
            const bool split=design==0 && f.hero;
            const V tangent=radial(u+.25);
            for(int branch=0;branch<(split?2:1);++branch){
                const double curve=split?(branch?1.:-1.):design==2?1.:0.;
                auto cast=[&](double t,double a){
                    double width=split?.74:design==1?2.21:1.18;
                    double bend=curve*(split?.61+1.49*t:1.64*t*t);
                    double dish=10.88+1.04*t-.61*sin(Tau*.5*t);
                    return axis*(4.51+(r-5.24)*t)+tangent*(bend+width*(1.15-.25*t)*sin(a))
                        +s*Y*(dish+1.051*cos(a));
                };
                for(double k:{-1.,1.})
                    f[Rim].grid(s*Y*k,f.hero?7:3,f.hero?6:3,[&](double t,double v){
                        return cast(t,Tau*((k>0?-.25:.25)+.5*v));
                    });
            }
        }
    }
    f[Rim].rod(Y*s*9.,Y*s*12.9,5.5,steps);
    if(f.hero)
    {
        f[Ink].rod(Y*s*12.91,Y*s*13.4,3.1,24);
        f[Navy].rod(Y*s*13.41,Y*s*13.6,2.4,24);
        f[Bright].grid(s*Y,56,2,[&](double u,double v){
            return radial(u)*(r-1.17+.57*v)+Y*s*13.04;
        });
        int studs=f.model==6?4:5;
        for(int j=0;j<studs;++j)
        {
            V p=radial(double(j)/studs)*4.25;
            f[Alloy].rod(p+Y*s*12.9,p+Y*s*13.62,.67,8);
        }
    }
}
}

#include "DamageArt.inl"

void FCarArt::Build(AActor* Owner,USceneComponent* Parent,int Model,int Style)
{
    using namespace jdcar;
    Body=mount<USceneComponent>(Owner,Parent,TEXT("SprungBody"));
    auto* shell=mount<USceneComponent>(Owner,Body,TEXT("BodyMount"));
    BodyMount=shell;
    DamageArt.Reset();
    Factory f(Owner,shell,Model,Style);
    HalfTrackToBase=.5*f.track/f.base;
    const V scale(f.base/Shell::axle,f.track/80.,1.);
    shell->SetRelativeScale3D(scale);
    Shell shape(f);
    bool hasStop=false;
    const bool patrol=Model==9 && (Style==2||Style==4||Style==5);
    HullId=patrol?12:Model;
    bool imported=detailed(f,Spoiler,LampCarrier,hasStop,patrol);
    if(LampCarrier){
        const auto& mountInfo=LowBeamMounts[Model];
        LiftPivot=V(mountInfo.hingeX,0.,mountInfo.hingeZ);
        LiftDegrees=mountInfo.lift;
    }
    if(imported) shell->SetRelativeScale3D(V::OneVector);
    else
    {
        UE_LOG(LogTemp,Warning,TEXT("JingDrive procedural fallback for Car%d"),Model);
        shape.sides();
        shape.cabin();
        shape.ends();
    }
    if(patrol)
    {
        const double z=imported?145.15:shape.height+3.;
        if(imported)patrolFinishes(f,Style);
        patrolBar(f,z);
        if(!imported)for(double s:{-1.,1.})
            f[Navy].grid(Y*s,20,4,[&](double u,double v){return shape.side(-90.+180.*u,42.+14.*v,s,1.23);});
        Beacon[0]=f.material[Red]; Beacon[1]=f.material[Blue];
        auto* flash=mount<UPointLightComponent>(Owner,shell,TEXT("PatrolFlash"),V(-23,0,z+21));
        flash->SetCastShadows(false);
        flash->SetIntensityUnits(ELightUnits::Lumens);
        flash->SetIntensity(3.2f);
        flash->SetSourceRadius(14.f);
        flash->SetAttenuationRadius(305.f);
        flash->SetVisibility(false);
        flash->RegisterComponent();
        BeaconLight=flash;
        Siren(false,false);
    }
    if(!imported&&(Style==0||Style==1))
    {
        shape.spoiler();
        Spoiler=f.commit(TEXT("GT_Wing"));
    }
    if(!f.hero)
    {
        // NPCs batch by finish instead of by serviceable body part.
        f.commit(TEXT("TrafficShell"),nullptr,true);
    }
    // Parked actors receive no SetNight calls. Keep all of their lights dark.
    glow(f.material[Lamp],0.f);
    IsProjector=imported && f.material[E46Projector]!=nullptr;
    DippedLens=IsProjector?f.material[E46Projector]:
        (imported && f.material[Dipped]?f.material[Dipped]:f.material[Lamp]);
    if(auto* lens=DippedLens.Get())glow(lens,0.f);
    if(Style==0){
        auto* pattern=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDLowBeam.M_JDLowBeam"),nullptr,LOAD_NoWarn);
        const BeamMount lamp=imported?LowBeamMounts[Model]:BeamMount{shape.front+4.,56.,65.,26.,12.,true};
        BeamCandela=pattern?(lamp.halogen?4100.f:5200.f):38.f;
        LowBeams[0]=lowBeam(f,lamp,-1.,pattern);
        LowBeams[1]=lowBeam(f,lamp, 1.,pattern);
        NearBeams[0]=nearBeam(f,lamp,-1.);
        NearBeams[1]=nearBeam(f,lamp, 1.);
        UE_LOG(LogTemp,Display,TEXT("JD low beams car %d, masked %d, projector %d, %.0f cd"),
               Model,int(pattern!=nullptr),int(IsProjector),BeamCandela);
    }
    Stop=(hasStop||!imported)?f.material[jdcar::Stop]:nullptr;
    if(imported && Model==6)Optic=f.material[RoadsterLens];
    Coat=f.material[Paint]; Stripe=f.material[Navy]; RimFinish=f.material[Rim];
    ProbeMaterials=MoveTemp(f.probes);
    PlateLamp=f.material[Plate];
    Reverse=imported?f.material[E46Reverse]:nullptr;
    MeshData wheelData;
    const bool useCastWheel=Model==0 && imported && f.hero &&
        readMesh(FPaths::ProjectContentDir()/TEXT("Art/E46Wheel.jdmesh"),wheelData);
    if(Model==0 && f.hero)
        UE_LOG(LogTemp,Display,TEXT("E46 street probe materials %d, cast wheel %d"),ProbeMaterials.Num(),int(useCastWheel));
    HubHeight=f.radius;
    for(int i=0;i<4;++i)
    {
        double s=(i%2)?1.:-1.;
        V p(i<2?f.base:-f.base,s*f.track,f.radius);
        Knuckle[i]=mount<USceneComponent>(Owner,Parent,TEXT("Upright"),p);
        Rotor[i]=mount<USceneComponent>(Owner,Knuckle[i],TEXT("RollingHub"));
        if(Model==6) Knuckle[i]->SetRelativeScale3D(V(1.,.784,1.));
        tire(f,s,patrol);
        if(patrol){
            patrolWheel(f,s);
            RimMesh[i][0]=f.commit(TEXT("PatrolWheel"),Rotor[i],true);
            continue;
        }
        if(f.hero)f.commit(TEXT("Tire"),Rotor[i]);
        if(useCastWheel)
            castWheel(f,wheelData,s,Knuckle[i],Rotor[i],RimMesh[i][0]);
        else if(f.hero)
        {
            f[Alloy].rod(Y*s*4.,Y*s*7.7,17.9,44);
            for(int t=0;t<40;++t)
            {
                V a=radial(t*.025)*(t%2?15.:16.7);
                f[Ink].rod(a+Y*s*7.7,a+Y*s*7.93,.39,5);
            }
            f.commit(TEXT("VentedRotor"),Rotor[i]);
            f[Gold].box({i<2?-14.:14.,s*6.8,0.},{3.3,3.6,7.6});
            f.commit(TEXT("Caliper"),Knuckle[i]);
        }
        for(int design=useCastWheel?1:0;design<(f.hero?3:1);++design)
        {
            rim(f,s,design);
            RimMesh[i][design]=f.commit(TEXT("Rim"),Rotor[i],true);
            if(design!=0) RimMesh[i][design]->SetVisibility(false);
        }
    }
    if(Style==1) Customize(1,2,true);
    Brakes(false);
}

void FCarArt::SetStreetProbe(UTexture* Probe)
{
    if(!Probe) return;
    for(const auto& ref:ProbeMaterials)
        if(auto* m=ref.Get())m->SetTextureParameterValue(TEXT("StreetProbe"),Probe);
}

void FCarArt::Pose(float Steer,float Pitch,float Roll,const double* Spin,const double* Travel)
{
    if(!Body) return;
    // Keep the combined fender motion inside the prototype arch clearance.
    const float scale=FMath::Max(1.f,(137*FMath::Abs(Pitch)+94*FMath::Abs(Roll))/5.2f);
    Body->SetRelativeRotation(FRotator(FMath::RadiansToDegrees(Pitch)/scale,0,FMath::RadiansToDegrees(Roll)/scale));
    for(int i=0;i<4;++i)
    {
        if(i<2)
        {
            const double angle=jd::steering::wheelAngle(Steer,1.,i==0?-HalfTrackToBase:HalfTrackToBase);
            Knuckle[i]->SetRelativeRotation(FRotator(0,FMath::RadiansToDegrees(angle),0));
        }
        if(Spin) Rotor[i]->SetRelativeRotation(FRotator(-FMath::RadiansToDegrees(Spin[i]),0,0));
        if(Travel){
            auto position=Knuckle[i]->GetRelativeLocation();
            position.Z=HubHeight+Travel[i];
            Knuckle[i]->SetRelativeLocation(position);
        }
    }
}
void FCarArt::Customize(int Paint,int Rims,bool Wing)
{
    if(!Coat||!RimFinish) return;
    static const FLinearColor body[]={{.525,.575,.645},{.294,.024,.015},{.042,.24,.265}};
    static const FLinearColor finishes[]={{.315,.336,.36},{.099,.105,.128},{.32,.225,.135}};
    Rims=FMath::Clamp(Rims,0,2);
    jdcar::color(Coat,body[FMath::Clamp(Paint,0,2)]);
    static const FLinearColor e46Finishes[]={{.446,.479,.522},{.162,.173,.208},{.35,.249,.149}};
    jdcar::color(RimFinish,ProbeMaterials.IsEmpty()?finishes[Rims]:e46Finishes[Rims]);
    if(Spoiler) Spoiler->SetVisibility(Wing);
    for(auto& row:RimMesh)
    for(int j=0;j<3;++j) if(row[j]) row[j]->SetVisibility(j==Rims);
}
void FCarArt::PatrolPose(double Time,double Yaw,double Speed,double Spin)
{
    // Estimate steering and spring load from the simulated trajectory. Drop
    // stale samples when a distant patrol returns to the visible set.
    const double dt=Time-PatrolTime;
    if(dt>0 && dt<.22 && PatrolTime>=0){
        const double rate=std::remainder(Yaw-PatrolYaw,jdcar::Tau)/dt;
        const double acceleration=FMath::Clamp((Speed-PatrolSpeed)/dt,-8.,6.);
        const double alpha=1.-std::exp(-dt*9.);
        const double steer=std::atan(2.7*rate/FMath::Max(Speed,2.5));
        PatrolSteer+=alpha*(FMath::Clamp(steer,-.54,.54)-PatrolSteer);
        PatrolPitch+=alpha*(acceleration*.0024-PatrolPitch);
        PatrolRoll+=alpha*(FMath::Clamp(-rate*Speed*.0026,-.024,.024)-PatrolRoll);
        Brakes(PatrolPitch<-.003 || Speed<.2);
    }
    else if(dt!=0){
        PatrolPitch=PatrolRoll=PatrolSteer=0.;
        Brakes(Speed<.2);
    }
    PatrolTime=Time;PatrolYaw=Yaw;PatrolSpeed=Speed;
    const double spin=Spin*.33/.332;
    const double wheels[]={spin,spin,spin,spin};
    Pose(PatrolSteer,PatrolPitch,PatrolRoll,wheels);
}
void FCarArt::Siren(bool On,bool Phase)
{
    int state=On?(Phase?1:2):0;
    if(state==LastSiren||!Beacon[0]) return;
    LastSiren=state;
    jdcar::glow(Beacon[0],state==1?16.f:.08f);
    jdcar::glow(Beacon[1],state==2?16.f:.08f);
    if(auto* flash=BeaconLight.Get()){
        flash->SetVisibility(On);
        if(On){
            flash->SetRelativeLocation(FVector(-23,Phase?-29.:29.,166.));
            flash->SetLightColor(Phase?FLinearColor(1,.009,.004):FLinearColor(.007,.095,1));
        }
    }
}
void FCarArt::SetNight(float Darkness)
{
    const float night=FMath::Clamp(Darkness,0.f,1.f);
    if(LastNight==night)return;
    LastNight=night;
    if(LampCarrier){
        // Lift before switching the filaments on. On dawn the same cam closes
        // only once both lamps are dark. The MX-5's already-open pods stay fixed.
        const FQuat turn=FRotator(LiftDegrees*jdcar::ease((night-.035f)/.145f),0.,0.).Quaternion();
        LampCarrier->SetRelativeLocationAndRotation(LiftPivot-turn.RotateVector(LiftPivot),turn);
    }
    const float power=float(jdcar::ease((night-.18f)/.72f));
    if(auto* lens=DippedLens.Get()){
        if(IsProjector){
            // No texture swap at dusk. Preserve the reflector's daylight
            // finish while the narrow core rises ahead of its outer halo.
            jdcar::color(lens,FLinearColor(.24+.146*power,.32+.108*power,.409+.075*power));
            jdcar::glow(lens,.083f+74.f*power);
        }else jdcar::glow(lens,.021f+14.8f*power);
    }
    UpdateBeams(power);
    if((night==1.f || night==0.f) && NearBeams[0].IsValid())
        UE_LOG(LogTemp,Display,TEXT("JD headlamps %.2f | lens %d | profile %.0f | fill %.1f"),
               night,int(DippedLens.IsValid()),BeamCandela*power,22.f*power);
    UpdateRearLights();
}

void FCarArt::Brakes(bool On,bool Reversing)
{
    const int state=int(On)+2*int(Reversing);
    if(LastBrake==state)return;
    LastBrake=state;
    UpdateRearLights();
}

void FCarArt::UpdateRearLights()
{
    const bool on=LastBrake>0 && (LastBrake&1);
    const bool reversing=LastBrake>0 && (LastBrake&2);
    const bool parked=LastNight<0.f;
    const float marker=float(jdcar::ease((LastNight-.1f)/.75f));
    if(Optic){
        Optic->SetScalarParameterValue(TEXT("BrakeGlow"),on?2.84f:parked?0.f:.041f+.51f*marker);
        Optic->SetScalarParameterValue(TEXT("ReverseGlow"),reversing?1.38f:0.f);
    }
    if(auto* plate=PlateLamp.Get())jdcar::glow(plate,.096f*marker);
    if(auto* reverse=Reverse.Get())jdcar::glow(reverse,reversing?3.68f:0.f);
    if(!Stop)return;
    // On the NA the separate Stop mesh is only the high-level brake lamp.
    const float running=(parked || Optic)?0.f:Reverse.IsValid()?.654f+1.12f*marker:.255f+.93f*marker;
    jdcar::glow(Stop,on?4.25f:running);
    jdcar::color(Stop,on?FLinearColor(1,.018,.009):FLinearColor(.376,.0035,.003));
}
