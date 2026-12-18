#include "City.h"
#include "ProceduralMeshComponent.h"
#include "Roads.h"
#include "Wangjing.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Math/RandomStream.h"
#include "CityScale.h"
#include "ServiceZones.h"
#include "RoadSteps.h"
#include <algorithm>
#include <cmath>

// Runtime geometry. Dimensions in metres, colours sRGB. Each mesh / finish /
// collision group has one component, regardless of the number of city blocks.
namespace jd_city {
constexpr uint32 Stone=0xb4aa99, Metal=0x777a78, Dark=0x2c3336, Glass=0x45616c, Roof=0x424449;
constexpr uint32 Road=0x48494b, White=0xe1ddd1, Yellow=0xddab4c, Red=0x833b30, Warm=0xffdd99;
constexpr uint32 Brick=0x777570, Walk=0x97938b, Trunk=0x665041, Wood=0x664635;
constexpr uint32 Foliage[]={0x58643c,0x687143,0x45563f,0x7f773f};
constexpr uint32 Render[]={0xbab4a7,0x948b80,0xd3c9b5,0x8c7765,0x756e69};
#include "CityNight.inl"
#include "CityProps.inl"
enum Shape { Box, Tube, Ball, Leaves, Stripe };
// The queryable variants reuse the visible object's mesh, transform, cull
// distance and shadow policy. GlassProxy is for closed panes drawn as quads.
enum Type { Solid, Main, Detail, Paint, Skyline, SolidMain, SolidDetail, SolidSkyline, GlassProxy,
            Prop, PropMain, PropDetail };
const FName& streetPropTag(){
    static const FName tag(TEXT("JDStreetProp"));
    return tag;
}
struct Set {
    struct FixturePart { int32 fixture,index; };
    TArray<FTransform> Instances;
    TArray<FixturePart> Parts;
};
enum Finish { Fascia, Reflect, Shopfront, Concrete, Ceramic, Masonry, Paving, FinishCount };
struct Elevation {
    TArray<FVector> vertices, normals;
    TArray<FVector2D> uv;
    TArray<int32> tris;
    TArray<FProcMeshTangent> tangents;
    void face(FVector centre,FVector u,FVector v,double su,double sv,double u0=0,double v0=0) {
        const int i=vertices.Num();
        const FVector normal=(u^v).GetSafeNormal(),tangent=u.GetSafeNormal();
        for (int j=0;j<4;j++){
            const int col=j&1,row=j>>1;
            vertices.Add((centre+u*(col-.5)+v*(row-.5))*100.);
            normals.Add(normal);
            tangents.Emplace(tangent,false);
            uv.Emplace(u0+su*col,v0+sv*row);
        }
        tris.Append({i,i+2,i+3,i,i+3,i+1});
    }
};
struct Builder {
    NightRig lighting;
    PropRig props;
    int32 activeFixture=INDEX_NONE;
    TGuardValue<int32> fixture(FVector base,double height,double mass,double restAngle=1.48,double throwScale=1.){
        const int32 index=props.fixtures.Num();
        auto& f=props.fixtures.AddDefaulted_GetRef();
        f.base=base*100.;f.height=height;f.mass=mass;f.restAngle=restAngle;f.throwScale=throwScale;
        return TGuardValue<int32>(activeFixture,index);
    }
    void fixtureLight(){
        props.fixtures[activeFixture].lights.Add(lighting.sources.Num()-1);
    }
    void instance(int64 key,FTransform pose){
        auto& group=Sets.FindOrAdd(key);
        const int32 index=group.Instances.Add(pose);
        if(activeFixture!=INDEX_NONE)group.Parts.Add({activeFixture,index});
    }
    Elevation fronts[FinishCount];
    Elevation hills[3];
    Elevation mountainSurfaces[3];
    Elevation bridgeSurfaces[4];
    #include "StreetTrees.inl"
    #include "UrbanDetails.inl"
    #include "MountainRoad.inl"
    #include "ElevatedBridge.inl"
    // Radiance on flat asphalt beyond the radius of dynamic lights. One
    // static sheet of quads, visually clipped by the kerbs and elevated walks.
    void nightSpill(AActor* owner){
        auto* base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDNightSpill.M_JDNightSpill"));
        if(!base)return;
        Elevation pool;
        TArray<FColor> tint;
        for(auto& s:lighting.sources){
            if(!s.groundSpill || s.candela<68.f || s.origin.Z>1800.)continue;
            const double diameter=FMath::Clamp(s.radius*.0114,10.,25.);
            s.spillVertex=pool.vertices.Num();
            pool.face({s.origin.X*.01,s.origin.Y*.01,.013},{diameter,0,0},{0,diameter,0},1.,1.);
            FLinearColor colour=s.colour*FMath::Clamp(s.candela/246.f,.55f,1.f);
            colour.A=1.f;
            const FColor c=colour.ToFColor(false);
            tint.Append({c,c,c,c});
        }
        auto* g=NewObject<UProceduralMeshComponent>(owner);
        g->SetupAttachment(owner->GetRootComponent());
        g->SetMobility(EComponentMobility::Static);
        g->SetCanEverAffectNavigation(false);
        g->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        g->SetGenerateOverlapEvents(false);
        g->SetCastShadow(false);
        g->CreateMeshSection(0,pool.vertices,pool.tris,pool.normals,pool.uv,tint,pool.tangents,false);
        auto* mat=UMaterialInstanceDynamic::Create(base,owner);
        g->SetMaterial(0,mat);
        g->SetVisibility(false);
        owner->AddInstanceComponent(g);
        g->RegisterComponent();
        lighting.channels.Add({mat,-1.f,1.f,false});
        lighting.spill=g;
        UE_LOG(LogTemp,Display,TEXT("JD city asphalt spill: %d pools / 1 section"),tint.Num()/4);
    }
    void trim(AActor* owner){
        auto* geometry=NewObject<UProceduralMeshComponent>(owner);
        geometry->SetupAttachment(owner->GetRootComponent());
        geometry->SetMobility(EComponentMobility::Static);
        geometry->SetCanEverAffectNavigation(false);
        geometry->SetCastShadow(false);
        geometry->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        geometry->SetGenerateOverlapEvents(false);
        const TCHAR* const names[]={TEXT("Sign"),TEXT("Glass"),TEXT("Store"),TEXT("Stone"),TEXT("Tile"),TEXT("Brick"),TEXT("Walk")};
        for(int index=0;index<FinishCount;index++){
            const auto& f=fronts[index];
            const auto asset=FString::Printf(TEXT("/Game/Art/M_JDC%s.M_JDC%s"),names[index],names[index]);
            auto* m=LoadObject<UMaterialInterface>(nullptr,*asset);
            if(!m || f.vertices.IsEmpty()) continue;
            TArray<FColor> occupancy;
            if(index==Reflect){
                // Each facade section owns four vertices. Use a separate seed
                // so changing tenancy never moves a tree, entrance or kerb.
                FRandomStream rooms(73443);
                occupancy.Reserve(f.vertices.Num());
                for(int k=0;k<f.vertices.Num();k+=4){
                    const uint8 gain=uint8(rooms.RandRange(186,255));
                    const FColor lit=rooms.FRand()<.45f ? FColor(gain,gain*9/10,gain*4/5):
                        FColor(gain*9/10,gain,gain);
                    occupancy.Append({lit,lit,lit,lit});
                }
            }
            geometry->CreateMeshSection(index,f.vertices,f.tris,f.normals,f.uv,occupancy,f.tangents,false);
            geometry->SetMaterial(index,m);
        }
        auto* base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDCRidge.M_JDCRidge"));
        for(int i=0;i<3;i++) {
            const auto& f=hills[i];
            if(!base || f.vertices.IsEmpty())continue;
            auto* m=UMaterialInstanceDynamic::Create(base,owner);
            m->SetVectorParameterValue(TEXT("Color"),FLinearColor(.78f+i*.072f,.855f+i*.077f,.84f+i*.13f));
            m->SetScalarParameterValue(TEXT("Roughness"),.94f);
            geometry->CreateMeshSection(FinishCount+i,f.vertices,f.tris,f.normals,f.uv,{},f.tangents,false);
            geometry->SetMaterial(FinishCount+i,m);
        }
        plant(owner);
        mountainMeshes(owner);
        elevatedBridgeMeshes(owner);
        // A world-aligned photographic belt behind the playable districts.
        // South and east read as city. The northern sector backs the 3D ridges.
        if(auto* horizon=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDSHorizon.M_JDSHorizon"))){
            Elevation ring;
            for(int i=0;i<=256;i++){
                const double u=double(i)/256.,a=(u*2.-1.)*UE_DOUBLE_PI;
                const FVector dir(std::cos(a),std::sin(a),0.);
                int k=ring.vertices.Num();
                for(int j=0;j<2;j++){
                    ring.vertices.Add((dir*7800.+FVector(0,-870.,j?-399.:1565.))*100.);
                    ring.normals.Add(-dir);
                    ring.tangents.Emplace(FVector(-dir.Y,dir.X,0.),false);
                    ring.uv.Emplace(u,j?.998:.002);
                }
                if(i)ring.tris.Append({k-2,k-1,k,k,k-1,k+1});
            }
            geometry->CreateMeshSection(FinishCount+3,ring.vertices,ring.tris,ring.normals,ring.uv,{},ring.tangents,false);
            geometry->SetMaterial(FinishCount+3,horizon);
        }
        owner->AddInstanceComponent(geometry);
        geometry->RegisterComponent();
    }
    TMap<int64,Set> Sets;
    FRandomStream Random{592203};
    double randRange(double a,double b){ return a+Random.FRand()*(b-a); }
    int pick(int n){ return Random.RandRange(0,n-1); }
    void mesh(Shape shape,Type type,uint32 rgb,double x,double y,double z,double w,double d,double h,
              double yaw=0,double pitch=0,double roll=0) {
        if (w<=0 || d<=0 || h<=0) return;
        if(shape==Box && (type==Paint || rgb==Road)){
            shape=Stripe;
            z+=(type==Paint ? .017:h*.5);
            h=1.;
        }
        const int64 key=(int64(shape)<<32)+(int64(type)<<24)+rgb;
        instance(key,FTransform(FRotator(pitch,yaw,roll).Quaternion(),FVector(x*100.,y*100.,z*100.),FVector(w,d,h)));
    }
    void box(Type type,uint32 rgb,double x,double y,double z,double w,double d,double h,
             double yaw=0,double pitch=0,double roll=0) {
        mesh(Box,type,rgb,x,y,z,w,d,h,yaw,pitch,roll);
    }
    void finish(AActor* owner) {
        trim(owner);
        UStaticMesh* shapes[]={
            LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")),
            LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder")),
            LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere")),
            LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"))};
        auto* canopy=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDSBranch.M_JDSBranch"));
        auto* roadPaint=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDRoadPaint.M_JDRoadPaint"));
        auto* meadow=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDMeadow.M_JDMeadow"));
        auto* bark=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDCBark.M_JDCBark"));
        auto* asphalt=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDRoad.M_JDRoad"));
        UMaterialInterface* base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDCar.M_JDCar"));
        if (!base) base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
        TMap<uint32,UMaterialInstanceDynamic*> paints;
        int32 total=0;
        for (auto& group:Sets) {
            int64 key=group.Key;
            const Type groupType=Type((key>>24)&255);
            const bool streetProp=groupType==Prop || groupType==PropMain || groupType==PropDetail;
            const Type type=(groupType==SolidMain || groupType==PropMain) ? Main:
                            (groupType==SolidDetail || groupType==PropDetail) ? Detail:
                            groupType==SolidSkyline ? Skyline:groupType==Prop ? Solid:groupType;
            const bool solid=groupType==Solid || groupType!=type || groupType==GlassProxy;
            const uint32 rgb=key&0xffffff;
            auto* ism=NewObject<UInstancedStaticMeshComponent>(owner);
            ism->SetupAttachment(owner->GetRootComponent());
            ism->SetMobility(EComponentMobility::Static);
            ism->SetStaticMesh(shapes[std::min<int64>(key>>32,Leaves)]);
            ism->SetCanEverAffectNavigation(false);
            ism->SetGenerateOverlapEvents(false);
            ism->SetCollisionObjectType(ECC_WorldStatic);
            ism->SetCollisionResponseToAllChannels(ECR_Block);
            ism->SetCollisionEnabled(solid ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
            if(streetProp)ism->ComponentTags.Add(streetPropTag());
            if(type==GlassProxy)ism->SetVisibility(false);
            ism->SetCastShadow(type!=Paint && type!=Detail && type!=Skyline && type!=GlassProxy);
            int32 dist=type==Paint ? 20000 : type==Detail ? 15500 : type==Main ? 39000 : 0;
            if (dist) ism->SetCullDistances(dist-1600,dist);
            if (rgb==Road && asphalt) ism->SetMaterial(0,asphalt);
            else if(type==Skyline && (key>>32)==Box && rgb==Foliage[2] && meadow)ism->SetMaterial(0,meadow);
            else if(rgb==0x443d36 && bark)ism->SetMaterial(0,bark);
            else if (base) {
                bool isLeaf=(key>>32)==Leaves && canopy;
                const bool isLine=type==Paint && (rgb==White || rgb==Yellow) && roadPaint;
                auto*& mat=paints.FindOrAdd(rgb+(isLeaf?(type==Skyline?0x3000000:0x1000000):isLine?0x2000000:0));
                if (!mat) {
                    mat=UMaterialInstanceDynamic::Create(isLeaf?canopy:isLine?roadPaint:base,owner);
                    if(isLeaf) {
                        const FLinearColor shade(1.06f*float((rgb>>16)&255)/89.f,
                            1.015f*float((rgb>>8)&255)/100.f,.93f*float(rgb&255)/63.f,1.f);
                        mat->SetVectorParameterValue(TEXT("Tint"),type==Skyline?shade*FLinearColor(.39f,.42f,.52f,1.f):shade);
                    }
                    mat->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(FColor(
                        uint8(rgb>>16),uint8(rgb>>8),uint8(rgb),255)));
                    mat->SetScalarParameterValue(TEXT("Roughness"),rgb==Glass ? .19f:.8f);
                    mat->SetScalarParameterValue(TEXT("Metallic"),rgb==Glass ? .55f:.0f);
                    lighting.paint(mat,rgb);
                }
                ism->SetMaterial(0,mat);
            }
            owner->AddInstanceComponent(ism);
            ism->AddInstances(group.Value.Instances,false,false,false);
            ism->RegisterComponent();
            for(const auto& part:group.Value.Parts){
                props.fixtures[part.fixture].parts.Add({ism,part.index});
                if(streetProp)props.colliders.FindOrAdd(ism).Add(part.index,part.fixture);
            }
            total+=group.Value.Instances.Num();
        }
        UE_LOG(LogTemp,Display,TEXT("JD city: %d instances / %d groups"),total,Sets.Num());
    }
    // A common ground plane for both branches of the pass avoids non-drivable
    // triangle seams. Road centre and shoulder pieces are laid in its tangent frame.
    void strip(Type type,uint32 rgb,double x,double y,double z,double w,double d,double h,
               double dx=1,double dy=0,bool climb=false) {
        double yaw=std::atan2(dy,dx);
        double cosSlope=climb ? 1/std::sqrt(1.0064):1.;
        double roll=climb ? std::atan(.08):0;
        // Mid-section tangent to h(y)=(-1400-y)*.08, including endpoint overlap.
        double g=climb ? (-y-1400)*.08:jd::height(x,y);
        auto rot=FQuat(FVector::XAxisVector,-roll)*FQuat(FVector::ZAxisVector,yaw);
        // A separate plane avoids thin non-uniform box transforms in the
        // instance buffer. Offset paint 23 mm above the contact surface.
        const bool flat=(type==Paint || rgb==Road);
        if(flat){
            z+=(type==Paint ? .017:h*.5);
            h=1.;
        }
        const int64 key=(int64(flat ? Stripe:Box)<<32)+(int64(type)<<24)+rgb;
        instance(key,FTransform(rot,FVector(100*x,100*y,(g+z)*100),
                FVector(w*std::hypot(dx,dy/cosSlope),d*std::hypot(dy,dx/cosSlope),h)));
    }
    void tree(double x,double y,double scale=1) {
        const double z=jd::height(x,y);
        // Dense, tilted inner sprays and smaller overlapping tips, hand-authored masks.
        const bool hero=(std::abs(x)<65. && std::abs(y)<570.) ||
                        (x< -450. && x> -850. && y>=-520. && y<=132.) ||
                        (x>195. && x<476. && y< -909. && y> -1210.) ||
                        (x>712. && x<966. && std::abs(y+905.)<69.);
        const double h=randRange(6.6,10.8)*scale;
        const double r=h*.46;
        const uint32 leaf=Foliage[pick(4)];
        const auto trunk=fixture({x,y,z},h,std::clamp(82.*scale*scale,45.,140.),1.29);
        mesh(Tube,Prop,0x443d36,x,y,z+h*.157,.246*scale,.263*scale,h*.314);
        // Keep canopy variation independent of street and building layout.
        FRandomStream crown(int32(x*118.7+y*51.3));
        if(hero){
            auto& tile=grove({x,y,z});
            auto& f=props.fixtures[activeFixture];
            for(int i=0;i<2;++i){
                const auto& surface=i?tile.wood:tile.leaves;
                f.crown[i].firstVertex=surface.vertices.Num();
                f.crown[i].firstIndex=surface.tris.Num();
            }
            avenue(FVector(x,y,z+h*.306),h,r,crown);
            for(int i=0;i<2;++i){
                const auto& surface=i?tile.wood:tile.leaves;
                f.crown[i].vertices=surface.vertices.Num()-f.crown[i].firstVertex;
                f.crown[i].indices=surface.tris.Num()-f.crown[i].firstIndex;
            }
            tile.fixtures.Add(activeFixture);
            return;
        }
        const float phase=360.f*crown.FRand();
        auto twig=[&](FVector a,FVector b,double diameter){
            FVector mid=(a+b)*.5;
            auto orient=(b-a).Rotation();
            mesh(Tube,Main,0x443d36,mid.X,mid.Y,mid.Z,diameter,diameter,(b-a).Size()+.05,orient.Yaw,orient.Pitch-90.);
        };
        FVector base(x,y,z+h*.306);
        const double t0=phase*.01745329252;
        FVector split=base+FVector(.11*std::cos(t0),.15*std::sin(t0),h*.111);
        FVector leader=split+FVector(-.21*std::sin(t0),.19*std::cos(t0),h*.287);
        twig(base,split,.194*scale);
        twig(split,leader,.134*scale);
        const int count=5;
        for(int i=0;i<count;++i) {
            double a=phase+i*137.507,t=a*.01745329;
            FVector dir(std::cos(t),std::sin(t),0.);
            FVector side(-dir.Y,dir.X,0.);
            const double tier=(i+crown.FRand()*.65)/count;
            FVector fork=split+(leader-split)*tier;
            FVector knee=fork+dir*r*(.13+.13*crown.FRand())+side*(crown.FRand()-.5)*.65
                         +FVector(0,0,h*(.055+.05*crown.FRand()));
            FVector tip=knee+dir*r*(.14+.175*crown.FRand()-.11*tier)
                        +side*(crown.FRand()-.5)*.9+FVector(0,0,h*(.059+.065*crown.FRand()));
            twig(fork,knee,(.079-.03*tier)*scale);
            for(int k=0;k<3;k++){
                FVector spray=tip+side*((crown.FRand()-.5)*r*.53)+dir*((crown.FRand()-.5)*r*.35)
                             +FVector(0,0,(crown.FRand()-.39)*h*.175);
                double w=r*(.61+.38*crown.FRand());
                double az=t+(crown.FRand()-.5)*2.54;
                mesh(Leaves,Main,leaf,spray.X,spray.Y,spray.Z,w,w*.88,.22,
                          az*57.2957795,28.+crown.FRand()*29.,crown.FRand()*42.-21.);
            }
        }
        mesh(Leaves,Main,leaf,x,y,z+h*.752,r*.95,r*.92,.25,phase,41.,22.);
    }
    void road(const jd::Road& e) {
        if(e.elevated)return;
        // The unmarked service drive shares the flat city asphalt. Keep
        // boulevard poles and zebra crossings clear of the practice surface.
        if(jd::nodes()[e.b].y>=jd::driftGate.y)return;
        jd::Node a=jd::nodes()[e.a],b=jd::nodes()[e.b];
        const double len=std::hypot(b.x-a.x,b.y-a.y),dx=(b.x-a.x)/len,dy=(b.y-a.y)/len;
        if((a.y+b.y)*.5<-1400.){drawMountainRoad(e,len);return;}
        const bool lotA=e.a==jd::meet(0)||e.a==jd::meet(1)||e.a==jd::meet(2);
        const bool lotB=e.b==jd::meet(0)||e.b==jd::meet(1)||e.b==jd::meet(2);
        const double half=e.width*.5;
        auto lane=[&](Type type,uint32 rgb,double s,double cross,double z,double w,double d,double h) {
            strip(type,rgb,a.x+s*dx-cross*dy,a.y+s*dy+cross*dx,z,w,d,h,dx,dy);
        };
        // The city shares one underlying pavement through its intersections.
        const double start=lotA?25.:13.;
        const double end=len-(lotB?25.:13.);
        const double length=end-start;
        // The two detailed retail avenues, the overpass and the campus
        // promenade have hand-placed lights below. Keep the pass dark.
        const bool bespoke=(a.x==0. && b.x==0. && a.y>=-520. && b.y<=0.) ||
            (a.y==-220. && b.y==-220. && a.x==0.) ||
            (a.y==0. && b.y==0. && a.x==-120.) ||
            (a.x==340. && b.x==340. && a.y==-1100.) ||
            (a.x>=690. && b.x>690. && a.y==-905.);
        if(!bespoke && length>39.){
            const bool alley=e.width<8.;
            const int count=std::max(1,int(std::round(length/(alley?34.:31.)))-1);
            const bool wide=e.width>=18.;
            for(int j=0;j<count;j++){
                const double at=start+length*(j+1.)/(count+1.);
                for(double side:{-1.,1.}){
                    if(!wide && side!=((j+e.a)%2 ? 1.:-1.))continue;
                    const double base=side*(half+(alley?.58:1.05));
                    const double reach=alley?.61:wide?3.48:2.63;
                    const double tip=base-side*reach;
                    const double z=alley?3.55:wide?8.93:7.74;
                    const auto post=fixture({a.x+at*dx-base*dy,a.y+at*dy+base*dx,0.},z,alley?22.:42.);
                    lane(PropMain,Dark,at,base,.5*z,.134,.134,z);
                    lane(PropDetail,Metal,at,base,.38,.212,.212,.76);
                    lane(Main,Dark,at,(base+tip)*.5,z,.124,reach+.15,.105);
                    lane(Main,Roof,at,tip,z-.07,.458,alley?.51:1.21,.141);
                    const bool cool=a.x>120. && a.y< -970.;
                    lane(Main,alley?Warm:cool?IceLED:ShopLED,at,tip,z-(alley?.33:.17),
                         .321,alley?.321:.994,alley?.414:.061);
                    if(alley)lane(Main,Dark,at,tip,z-.564,.369,.369,.065);
                    lighting.add({a.x+at*dx-tip*dy,a.y+at*dy+tip*dx,z-(alley?.61:.32)},
                        alley?0xffb265:cool?0xe5f1ff:0xffddab,
                        alley?23.f:wide?312.f:236.f,alley?7.21f:wide?21.4f:17.7f,1.1f);
                    fixtureLight();
                }
            }
        }
        if (length<.1 || e.width<8) return;
        const auto marks=jd::roadMarkings(e.width,false);
        for (int sign:{-1,1}) {
            lane(Paint,White,(start+end)*.5,sign*marks.edge,.006,length,.135,.012);
            if (marks.lanesPerDirection>1) {
                lane(Paint,Yellow,(start+end)*.5,sign*.14,.006,length,.11,.012);
                for(int divider=1;divider<marks.lanesPerDirection;++divider)
                    for(double s=start+5;s<end-2;s+=10)
                        lane(Paint,White,s,sign*marks.divider(divider),.006,3.9,.15,.012);
            }
            const double s=sign==1 ? end:start;
            if ((sign==1 && lotB)||(sign==-1 && lotA)) continue;
            lane(Paint,White,s-sign*.18,sign*marks.edge*.5,.006,.38,marks.edge,.012);
            if (e.width>=10) {
                for(double t=-half+.64;t<half;t+=1.12)
                    lane(Paint,White,s+sign*2.4,t,.006,3.25,.5,.012);
                if(e.width<14 && ((e.a+sign)%3)==0) continue;
                // Street light, curved twin arm silhouette and flat luminaire.
                double p=s-sign*1.5;
                // This corner is lit by the pedestrian plaza. A separate
                // mast here would cross the tower silhouette at the turn.
                if(a.x==340. && b.x==340. && b.y== -905. && sign==1) continue;
                const double base=sign*(half+1.4);
                const auto post=fixture({a.x+p*dx-base*dy,a.y+p*dy+base*dx,0.},8.5,45.);
                lane(PropMain,Metal,p,sign*(half+1.4),4.25,.18,.18,8.5);
                lane(Main,Metal,p,sign*(half+.35),8.44,.14,2.2,.12);
                lane(Main,Dark,p,sign*(half-.95),8.37,.43,1.05,.17);
                lane(Main,ShopLED,p,sign*(half-.95),8.27,.385,.98,.084);
                lighting.street({a.x+p*dx-sign*(half-.95)*dy,a.y+p*dy+sign*(half-.95)*dx,8.04});
                fixtureLight();
                lane(Main,Dark,p,sign*(half+1.22),5.8,.28,.52,1.15);
                if(e.width>=14){
                    // Blank lane-direction board and white, geometric arrows.
                    lane(Detail,Metal,p,sign*(half-.49),6.55,.12,4.,.14);
                    lane(Detail,White,p,sign*(half-.78),6.46,.16,3.33,1.21);
                    lane(Detail,0x315a70,p-sign*.09,sign*(half-.78),6.46,.055,3.22,1.1);
                    for(int n=0;n<marks.lanesPerDirection;++n){
                        double cross=sign*(half-.78)+(n-(marks.lanesPerDirection-1)*.5)*.86;
                        lane(Detail,White,p-sign*.13,cross,6.46,.047,.07,.52);
                        lane(Detail,White,p-sign*.13,cross,6.68,.048,.26,.09);
                    }
                }
            }
        }
        if (e.width<14) lane(Paint,Yellow,(start+end)*.5,0,.006,length,.14,.012);
        if (length>55) {
            const double p=start+length*.65;
            const double x=a.x+p*dx-2.1*dy,y=a.y+p*dy+2.1*dx;
            if (x>-120 && x<210 && y>-375 && y<125) {
                // A flush iron rim, inset seam and separate lid. Break the
                // pattern at each lifting slot. Keep everything below paint.
                mesh(Tube,Detail,Roof,x,y,-.006,.793,.793,.024);
                mesh(Tube,Detail,Dark,x,y,.004,.732,.732,.009);
                mesh(Tube,Detail,Roof,x,y,.008,.695,.695,.009);
                for(int r=-4;r<=4;++r) {
                    const double lengthOfRib=2.*std::sqrt(.297*.297-r*r*.061*.061);
                    lane(Detail,Dark,p+r*.061,2.1,.014,.02,lengthOfRib,.005);
                }
                for(int side:{-1,1})
                    lane(Detail,Dark,p,2.1+side*.28,.017,.118,.036,.005);
            } else {
                lane(Paint,Roof,p,1.8,.002,5.6,1.6,.004);
                mesh(Tube,Paint,Dark,x,y,.008,.68,.68,.032);
            }
        }
    }
    void lot(int i) {
        const jd::Node p=jd::nodes()[jd::meet(i)];
        double z=jd::height(p.x,p.y);
        box(Skyline,Road,p.x,p.y,z-.035,44,50,.07);
        parkingCourt(i,p,z);
        for (int sign:{-1,1}) {
            for(int k=-10;k<=10;k+=4)
                box(Paint,White,p.x+14*sign,p.y+k,z+.006,5.6,.12,.012);
            box(Paint,White,p.x+16.8*sign,p.y,z+.006,.12,20,.012);
            for (int side:{-1,1}) {
                double x=p.x+18*sign,y=p.y+19*side;
                const auto post=fixture({x,y,z},5.33,46.);
                lighting.add({x-sign*.83,y-side*.83,z+4.87},0xffe2b7,248.f,33.f,1.24f);
                fixtureLight();
                box(Prop,Dark,x,y,z+2.6,.32,.32,5.2);
                if (i==0 || i==1) {
                    // Square aluminium lantern, recessed diffuser and service
                    // cover.
                    box(PropMain,Roof,x,y,.22,.52,.52,.44);
                    box(Detail,Metal,x,y,.465,.48,.48,.065);
                    box(Detail,Roof,x-sign*.166,y,1.28,.025,.24,.61);
                    box(Detail,Metal,x-sign*.182,y,1.51,.014,.056,.026);
                    box(Detail,Metal,x,y,4.89,.43,.43,.18);
                    box(Main,Dark,x,y,5.18,1.67,1.67,.17);
                    box(Main,Metal,x,y,5.28,1.59,1.59,.063);
                    box(Main,Roof,x,y,5.332,1.18,1.18,.06);
                    for (int k:{-1,1}) {
                        box(Detail,Warm,x+k*.66,y,5.085,.103,1.4,.037);
                        box(Detail,Warm,x,y+k*.66,5.085,1.21,.103,.037);
                    }
                    // Rubber wheel stops at the two occupied stalls.
                    const TGuardValue<int32> separate(activeFixture,INDEX_NONE);
                    const auto stop=jd::parkingStop(p,sign,side);
                    box(Main,Dark,stop.x,stop.y,stop.top-.5*jd::stopHeight,stop.width,stop.depth,jd::stopHeight);
                    for(int k:{-1,1})
                        box(Detail,Yellow,stop.x,stop.y+k*.535,.084,.224,.25,.093);
                    continue;
                }
                box(Main,Metal,x,y,z+5.17,1.7,1.7,.14);
                box(Main,Warm,x,y,z+5.08,1.57,1.57,.06);
                box(Main,Red,x,y,z+2,.48,.48,1.2);
                box(Main,White,x,y,z+2,.5,.5,.17);
            }
        }
    }
    void deck() {
        box(Solid,Metal,-68,0,6,74,22,.66);
        // A concrete soffit with continuous cable trays and sprinkler mains.
        fronts[Concrete].face({-68,0,5.66},{74,0,0},{0,-22,0},11.5,3.4);
        for(int x=-99;x<=-35;x+=8) {
            box(Main,Roof,x,0,5.475,.41,21.84,.39);
            box(Detail,Metal,x,0,5.265,.49,21.84,.054);
        }
        for (int sign:{-1,1}) {
            box(Main,Stone,-68,10.85*sign,6.63,74,.3,1.1);
            box(Main,Dark,-68,10.88*sign,7.212,74.11,.38,.09);
            box(Main,Metal,-68,sign*7.98,5.39,73.61,.61,.56);
            mesh(Tube,Main,Red,-68,sign*5.63,5.005,.105,.105,73.58,0,90);
            box(Main,Dark,-68,sign*3.,5.138,73.55,.19,.124);
            // Return panels at both portals, viewed from the parking court.
            const double portal=-68.+37.*sign;
            fronts[Concrete].face({portal+.01*sign,0.,6.},{0.,-22.*sign,0.},{0,0,-.66},3.4,.103);
            box(Main,Dark,portal,0,5.698,.117,22.06,.09);
            box(Main,Metal,portal,0,6.322,.095,22.06,.07);
            for(int i=-4;i<=4;++i)
                box(Detail,Roof,portal+.015*sign,i*2.26,6.,.042,.024,.58);
            for(int x=-99;x<=-35;x+=8) {
                box(Solid,Walk,x,8*sign,2.85,.8,.8,5.7);
                box(Main,Metal,x,8*sign,5.03,1.09,1.11,.32);
                box(Main,Dark,x,8*sign,.77,.841,.841,1.56);
                for(double h:{1.08,1.34})
                    box(Detail,Yellow,x,8*sign,h,.856,.856,.09);
                for(int k:{-1,1}) {
                    fronts[Concrete].face({x+.408*k,8.*sign,3.22},{0,-.8*k,0},{0,0,-3.34},.125,.522);
                    fronts[Concrete].face({double(x),8.*sign+.408*k,3.22},{.8*k,0,0},{0,0,-3.34},.125,.522);
                }
                box(Detail,Metal,x,5.63*sign,5.103,.058,.18,.33);
                box(Detail,Metal,x,3*sign,5.217,.06,.07,.14);
                box(Main,Metal,x,3*sign,5.05,3.62,.22,.075);
                box(Detail,Warm,x,3*sign,4.995,3.5,.155,.056);
                if(sign>0)lighting.add({double(x),0.,4.75},0xe0f0ff,82.f,9.2f);
            }
        }
    }
    #include "Courtyards.inl"
    void historic(double x,double y,double w,double d) {
        const double h=3.25;
        double south=y+d*.5;
        auto brickFace=[&](FVector centre,FVector span,double height){
            fronts[Masonry].face(centre,span,{0.,0.,-height},span.Size()/3.06,height/2.86);
        };
        // South gate with paired piers, recessed screen and freestanding side walls.
        box(Solid,Brick,x,y-d*.5,h*.42,w,.5,h*.84);
        box(Main,Roof,x,y-d*.5,h*.84,w+.46,.83,.22);
        for(int sign:{-1,1})
            brickFace({x,y-d*.5+sign*.258,h*.42},{sign*w,0.,0.},h*.84);
        for (int sign:{-1,1}) {
            double wall=x+sign*w*.5;
            box(Solid,Brick,wall,y,1.36,.46,d,2.72);
            brickFace({wall+sign*.238,y,1.36},{0.,-sign*d,0.},2.72);
            brickFace({wall-sign*.238,y,1.36},{0.,sign*d,0.},2.72);
            box(Main,Roof,wall,y,2.77,.82,d+.39,.21);
            box(Solid,Brick,x+sign*(w*.25+1.5),south,1.39,w*.5-3.,.56,2.78);
            brickFace({x+sign*(w*.25+1.5),south+.288,1.39},{w*.5-3.,0.,0.},2.78);
            brickFace({x+sign*(w*.25+1.5),south-.288,1.39},{3.-w*.5,0.,0.},2.78);
            box(Main,Roof,x+sign*(w*.25+1.5),south,2.83,w*.5-3.,.86,.22);
            box(Solid,Red,x+sign*3.08,south,1.8,.52,.52,3.6);
            box(Solid,Stone,x+sign*3.08,south+.48,.42,.74,.69,.84);
            box(Main,Wood,x,south+sign*.66,3.77,8,1.57,.25,0,0,sign*23.);
            historicRoof({x,south+sign*.66,3.77},8.,1.57,.25,0.,sign*23.);
            box(Detail,Yellow,x+sign*3.08,south,2.72,.54,.54,.13);
            mesh(Ball,Detail,AmberGate,x+sign*2.52,south+.16,2.95,.38,.38,.49);
            lighting.add({x+sign*2.52,south+.47,2.72},0xff8b44,11.f,4.99f,.63f);
            mesh(Tube,Detail,Metal,x+sign*2.52,south+.16,3.21,.135,.135,.067);
            mesh(Tube,Detail,Red,x+sign*2.52,south+.16,2.602,.061,.061,.218);
        }
        box(Solid,Brick,x+1.4,south-9,1.45,6.4,.53,2.9);
        box(Main,Roof,x+1.4,south-9,2.98,6.76,.84,.22);
        for(int sign:{-1,1})
            brickFace({x+1.4,south-9+sign*.273,1.45},{sign*6.4,0.,0.},2.9);
        auto house=[&](double cx,double cy,double span,double depth,double angle) {
            const bool rotated=angle!=0;
            const FVector centre(cx,cy,h*.5),along=rotated?FVector(0.,1.,0.):FVector(1.,0.,0.);
            const FVector side=rotated?FVector(-1.,0.,0.):FVector(0.,1.,0.);
            box(Solid,Brick,cx,cy,h*.5,span,depth,h,angle);
            for(int s:{-1,1}) {
                brickFace(centre+side*(s*(depth*.5+.009)),along*(s*span),h);
                brickFace(centre+along*(s*(span*.5+.009)),side*(-s*depth),h);
                const double offset=depth*.25*s;
                const FVector roof=centre+side*offset+FVector(0.,0.,h*.5+depth*.082);
                const double panelDepth=depth*.59+.82;
                box(Main,Roof,roof.X,roof.Y,roof.Z,span+1.4,panelDepth,.3,angle,0,s*19.);
                historicRoof(roof,span+1.4,panelDepth,.3,angle,s*19.);
            }
            box(Main,Dark,cx,cy,h+depth*.171,span+1.3,.43,.45,angle);
            int n=std::max(2,int(span/3.2));
            for (int i=0;i<n;i++) {
                double a=(i+.5)*span/n-span*.5;
                double b=depth*.5*((cx>x && rotated) ? -1:1);
                box(Detail,Wood,cx+(rotated ? -b:a),cy+(rotated ? a:b),1.68,2.27,.15,1.9,angle);
                const bool occupied=int(std::abs(cx+cy)+i*7)%5<3;
                box(Detail,occupied?PaperPane:Glass,cx+(rotated ? -b:a),cy+(rotated ? a:b),1.68,2.02,.17,1.61,angle);
                box(Detail,Wood,cx+(rotated ? -b:a),cy+(rotated ? a:b),1.68,.1,.19,1.61,angle);
                for(double z:{1.29,2.11})
                    box(Detail,Wood,cx+(rotated ? -b:a),cy+(rotated ? a:b),z,2.06,.191,.044,angle);
            }
        };
        house(x,y-d*.5+7.,w-6.,10.,0);
        for(int sign:{-1,1}) house(x+sign*(w*.5-6),y+2,d-32.,8.,90.);
        courtyardGardens(x,y,w,d,house);
        tree(x+w*.24,y,1.3);
        tree(x-w*.23,south-4,1.1);
        box(Main,Trunk,x-w*.5+1,south,3.25,.23,.23,6.5);
        for (int i:{0,1,2})
            box(Detail,Dark,x,south+i*.33,6.35,w,.046,.046);
    }
    void shop(double x,double y,double w,double d,double top,bool avenue) {
        const uint32 wall=Render[pick(5)];
        const uint32 frame=pick(3)==0 ? Stone:Dark;
        const bool large=top>42;
        const bool detailed=std::abs(x)<380. && y>-730. && y<230.;
        FRandomStream design(int32(1049*x+221*y));
        const Finish skin=Finish(Concrete+design.RandRange(0,2));
        // Podium, set-back upper storeys, parapet and lift overrun.
        box(Solid,Glass,x,y,2.48,w-.9,d-.9,4.96);
        box(Main,wall,x,y,5.13,w+.6,d+.6,.64);
        box(Solid,large ? Glass:wall,x,y,(4.9+top)*.5,w-1.6,d-1.6,top-4.9);
        box(Main,frame,x,y,top,w-.85,d-.85,.64);
        box(Main,Metal,x+w*.11,y-d*.15,top+1.32,w*.4,d*.26,2.6);
        // Recessed roof deck, parapet, maintenance strips and plant banks.
        // Keep the roof visible when near-detail instances are culled.
        fronts[Concrete].face(FVector(x,y,top+.35),FVector(w-1.,0,0),FVector(0,d-1.,0),w/11.,d/11.);
        if(detailed || large) {
            for(int sign:{-1,1}){
                box(Main,Metal,x+sign*(w*.5-.69),y,top+.65,.24,d-1.,.68);
                box(Main,Metal,x,y+sign*(d*.5-.69),top+.65,w-1.,.24,.68);
                box(Main,Dark,x+sign*w*.2,y+d*.18,top+.56,w*.26,d*.13,.39);
                for(int j=-1;j<=1;j++){
                    double u=x+sign*w*.2+j*w*.079;
                    box(Main,Metal,u,y+d*.18,top+1.08,w*.071,d*.11,.87);
                    box(Main,Roof,u,y+d*.18,top+1.54,w*.064,d*.093,.075);
                }
            }
        }
        // Ribbon glazing, masonry spandrels and gridded vertical mullions.
        for(double z=7.2;z<top-1.2;z+=3.9) {
            box(large ? Main:Detail,large ? Metal:Glass,x,y,z,w-1.23,d-1.23,large ? .59:2.36);
        }
        auto facade=[&](double cx,double cy,double yaw,double span) {
            const double dx=std::cos(yaw), dy=std::sin(yaw);
            // Dress only the elevations facing the plaza, the first two
            // intersections and the turn east towards the wider avenue.
            const bool street=detailed && avenue && (std::abs(dx)>.5 ?
                ((std::abs(cy)<41. && std::abs(cx)<118.) ||
                 (std::abs(cy+114.)<24. && std::abs(cx)<94.) ||
                 (std::abs(cy+220.)<24. && cx>-95. && cx<220.)) :
                ((std::abs(cx)<24. && cy>-335. && cy<104.) ||
                 (std::abs(cx-158.)<26. && cy>-338. && cy< -120.)));
            auto pos=[&](double a,double b,double z) {
                return FVector(cx+dx*a-dy*b,cy+dy*a+dx*b,z);
            };
            auto part=[&](Type type,uint32 colour,double a,double b,double z,double width,double depth,double h) {
                box(type,colour,cx+dx*a-dy*b,cy+dy*a+dx*b,z,width,depth,h,yaw*57.295779513);
            };
            int n=std::max(2,int(span/4.));
            if(!detailed){
                // Preserve upper glazing beyond the instance cull range.
                // One strip per floor shares the existing city mesh section.
                auto band=[&](Finish finish,double offset,double z,double ht,int row){
                    fronts[finish].face(FVector(cx-dy*offset,cy+dx*offset,z),
                        FVector(dx*(span-1.23),dy*(span-1.23),0.),FVector(0.,0.,-ht),
                        std::max(1.,std::round(span/18.)),.119,0.,.003+row*.125);
                };
                band(Shopfront,-.388,1.91,3.61,design.RandRange(0,7));
                band(Fascia,-.38,4.11,.84,design.RandRange(0,7));
                const bool backdrop=(x>340. && y< -1250.) || (x>495. && y< -1100.);
                if(backdrop) {
                    fronts[Concrete].face({cx+dy*.56,cy-dx*.56,(top+5.46)*.5},
                        FVector(dx,dy,0.)*(span-1.16),{0.,0.,5.46-top},
                        span/6.4,(top-5.46)/6.4);
                }
                for(double z=7.2;z<top-(large ? 3.22:1.2);z+=3.9)
                    band(Reflect,backdrop ? -.519:(large ? -.695:-.567),
                        large ? z+1.79:z,backdrop ? 1.53:(large ? 2.86:2.36),design.RandRange(0,7));
            }
            if(detailed) {
                // Dimensions are measured from the property facade. Each panel
                // has its own glazing UVs, shop name, reveals and mullions.
                auto panel=[&](Finish surface,double a,double b,double z,double width,double ht,
                               int row=0,double left=0.,double uspan=1.) {
                    const bool atlas=surface==Fascia||surface==Shopfront||surface==Reflect;
                    const double tile=surface==Masonry ? 3.1:6.4;
                    fronts[surface].face(FVector(cx+dx*a-dy*b,cy+dy*a+dx*b,z),
                        FVector(dx*width,dy*width,0.),FVector(0.,0.,-ht),
                        atlas ? uspan:width/tile,atlas ? .1215:ht/tile,
                        atlas ? left:0.,atlas ? row*.125+.00175:0.);
                };
                const int bays=std::max(2,int(span/13.));
                const double bw=span/bays;
                int finish=design.RandRange(0,7);
                // Tables and paired timber chairs fit inside a 2.2 m
                // frontage strip. The entrance axis stays unobstructed.
                auto seating=[&](double at,double depth) {
                    auto pedestal=[&](double z,double diameter,double ht,uint32 colour) {
                        const auto c=pos(at,depth,z);
                        mesh(Tube,Main,colour,c.X,c.Y,z,diameter,diameter,ht);
                    };
                    pedestal(.123,.416,.068,Dark);
                    pedestal(.486,.065,.712,Dark);
                    pedestal(.804,.73,.047,Wood);
                    for(int k:{-1,1}) {
                        double seat=at+k*.63;
                        part(Main,Wood,seat,depth,.526,.418,.432,.05);
                        for(int side:{-1,1}){
                            part(Detail,Dark,seat-k*.16,depth+.17*side,.308,.028,.031,.434);
                            part(Detail,Dark,seat+k*.19,depth+.17*side,.519,.031,.031,.86);
                        }
                        for(double z:{.815,.921})
                            part(Main,Wood,seat+k*.19,depth,z,.045,.438,.089);
                    }
                };
                for(int j=0;j<bays;j++){
                    int id=(finish+j*3+(x>0.?3:0))%8;
                    double a=(j+.5)*bw-span*.5;
                    panel(Shopfront,a,-.355,1.85,bw-.15,3.52,id);
                    // Doors sit 56 cm forward of the main shop collision.
                    // Match the double leaf only, leaving each reveal intact.
                    part(GlassProxy,Glass,a,.071,1.65,2.51,.074,3.01);
                    part(Detail,Dark,a,-.195,3.98,bw-.08,.44,.99);
                    panel(Fascia,a,.048,3.98,bw-.21,.925,id);
                    part(Detail,Metal,a,-.29,.137,bw-.11,.28,.27);
                    for(int k=1;k<=8;k++){
                        if(street && k==4) continue;
                        double post=a+bw*(k*.125-.5);
                        part(Detail,Dark,post,-.306,1.78,.078,.128,3.52);
                        part(Detail,Metal,post+.025,-.225,1.78,.025,.035,3.52);
                    }
                    part(SolidDetail,frame,a-bw*.5,.03,2.35,.37,.69,4.7);
                    panel(skin,a-bw*.5,.39,2.36,.37,4.63);
                    part(Detail,Dark,a,-.243,2.92,bw-.02,.17,.074);
                    for(int side:{-1,1}){
                        panel(Shopfront,a+side*.66,.108,1.65,1.19,3.01,id,
                              .5+(side-1)*.056,.112);
                        part(Detail,Metal,a+side*.16,.15,1.35,.045,.143,1.05);
                    }
                    part(Detail,Warm,a,.39,4.46,bw-.72,.27,.044);
                    if(avenue){
                        constexpr uint32 shades[]={0xffc17d,0xebf5ff,0xffc997,0xf9c998,
                                                  0xffda98,0xffd3a2,0xffaa75,0xffc689};
                        lighting.add(pos(a,1.31,2.92),shades[id],street?42.f:29.f,7.65f,.68f);
                    }
                    if(street){
                        // Give each door its own returns, transom, bottom
                        // rail and threshold instead of a paper-thin overlay.
                        part(Main,Dark,a,-.111,3.301,2.78,.61,.43);
                        part(Detail,Metal,a,.188,3.085,2.77,.093,.059);
                        part(Detail,Dark,a,.131,1.621,.14,.08,2.94);
                        for(int side:{-1,1}){
                            part(Main,Dark,a+side*1.33,-.123,1.63,.154,.618,3.08);
                            part(Detail,Metal,a+side*1.294,.188,1.63,.043,.039,3.06);
                            part(Detail,Dark,a+side*.665,.126,.231,1.211,.077,.185);
                            part(Detail,Metal,a+side*.665,.123,1.056,1.182,.043,.037);
                        }
                        part(Detail,Stone,a,.229,.111,2.75,.356,.047);
                        part(Detail,Roof,a,.845,.098,2.54,.875,.021);
                        // Underside framing and a separate drip edge catch
                        // the low sun even when the storefront is in shade.
                        part(Main,Dark,a,2.241,4.541,bw-.015,.124,.16);
                        part(Detail,Metal,a,2.313,4.495,bw-.015,.035,.031);
                        for(int k=-1;k<=1;++k)
                            part(Detail,frame,a+k*bw/3.,1.12,4.523,.077,2.15,.158);
                        if(id==0 || id==3 || id==7) {
                            // Pitch the fabric awning down towards the street.
                            const auto roof=pos(a,1.007,3.31);
                            const uint32 fabric=id==0 ? Foliage[2]:id==3 ? Roof:Red;
                            box(Main,fabric,roof.X,roof.Y,roof.Z,bw-.92,2.45,.066,yaw*57.295779513,0.,8.);
                            part(Main,fabric,a,2.21,3.058,bw-.92,.066,.207);
                            part(Detail,Stone,a,2.247,2.987,bw-.98,.016,.024);
                            for(int side:{-1,1}) {
                                part(Detail,Dark,a+side*(bw*.5-.56),.966,3.096,.045,2.48,.068);
                                seating(a+side*(bw*.5-1.82),1.24+.17*side);
                            }
                        }
                        if((j+finish)%2==0) {
                            // Two-sided projecting sign hung from the soffit.
                            const double stem=a-bw*.5+.74;
                            const double length=1.525;
                            for(int side:{-1,1}) {
                                part(Detail,Dark,stem,1.39+side*.54,4.35,.043,.043,.5);
                                fronts[Fascia].face(pos(stem+side*.085,1.39,3.823),
                                    FVector(dy*side*length,-dx*side*length,0),FVector(0,0,-.56),
                                    .36,.12,.32,id*.125+.0025);
                            }
                            part(Main,Dark,stem,1.39,3.823,.146,length+.089,.644);
                        }
                        if((id%3)==1 || id==5) {
                            // Freestanding trough under the display window.
                            const double planter=a+bw*.27;
                            part(SolidMain,Roof,planter,1.17,.36,2.32,.72,.53);
                            part(Detail,Metal,planter,1.17,.632,2.39,.79,.053);
                            part(Detail,Dark,planter,1.17,.662,2.29,.68,.042);
                            panel(Concrete,planter,1.545,.376,2.29,.449);
                            for(int k=0;k<11;++k) {
                                double theta=k*2.4+id;
                                auto clump=pos(planter+.194*(k-5),1.16+.14*std::cos(theta),.839+.065*std::sin(theta));
                                leafSpray(clump,FVector(-dy,dx,0),.725,.661+.105*std::cos(theta));
                                mesh(Leaves,Detail,Foliage[k%3],clump.X,clump.Y,clump.Z+.077,
                                    .774,.691,.06,theta*57.29578,21.,31.);
                            }
                        }
                        // A few deep piers articulate the upper floors. Each
                        // screen is tied back to a masonry jamb at both ends.
                        if(j>0 && (j+finish)%3==1){
                            const double mid=a-.5*bw;
                            const double high=top-5.36;
                            part(Main,frame,mid,-.157,5.40+high*.5,2.08,.987,high);
                            panel(skin,mid,.355,5.40+high*.5,2.025,high);
                            for(int k=-3;k<=3;++k)
                                part(Main,skin==Masonry ? Metal:Wood,mid+k*.227,.453,5.40+high*.5,
                                    .067,.225,high);
                        }
                    } else if((id%3)==0){
                        part(Detail,Wood,a,1.08,3.37,bw-1.18,2.42,.128);
                        part(Detail,Dark,a,2.26,3.24,bw-1.12,.091,.29);
                    }
                }
                panel(skin,0,-.671,(top+5.43)*.5,span-1.22,top-5.43);
                panel(skin,0,.323,5.14,span+.58,.59);
                for(double z=7.2;z<top-1.2;z+=3.9) {
                    if (street) {
                        part(Main,frame,0,-.306,z+1.27,span-.52,.808,.125);
                        part(Detail,Metal,0,.097,z+1.32,span-.52,.073,.052);
                        part(Detail,Dark,0,-.421,z+.739,span-.83,.146,.055);
                    }
                    for(int j=0;j<bays;j++){
                        double a=(j+.5)*bw-span*.5;
                        panel(Reflect,a,-.585,z,bw,2.36,design.RandRange(0,7));
                        part(Detail,frame,a,-.424,z-1.21,bw,.52,.115);
                        part(Detail,Metal,a,-.419,z+1.21,bw,.51,.076);
                        for(int k=0;k<7;k++) {
                            part(Detail,frame,a+(k/7.-.5)*bw,-.465,z,.065,.235,2.41);
                        }
                    }
                }
                if(!avenue){
                    part(Main,frame,0,.8,4.71,span,2.88,.26);
                    part(Detail,White,0,2.24,4.73,span-.5,.1,.085);
                }
            }
            for(int j=0;j<n;j++) {
                double offset=(j+.5)*span/n-span*.5;
                if (!street) part(Detail,frame,offset,-.4,2.44,.17,.36,4.86);
                if (j%2==0) {
                    if (!street) part(SolidDetail,wall,offset,.11,2.44,.51,.72,4.88);
                    part(Detail,frame,offset,-.57,top*.5+2.55,large ? .23:.47,.43,top-5.1);
                }
                // Preserve the original site RNG sequence as adjacent plots
                // and traffic obstacles share that layout.
                if (!detailed && j%3==1) (void)pick(3);
            }
            if(avenue) {
                // Individual shopfronts, recessed double doors and a perforated
                // spandrel, all set beyond the footpath.
                if(!detailed)for(int j=1;j<n;j+=4) {
                    double a=(j+.5)*span/n-span*.5;
                    part(SolidDetail,Dark,a,-.087,1.7,2.78,.16,3.42);
                    for(int s:{-1,1}){
                        part(Detail,Glass,a+s*.66,.006,1.64,1.19,.12,3.12);
                        part(Detail,Stone,a+s*.12,.11,1.26,.053,.12,.82);
                    }
                    part(Detail,Stone,a,.046,3.29,2.73,.1,.16);
                    part(Detail,Warm,a,.16,3.26,1.92,.07,.048);
                    lighting.add(pos(a,1.08,3.01),0xffd7a1,26.f,6.64f,.58f);
                }
                for(int j=0;j<n*2;j++) {
                    double a=(j+.5)*span/(n*2)-span*.5;
                    if (j%11<3)
                        part(Detail,frame,a,.23,top*.5+2.65,.155,.57,top-5.3);
                }

                part(Main,frame,0,.8,4.71,span,2.88,.26);
                part(Detail,White,0,2.24,4.73,span-.5,.1,.085);
            }
        };
        facade(x,y+d*.5,0,w); facade(x,y-d*.5,UE_DOUBLE_PI,w);
        facade(x-w*.5,y,UE_DOUBLE_PI*.5,d); facade(x+w*.5,y,-UE_DOUBLE_PI*.5,d);
    }
    // Raised architectural lettering built from strokes and smooth loops.
    // Character widths and stroke weights are in units of the cap height.
    void lettering(double x,double y,double z,double h,bool campus) {
        const uint32 ink=campus ? CampusLogo:NeonWhite;
        auto segment=[&](double x0,double y0,double x1,double y1){
            const double angle=std::atan2(y1-y0,x1-x0)*57.295779513;
            box(Main,ink,x+h*.5*(x0+x1),y,z+h*.5*(y0+y1),
                h*(std::hypot(x1-x0,y1-y0)+.061),.185,h*.128,0,angle);
        };
        auto arc=[&](double u,double v,double a,double b,double from,double to){
            for(int j=0;j<20;++j){
                double lo=from+(to-from)*j/20.,hi=from+(to-from)*(j+1)/20.;
                segment(u+a*std::cos(lo),v+b*std::sin(lo),u+a*std::cos(hi),v+b*std::sin(hi));
            }
        };
        if(campus){
            segment(0.,0.,.337,.966);
            segment(.337,.966,.674,0.);
            segment(.119,.322,.556,.322);
            segment(.893,0.,.893,1.);
            segment(1.194,0.,1.194,.681);
            segment(1.194,.895,1.194,.977);
            for(double u:{1.768,3.41}) {
                segment(u-.306,0.,u-.306,1.);
                arc(u,.33,.303,.321,0.,2.*UE_DOUBLE_PI);
                arc(u+.819,.33,.303,.321,0.,2.*UE_DOUBLE_PI);
                segment(u+1.122,0.,u+1.122,.66);
            }
        } else {
            arc(.39,.723,.347,.25,.29,1.5*UE_DOUBLE_PI);
            arc(.39,.255,.347,.226,UE_DOUBLE_PI+.28,2.5*UE_DOUBLE_PI);
            for(double u:{1.376,3.386}) arc(u,.5,.373,.465,0.,2.*UE_DOUBLE_PI);
            for(double u:{2.018,2.749}) segment(u,0.,u,1.);
            segment(2.018,.5,2.749,.5);
        }
    }
    void towers() {
        for(const auto& t:jd_wangjing::Towers){
            // The opaque glazing lies just outside this two-storey core.
            mesh(Tube,Solid,Glass,t.x,t.y,3.86,1.91*t.major,1.84*t.minor,7.72,t.angle);
            mesh(Tube,Main,Roof,t.x+t.drift,t.y-3.,t.height+.412,
                .422*t.major,.509*t.minor,.85,t.angle);
            mesh(Tube,Main,Metal,t.x+t.drift,t.y-3.,t.height+2.,.17,.17,2.57);
            mesh(Ball,Main,SignalRed,t.x+t.drift,t.y-3.,t.height+3.4,.39,.39,.39);
            for(int k:{-1,1}) {
                box(Main,Metal,t.x+t.drift+2.2*k,t.y-3.,t.height+1.38,3.51,4.2,1.18,t.angle);
                box(Detail,Dark,t.x+t.drift+2.2*k,t.y-3.,t.height+2.02,3.3,4.1,.134,t.angle);
            }
        }
        box(Solid,Roof,238.,-1133.,1.58,14.8,1.07,3.16);
        lettering(233.75,-1132.34,.504,2.18,false);
        for(int k=0;k<3;++k)
            box(Main,Stone,239.,-1132.+k*.44,.341-.112*k,20.5+k*.93,1.68,.727-.225*k);
        // Mark the public entries with projecting canopies, glazed airlocks
        // and stainless steel props. Door leaves are static.
        for(const auto& p:{FVector(205.,-1130.41,0),FVector(286.,-1129.21,0)}){
            box(Main,Dark,p.X,p.Y,4.32,12.6,5.5,.37);
            box(Detail,Warm,p.X,p.Y+2.61,4.115,12.4,.092,.053);
            lighting.add({p.X,p.Y+2.29,3.81},0xffdcb4,67.f,9.f);
            box(Solid,Glass,p.X,p.Y-1.39,2.11,8.05,3.1,4.22);
            for(int k=-3;k<=3;++k)box(Main,Metal,p.X+k*1.307,p.Y+.212,2.11,.105,.134,4.22);
            for(int s:{-1,1}) mesh(Tube,SolidMain,Metal,p.X+s*5.6,p.Y+1.94,2.11,.196,.196,4.22);
        }
        for(double x:{184.,220.,257.,317.}){
            flowerbed(x,-1129.54,10.22,2.31,1);
            tree(x+1.57,-1129.5,.80);
        }
    }
    void techPark() {
        int row=0;
        for(const auto& c:jd_wangjing::Campus) {
            // Double-height visitor vestibule below the full-height lobby.
            const double entrance=c.y+c.d*.61;
            box(Solid,Glass,c.x,c.y,4.13,c.w*1.12,c.d*1.05,8.26);
            for(int sx:{-1,1}) for(int sy:{-1,1})
                box(Solid,Glass,c.x+sx*c.w*.553,c.y+sy*c.d*.569,4.13,c.w*.54,c.d*.41,8.26);
            box(SolidMain,Dark,c.x,entrance,17.98,10.53,2.8,35.96);
            for(int j=0;j<8;++j)
                fronts[Reflect].face({c.x,entrance+1.424,2.26+j*4.48},{10.48,0,0},
                    {0,0,-4.467},.61,.121,0.,.002+.125*((row+j)%8));
            for(int k=-4;k<=4;k++)
                box(Main,White,c.x+1.31*k,entrance+1.53,18.02,.098,.218,35.94);
            box(Main,Stone,c.x,entrance+2.03,6.02,11.94,5.79,.47);
            box(Detail,Warm,c.x,entrance+4.75,5.742,11.64,.138,.102);
            lighting.add({c.x,entrance+4.62,5.47},0xffdfb9,112.f,12.8f);
            // Full-height metal jambs, revolving-door cylinders and landing.
            box(Main,Stone,c.x,entrance+3.385,.211,12.82,5.145,.295);
            for(int s:{-1,1}){
                mesh(Tube,SolidMain,Glass,c.x+2.46*s,entrance+2.55,1.992,2.933,2.933,3.37);
                mesh(Tube,Main,Metal,c.x+2.46*s,entrance+2.55,3.737,3.118,3.118,.19);
                box(Main,Metal,c.x+5.211*s,entrance+1.656,18.067,.317,.31,36.03);
            }
            // A rooflight spans the lobby, flanked by screened plant rooms.
            box(Main,Glass,c.x,c.y,37.27,15.4,14.6,.81);
            for(int j=-5;j<=5;++j)box(Main,Metal,c.x+1.55*j,c.y,37.74,.159,14.7,.166);
            for(int s:{-1,1}) {
                box(Main,Roof,c.x+s*13.4,c.y,37.63,6.56,9.81,1.54);
                box(Main,Metal,c.x+s*13.4,c.y,38.44,6.68,9.94,.16);
                mesh(Tube,SolidMain,Metal,c.x+5.4*s,entrance+4.13,2.91,.193,.193,5.82);
            }
            row+=2;
        }
        // Two inhabited links span the open pedestrian courts, below the
        // parapets. Keep a clear view under the trusses to the next atrium.
        auto bridge=[&](double x,double y,double span,bool north) {
            FVector u=north ? FVector(0,1,0):FVector(1,0,0);
            FVector v(-u.Y,u.X,0.);
            const double yaw=north ? 90.:0.;
            box(Main,Glass,x,y,17.94,span,5.26,4.12,yaw);
            for(int side:{-1,1}){
                box(Main,White,x,y,17.94+side*2.1,span,5.78,.38,yaw);
                auto centre=FVector(x,y,17.94)+v*(side*2.667);
                fronts[Reflect].face(centre,u*(span*side),{0,0,-3.84},2.,.12,0.,.002);
                for(double i=-.5*span;i<.5*span;i+=1.77){
                    auto post=centre+u*i+v*(side*.09);
                    box(Main,Metal,post.X,post.Y,17.94,.144,.18,3.96,yaw);
                }
            }
        };
        bridge(414.,-1145.,33.,false);
        bridge(397.,-1185.,32.,true);
        // Original plain lettering on the visitor centre roof.
        box(Main,Dark,382.,-1142.3,36.74,21.01,.33,.56);
        lettering(372.97,-1142.02,37.06,4.,true);
        for(double x:{367.,397.,429.,465.}){
            flowerbed(x,-1130.38,11.19,2.64,1);
            tree(x-1.54,-1130.26,.76);
        }
    }
    Elevation guide;
    void signPanel(FVector c,FVector u,double w,double h,int x,int y,int pw,int ph) {
        guide.face(c,u*w,FVector(0.,0.,-h),(pw-6.)/2048.,(ph-6.)/2048.,
                   (x+3.)/2048.,(y+3.)/2048.);
    }
    void signMaterial(AActor* owner) {
        auto* m=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDWangjing.M_JDWangjing"));
        if (!m) return;
        auto* signs=NewObject<UProceduralMeshComponent>(owner);
        signs->SetupAttachment(owner->GetRootComponent());
        signs->SetMobility(EComponentMobility::Static);
        signs->SetCanEverAffectNavigation(false);
        signs->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        signs->SetGenerateOverlapEvents(false);
        signs->SetCastShadow(false);
        signs->CreateMeshSection(0,guide.vertices,guide.tris,guide.normals,guide.uv,{},guide.tangents,false);
        signs->SetMaterial(0,m);
        owner->AddInstanceComponent(signs);
        signs->RegisterComponent();
    }
    void station(double x,double y,int side) {
        lighting.add({x+side*.56,y,2.74},0xffdea8,27.f,6.94f,.67f);
        // The timetable faces the arriving driver, the map and transfer
        // guide face the kerb. Two shelters serve opposite directions.
        box(Main,Dark,x,y,3.11,2.774,8.63,.181);
        box(Detail,Metal,x,y,3.23,2.61,8.46,.09);
        box(Main,Dark,x+side*1.31,y,2.902,.16,8.37,.534);
        for(int j=-1;j<=1;++j){
            box(SolidMain,Metal,x-side*.92,y+j*3.637,1.569,.137,.157,3.053);
            box(Detail,Warm,x+side*.673,y+j*2.634,2.992,.117,2.19,.041);
        }
        // Recessed fascia and poster cases, with a return at the street end.
        signPanel({x+side*1.404,y,2.904},{0.,double(-side),0.},4.064,.48,0,side>0 ? 0:256,2048,256);
        for(int j:{-1,1}) {
            box(SolidMain,Dark,x-side*.926,y+j*2.74,1.508,.186,1.72,2.144);
            signPanel({x-side*.809,y+j*2.74,1.508},{0.,double(-side),0.},1.57,2.005,
                      j>0 ? 0:800,512,800,1024);
        }
        box(SolidMain,Dark,x,y+3.666,1.5,1.699,.181,2.17);
        signPanel({x,y+3.778,1.5},{1,0,0},1.557,1.996,800,512,800,1024);
        for(int j=-2;j<=2;++j)
            box(Main,Wood,x+side*(j*.096-.45),y,.574,.086,3.57,.057);
        for(int s:{-1,1})box(Detail,Dark,x-side*.45,y+1.426*s,.34,.465,.083,.515);
        mesh(Tube,PropMain,Metal,x+side*.947,y-5.471,1.582,.11,.11,3.024);
        box(PropMain,Dark,x+side*.947,y-5.471,2.086,.951,.215,2.183);
        signPanel({x+side*.947,y-5.352,2.086},{1,0,0},.895,2.048,1600,512,448,1024);
    }
    void flowerbed(double x,double y,double length,double depth,int side) {
        // Paving, coping, timber seat, earth, irregular evergreen shrubs and
        // intermittent higher clumps. Independent noise leaves traffic fixed.
        FRandomStream rng(int32(x*2147.-y*117.));
        box(SolidMain,Stone,x,y,.272,length,depth,.396);
        box(Main,Roof,x,y,.469,length-.38,depth-.382,.124);
        box(Main,Wood,x,y+side*(depth*.5-.079),.487,length-.226,.372,.093);
        for(double s=-.5*length+.62;s<.5*length-.36;s+=.39+.28*rng.FRand()){
            double h=.771+.19*std::sin((x+s)*1.5)+.221*rng.FRand();
            for(int j:{-1,1}){
                double u=x+s+.224*rng.FRand();
                double v=y+j*(depth*.5-.57)+.13*std::sin(s);
                double t=j*1.57+rng.FRand()-.5;
                leafSpray({u,v,h},{std::cos(t),std::sin(t),0.},1.26,1.03);
                mesh(Leaves,Main,Foliage[rng.RandRange(0,2)],u,v,h+.076,
                     1.44,1.275,.1,rng.FRand()*180.,31.+rng.FRand()*23.,15.);
            }
        }
        for(double u=x-length*.5+1.74;u<x+length*.5-1.;u+=3.51)
            box(Detail,Warm,u,y+side*(depth*.5+.019),.229,.58,.047,.044);
    }
    void garden(double left,double right,double north,double south) {
        const bool west=right<340.;
        const int sign=west ? 1:-1;
        const double edge=west ? left:right,inner=west ? right:left;
        const double centre=(north+south)*.5;
        for(int k=0;k<2;++k) {
            double x=edge+sign*19.,y=north+39.+k*69.;
            shop(x,y,35.,54.,west ? 20.+k*8.:23.-k*5.,false);
            for(int s:{-1,1})tree(x+sign*21.,y+s*18.,1.);
        }
        const double stopY=west ? -1035.:-951.;
        station(inner+sign*1.115,stopY,sign);
        // A narrower, staggered promenade runs down each side of the street.
        box(Detail,0x9c8753,inner-sign*.823,centre,.106,.317,south-north,.017);
        for(int j=0;j<10;++j){
            double y=north+9.+j*14.78;
            if(std::abs(y-stopY)<9.)continue;
            double x=inner+sign*1.12;
            for(int k:{-1,1}) {
                const auto post=fixture({x+sign*1.041,y+2.72*k,.063},.84,16.);
                mesh(Tube,PropMain,Dark,x+sign*1.041,y+2.72*k,.489,.126,.126,.853);
                mesh(Tube,Detail,Metal,x+sign*1.041,y+2.72*k,.853,.141,.141,.075);
            }
            if(j%2==0){
                const auto post=fixture({x,y,.086},5.1,31.);
                mesh(Tube,PropMain,Dark,x,y,2.578,.126,.126,5.);
                mesh(Tube,PropMain,Metal,x,y,.53,.216,.216,.885);
                box(Main,Dark,x+sign*.513,y,5.037,1.197,.295,.109);
                box(Main,ShopLED,x+sign*.862,y,4.951,.553,.253,.089);
                lighting.add({x+sign*.862,y,4.76},0xffe3be,121.f,14.1f,1.25f);
                fixtureLight();
            }
        }
        for(int k=-2;k<=2;++k) {
            const double y=centre+k*29.44;
            const double offset=west ? 6.+(k+2)%3*2.8:8.+(k+3)%2*4.;
            const double span=right-left-54.-offset;
            double x=inner-sign*(span*.5+offset);
            box(Main,Stone,x,y,.213,span,10.71,.278);
            box(Main,Glass,x,y,.357,span-.674,9.912,.047);
            // Planted islands along the pools and lower seating strips.
            for(int j=0;j<3;++j){
                const double run=span/3.-2.496;
                double u=x+sign*(j-1)*(span/3.);
                int border=(j+k)%2 ? 1:-1;
                flowerbed(u,y+border*5.045,run,1.974,border);
                if(j==2 || (k+j)%2==0){
                    double tx=u+sign*(2.27+2.5*std::cos(k+j));
                    tree(tx,y+border*5.045,.63+.071*j);
                }
                box(Main,Stone,u,y-border*5.206,.372,run,.695,.456);
                box(Main,Wood,u,y-border*5.206,.61,run,.624,.067);
            }
            // Shrubs and trees frame the approach without masking either
            // entrance. Keep full-height planting well away from road centre.
            for(int j=0;j<4;++j){
                double tx=edge+sign*(48.+j*6.74);
                double ty=y+9.4+.991*std::sin(j+.64*k);
                tree(tx,ty,.892+.142*std::cos(j+k));
                box(Detail,Dark,tx,ty,.104,1.71,1.69,.024);
            }
            double u=inner-sign*(offset+4.083),v=y+10.75;
            flowerbed(u,v,9.195,2.262,1);
            if(k!=2 || !west)tree(u+sign*2.35,v,.803);
            for(int j=0;j<4;++j) {
                double px=inner-sign*(offset+10.+j*(span-13.)/4.);
                const auto post=fixture({px,y+10.4,0.},3.73,18.);
                mesh(Tube,PropMain,Metal,px,y+10.4,1.64,.095,.095,3.28);
                mesh(Tube,Main,Warm,px,y+10.4,3.41,.139,.139,.52);
                lighting.add({px,y+10.4,3.29},0xffd598,13.8f,6.7f,.58f);
                fixtureLight();
                mesh(Tube,Detail,Dark,px,y+10.4,3.694,.179,.179,.071);
            }
        }
        if(west) {
            mesh(Tube,Main,Stone,312.,-978.,.233,7.38,7.38,.32);
            mesh(Tube,Main,Roof,312.,-978.,.512,5.94,5.94,.311);
        }
        // Low monuments at the first and final approach, readable from a car.
        double gx=inner-sign*8.95,gy=west ? -924.66:-1066.;
        box(SolidMain,Roof,gx,gy,.876,11.83,1.033,1.581);
        signPanel({gx,gy+.532,.9},{1,0,0},11.64,1.432,0,west ? 1536:1792,2048,256);
        for(int j:{-1,1})flowerbed(gx+7.917*j,gy,3.828,1.172,1);
    }
    // Continue the curtain wall onto the set-back storeys above the shops.
    // No calls to the plot random stream, so the road layout stays stable.
    void setbackGlass(double x,double y,double w,double d,double h) {
        FRandomStream glazing(int32(x*418.+y*104.));
        for(int side:{-1,1}) for(int axis:{0,1}) {
            FVector normal(axis ? side:0.,axis ? 0.:side,0.);
            FVector along(normal.Y,-normal.X,0.);
            double span=axis ? d:w;
            FVector face=FVector(x,y,0)+normal*((axis ? w:d)*.5+.018);
            for(double base=10.5;base+1.6<10.4+h;base+=3.7) {
                double height=std::min(3.23,10.4+h-base-.64);
                fronts[Reflect].face(face+FVector(0,0,base+.227+height*.5),along*span,
                    FVector(0,0,-height),std::max(1.,std::round(span/14.)),.1215,
                    0.,.00175+.125*glazing.RandRange(0,7));
            }
            int panes=std::max(1,int(span/1.94));
            for(int n=0;n<=panes;++n) {
                auto c=face+along*(span*(double(n)/panes-.5))+normal*.074;
                box(Detail,Dark,c.X,c.Y,10.4+.5*h,axis ? .196:.079,axis ? .079:.196,h);
            }
        }
    }
    void block(const jd::Block& p,bool reserve=false) {
        const auto plot=jd::buildablePlot(p);
        const double left=plot.left,right=plot.right,top=plot.top,bottom=plot.bottom;
        const double w=right-left,d=bottom-top;
        const double x=(left+right)*.5,y=(top+bottom)*.5;
        const auto steps=jd::pavementSteps(plot);
        const auto& paving=steps.front();
        box(Skyline,Walk,paving.x,paving.y,0,paving.width,paving.depth,.032);
        fronts[Paving].face(FVector(paving.x,paving.y,paving.top),FVector(paving.width,0,0),
                              FVector(0,paving.depth,0),paving.width/5.5,paving.depth/5.5);
        for(size_t i=1;i<steps.size();++i) {
            const auto& kerb=steps[i];
            box(Main,Stone,kerb.x,kerb.y,kerb.top-.5*jd::kerbHeight,kerb.width,kerb.depth,jd::kerbHeight);
        }
        if (p.oldTown) {
            historic(x,y,w,d);
            return;
        }
        const bool soho=x>158 && x<340 && y<-1100 && y>-1250;
        if (!reserve && x>158 && x<495 && y<-905 && y>-1250) {
            // Plot, traffic and tree layout share one seeded stream. Adopt
            // the previous plots' final state so no other district moves.
            Builder previous;
            previous.Random=Random;
            previous.block(p,true);
            if (soho) towers();
            else if (y< -1100.) techPark();
            else garden(left,right,top,bottom);
            Random=previous.Random;
            return;
        }
        const bool avenue=jd::commercialPlot(plot);
        const jd::CommercialLots retail(plot);
        if (!soho) {
            const bool financial=y<-740;
            const int nx=avenue ? retail.columns:(w>105 ? 2:1);
            const int ny=avenue ? retail.rows:(d>130 ? 2:1);
            const double cellWidth=avenue ? retail.width:w/nx;
            const double cellDepth=avenue ? retail.depth:d/ny;
            for(int i=0;i<nx;++i) for(int j=0;j<ny;++j) {
                const double cx=left+cellWidth*(i+.5),cy=top+cellDepth*(j+.5);
                if(avenue && retail.courtyard(i,j)){
                    if(!reserve)retailCourt(cx,cy,cellWidth,cellDepth);
                    continue;
                }
                double ht=financial ? randRange(26,106):avenue ? randRange(9,24):randRange(15,51);
                if(cx>340. && cy< -1250.) ht=12.+ht*.217;
                else if(cx>495. && cy< -1100.) ht=13.+ht*.285;
                if (pick(12)==0 && !avenue) {
                    box(Main,Foliage[2],cx,cy,.14,cellWidth-6.,cellDepth-6.,.29);
                    for(int t=0;t<5;t++) tree(cx+randRange(-.36,.36)*cellWidth,cy+randRange(-.36,.36)*cellDepth,1.4);
                } else {
                    const double wd=avenue ? retail.facadeWidth()-randRange(0,3):cellWidth-4.;
                    const double depth=avenue ? retail.facadeDepth()-randRange(0,3):cellDepth-5.;
                    if(avenue && pick(4)==0){
                        // Taller set-back glass volumes behind the shopfront.
                        shop(cx,cy,wd,depth,10.,avenue);
                        double ht2=randRange(8,20);
                        box(Main,Glass,cx,cy,10.4+ht2*.5,wd-6.,depth-6.,ht2);
                        for(double z=10.5;z<10.4+ht2;z+=3.7)
                            box(Main,Metal,cx,cy,z,wd-5.5,depth-5.5,.42);
                        box(Main,Stone,cx,cy,10.4+ht2,wd-5,depth-5,.71);
                        if(cx>-146. && cx<240. && cy>-380. && cy<123.)
                            setbackGlass(cx,cy,wd-6.,depth-6.,ht2);
                    } else shop(cx,cy,wd,depth,ht,avenue);
                }
            }
        }
        if(avenue && !reserve)retailPassages(plot,retail);
        const double spacing=y<-740 ? 19.:13.;
        for(int sign:{-1,1}) {
            for(double a=left+7;a<right-4;a+=spacing) tree(a,y+sign*(d*.5+1.85));
            for(double b=top+7;b<bottom-4;b+=spacing) {
                if (left>-140 && right<0 && std::abs(b)<13.) continue;
                tree(x+sign*(w*.5+1.87),b);
            }
            roadsideHedge(x+sign*(w*.5+.89),y,d,sign,retail,avenue && !reserve);
        }
    }
    void mountains() {
        // A ridge backdrop north of the platform. Wall follows the undulating
        // crest, completely separate from the drivable graph.
        auto ridge=[](double x){return 167.+25.*std::sin(.009*x)+12.*std::sin(.022*x);};
        constexpr double crest=-3200.;
        // Segmented masonry follows the hill and turns back toward the summit.
        for(int i=-28;i<31;i++) {
            double x=i*54.,z=ridge(x),z2=ridge(x+54.);
            double pitch=std::atan2(z2-z,54.)*57.29578;
            double span=std::hypot(54.,z-z2);
            box(Skyline,Brick,x+27,crest,(z+z2)*.5+2,span+1.,6.4,15.,0,pitch);
            fronts[Masonry].face(FVector(x+27,crest+3.23,(z+z2)*.5+2),FVector(54,0,z2-z),FVector(0,0,-15.),span/3.2,4.);
            box(Skyline,Stone,x+27,crest+3.,(z+z2)*.5+9.35,span+.6,.72,.54,0,pitch);
            for(int k=0;k<24;k++){
                double f=(k+.5)/24.;
                box(Skyline,Brick,x+54.*f,crest+3.,z+(z2-z)*f+10.,1.32,.67,1.14,0,pitch);
            }
            if(i%4==0){
                box(Skyline,Brick,x,crest,z+8,16,16,21);
                fronts[Masonry].face(FVector(x,crest+8.05,z+8),FVector(16,0,0),FVector(0,0,-21),4.,5.);
                box(Skyline,Stone,x,crest,z+18,18,18,1.2);
                box(Skyline,Roof,x,crest,z+19.04,16.57,16.57,.88);
                for(int k=-4;k<=4;k++)box(Skyline,Brick,x+k*1.85,crest+7.81,z+20.,1.21,.89,1.21);
                for(int k:{-1,0,1}){
                    box(Skyline,Dark,x+4*k,crest+8.1,z+13,1.8,.41,3.2);
                    box(Skyline,Stone,x+4*k,crest+8.1,z+11.36,2.45,.58,.36);
                }
            }
        }
        // A continuous nested Yanshan skyline. Vary the crest at four
        // wavelengths, using shared vertices along each depth strip.
        for(int layer=0;layer<3;layer++) {
            auto peak=[&](double x){
                double u=x+layer*624.;
                return layer==0 ? ridge(x)+1.5*std::sin(x*.28) :
                    203.+layer*36.+46.*std::sin(u*.007)+26.*std::sin(u*.016)+
                    15.*std::sin(u*.054)+6.*std::cos(u*.146);
            };
            auto& geom=hills[layer];
            for(int j=0;j<=10;j++)for(int i=0;i<=720;i++){
                double x=-2880.+i*8.;
                double t=.1*j;
                double y=crest-layer*580.+t*(layer==0 ? 325.:938.);
                double z=peak(x)*(1.-t*t)+t*11.*std::sin(x*.091+t*4.);
                if(layer==0 && j<7 && i%2 && x>-900 && x<1800){
                    FRandomStream foliage(int32(325*i+j*24776));
                    for(int q=0;q<3;q++){
                        if(foliage.FRand()<.36f)continue;
                        double cx=x+16*foliage.FRand()-8.,cy=y+foliage.FRand()*29.;
                        double a=(cy-crest)/325.,h=3.3+6.4*foliage.FRand();
                        double foot=peak(cx)*(1-a*a)+a*11.*std::sin(cx*.091+a*4.);
                        for(int l=0;l<3;l++)mesh(Leaves,Skyline,Foliage[(i+j+l)%3],cx,cy,foot+h*.29,
                            h*1.52,h,1.,l*63.+24.*foliage.FRand(),18.*foliage.FRand(),57.+27.*foliage.FRand());
                    }
                }
                geom.vertices.Add(FVector(x,y,z)*100.);
                geom.normals.Add(FVector(.2*std::sin(x*.09),.79,.58).GetSafeNormal());
                geom.tangents.Emplace(FVector::XAxisVector,false);
                geom.uv.Emplace(i*.137+.028*std::sin(j+i*.74),j*(layer?.8:.49)+.091*std::sin(x*.04));
                if(i && j){
                    int k=geom.vertices.Num()-1;
                    geom.tris.Append({k-722,k-1,k,k-722,k,k-721});
                }
            }
        }
        // Terraced office crowns set over inner plots north of Sanlitun.
        for(const auto& p:jd::blocks()){
            double x=(p.left+p.right)*.5,y=(p.top+p.bottom)*.5;
            if(y>-580. || y< -1350. || std::abs(x)>330. || (x>158. && x<340. && y<-905.)) continue;
            double tower=87.+37.*std::sin(x*.073+y*.019)+30.*std::abs(std::cos(y*.015));
            if(y< -905. && x>0.) tower*=.57;
            double width=std::min(51.,(p.right-p.left)*.65);
            double depth=std::min(49.,(p.bottom-p.top)*.56);
            for(int step=0;step<3;++step) {
                double lo=step==0?16.:tower*(step==1?.63:.86);
                double hi=tower*(step==0?.63:step==1?.86:1.);
                double ww=width-6.*step,dd=depth-6.*step;
                box(Skyline,Glass,x,y,(lo+hi)*.5,ww,dd,hi-lo);
                box(Skyline,Metal,x,y,hi,ww+.49,dd+.49,.83);
                for(double z=lo+2.;z<hi;z+=3.75){
                    box(Skyline,Metal,x,y,z,ww+.19,dd+.19,.51);
                    for(int sign:{-1,1}) {
                        int row=int(z)%8;
                        fronts[Reflect].face(FVector(x,y+sign*(dd*.5+.018),z-1.54),
                           FVector(ww*sign,0,0),FVector(0,0,-2.61),1.,.12,0.,row*.125+.002);
                    }
                }
                for(int side:{-1,1})for(int index=-3;index<=3;index++)
                    box(Skyline,Metal,x+ww*index*.151,y+side*dd*.5,(lo+hi)*.5,.33,.33,hi-lo);
            }
            if(tower>72.) {
                int row=int(std::abs(x+y)/15.)%8;
                double plate=std::min(19.,width-15.);
                box(Skyline,Dark,x,y+(depth-12.)*.5+.3,tower-1.72,plate,.55,2.21);
                fronts[Fascia].face(FVector(x,y+(depth-12.)*.5+.615,tower-1.72),
                      FVector(plate,0,0),FVector(0,0,-2.21),1.,.12,0.,row*.125+.002);
            }
            box(Skyline,Roof,x,y,tower+2,width*.38,depth*.52,4.);
            box(Skyline,Dark,x-4,y,tower+6,.35,.35,13.);
        }
        // Rural stands avoid both carriageways by measuring centreline distance.
        for(int i=0;i<660;i++) {
            double x=randRange(-480,1010), y=randRange(-2980,-1420);
            bool clear=true;
            for(const auto& e:jd::roads()) {
                auto a=jd::nodes()[e.a],b=jd::nodes()[e.b];
                if (a.y>-1400 || b.y>-1400) continue;
                double dx=b.x-a.x, dy=b.y-a.y;
                double t=std::clamp(((x-a.x)*dx+(y-a.y)*dy)/(dx*dx+dy*dy),0.,1.);
                if (std::hypot(x-a.x-t*dx,y-a.y-t*dy)<32.) {clear=false; break;}
            }
            if (!clear) continue;
            if (i%4) tree(x,y,randRange(1.12,2.1));
            else tree(x,y,1.7);
        }
    }
    // The deliberately omitted cross-streets are planted pedestrian strips.
    // Leave the setback at each end clear to turn past contiguous properties.
    void promenade(const jd::Road& corridor) {
        const auto a=jd::nodes()[corridor.a],b=jd::nodes()[corridor.b];
        double x=(a.x+b.x)*.5,y=(a.y+b.y)*.5;
        const bool vertical=a.x==b.x;
        const double span=std::hypot(b.x-a.x,b.y-a.y)-56.;
        if(span<8.)return;
        double w=vertical ? corridor.width:span,d=vertical ? span:corridor.width;
        box(Solid,Stone,x,y,.26,w,d,.55);
        box(Main,Foliage[2],x,y,.67,w-.47,d-.47,.56);
        for(double i=-span*.5+4.;i<span*.5;i+=12.)
            tree(x+(vertical ? 0.:i),y+(vertical ? i:0.),1.13);
    }
    void boulevard() {
        // Pedestrian safety, street furniture and loading details. The access
        // openings line up with the adjoining cross-streets and parking areas.
        auto bollard=[&](double x,double y) {
            const auto post=fixture({x,y,.079},.82,18.);
            mesh(Tube,PropMain,Dark,x,y,.477,.144,.144,.785);
            mesh(Tube,PropDetail,Metal,x,y,.124,.206,.206,.082);
            mesh(Tube,Detail,Metal,x,y,.875,.152,.152,.043);
            mesh(Tube,Detail,White,x,y,.746,.149,.149,.061);
        };
        for(int s:{-1,1}) {
            // Short runs leave the crossing, driveways and taxi bays open.
            for(int end:{-1,1}) {
                for(int k=0;k<5;++k)
                    bollard(s*(6.16+k*2.04),end*23.97);
                for(double junction:{-114.,-220.})
                    for(int k=0;k<3;++k)
                        bollard(s*(6.14+k*1.91),junction+end*8.61);
            }
            // Continue the tactile route and gutter along the first right.
            box(Detail,0x9c8753,76.1,-220.+s*11.04,.097,130.,.34,.012);
            for(int k=0;k<=108;k++)
                box(Detail,Brick,12.+1.2*k,-220.+s*7.95,.118,.019,.243,.015);
            for(double x=24.;x<138.;x+=21.) {
                const double gutter=-220.+s*7.305;
                box(Detail,Dark,x,gutter,.019,.854,.311,.031);
                for(int k=-5;k<=5;k++) box(Detail,Metal,x+.07*k,gutter,.039,.029,.301,.014);
            }
            for(double x=28.;x<130.;x+=32.5) {
                const double y=-220.+s*8.593;
                const auto post=fixture({x,y,.05},8.6,43.);
                mesh(Tube,PropMain,Metal,x,y,4.33,.15,.15,8.56);
                mesh(Tube,PropMain,Dark,x,y,.638,.286,.286,1.21);
                box(Main,Metal,x,y-s*1.24,8.54,.126,2.61,.114);
                box(Main,Dark,x,y-s*2.69,8.47,.465,1.17,.134);
                box(Main,ShopLED,x,y-s*2.69,8.372,.424,1.052,.086);
                lighting.street({x,y-s*2.69,8.21});
                fixtureLight();
            }
            for(auto interval:{jd::Node{-94,-37},jd::Node{-205,-131},
                               jd::Node{-345,-237},jd::Node{-501,-378}}){
                double a=interval.x,b=interval.y;
                for(double y=a;y<b;y+=2.5){
                    const double x=5.81*s;
                    const bool panel=y+2.5<b && int(y-a)%17<12;
                    const auto rail=fixture({x,y+(panel?1.25:0.),.075},.83,panel?37.:13.,1.45,.82);
                    mesh(Tube,PropDetail,Dark,x,y,.49,.113,.113,.83);
                    mesh(Tube,Detail,Metal,x,y,.81,.128,.128,.069);
                    if(panel){
                        // Only the upper rail needs to meet the chassis. Do
                        // not span the intentional gaps between sections.
                        box(PropDetail,Dark,x,y+1.25,.875,.065,2.49,.054);
                        box(Detail,Dark,x,y+1.25,.26,.065,2.49,.054);
                        for(int k=1;k<=9;k++)
                            box(Detail,Metal,x,y+k*.25,.56,.027,.029,.59);
                    }
                }
                // Segmented edging, tactile paving and grated storm drains.
                box(Detail,0x9c8753,9.48*s,(a+b)*.5,.097,.34,b-a,.012);
                for(double y=a;y<b;y+=1.15)
                    box(Detail,Brick,5.45*s,y,.118,.255,.021,.015);
                for(double y=a+4;y<b-4;y+=21) {
                    box(Detail,Dark,4.81*s,y,.022,.3,.78,.023);
                    for(int k=-5;k<=5;k++) box(Detail,Metal,4.81*s,y+.063*k,.039,.31,.028,.018);
                }
                // Street benches, litter bins, information pylons.
                double py=a+10,px=s*6.83;
                for(int k=-2;k<=2;k++)box(PropDetail,Wood,px+k*.087,py,.53,.071,2.1,.055);
                for(int k=-1;k<=1;k++)box(Detail,Wood,px+s*.231,py,.81+k*.087,.056,2.1,.072);
                for(int q:{-1,1}) {
                    box(PropDetail,Dark,px,py+q*.83,.32,.46,.059,.47);
                    box(Detail,Dark,px+s*.231,py+q*.83,.62,.053,.059,.57);
                }
                box(PropDetail,Dark,px,py+2,.56,.47,.61,.96);
                box(Detail,Metal,px,py+2,1.01,.51,.63,.093);
                box(Detail,Metal,px,py+2,.79,.5,.62,.164);
                box(PropDetail,Dark,s*8.78,b-5,1.55,1.35,.21,2.92);
                box(Detail,Stone,s*8.78,b-4.88,1.8,1.23,.064,2.18);
                int row=int(std::abs(a))%8;
                fronts[Fascia].face(FVector(s*8.78,b-4.82,2.61),FVector(1.22,0,0),
                      FVector(0,0,-.24),1.,.12,0.,row*.125+.002);
                fronts[Shopfront].face(FVector(s*8.78,b-4.82,1.79),FVector(1.11,0,0),
                      FVector(0,0,-1.28),.21,.119,.36,row*.125+.002);
                for(int k=0;k<3;k++)
                    box(Detail,k==0 ? Red:Dark,s*8.78,b-4.82,1.04-k*.096,.52+.28*(k%2),.055,.028);
            }
            for(double y:{-33.,-65.,-98.,-133.,-163.,-193.,-241.,-273.,-305.,-337.,-381.,-419.,-458.,-497.}){
                const auto post=fixture({s*6.05,y,0.},8.1,42.);
                mesh(Tube,PropMain,Metal,s*6.05,y,4.05,.17,.17,8.1);
                mesh(Tube,PropMain,Dark,s*6.05,y,.6,.33,.33,1.17);
                box(Main,Metal,s*5.04,y,8.04,2.14,.14,.12);
                box(Main,Metal,s*5.461,y,7.713,1.314,.071,.073,0.,-s*29.);
                mesh(Tube,Detail,Metal,s*6.05,y,.169,.397,.397,.163);
                box(Main,Dark,s*3.98,y,8,1.32,.49,.12);
                box(Main,ShopLED,s*3.98,y,7.905,1.19,.439,.088);
                lighting.street({s*3.98,y,7.69});
                fixtureLight();
            }
        }
    }
    #include "ArtDistrict.inl"
    #include "Cafe.inl"
    #include "Outskirts.inl"
    #include "DriftPad.inl"
    #include "ServiceGates.inl"
    void build() {
        // Tile the asphalt into moderate-sized planes. Material UVs are
        // anchored in world coordinates so the tile seams stay invisible.
        for(int i=0;i<10;i++)for(int j=0;j<8;j++)
            box(Skyline,Road,-1080+i*240,-1277.5+j*245,-.109,240,245,.2);
        strip(Skyline,Foliage[2],0,-2025,-.153,2400,1250,.22,1,0,true);
        box(Skyline,Foliage[2],0,-3000,-.127+100,2400,700,.2);
        for (const auto& e:jd::roads()) road(e);
        mountainJunctions();
        for (const auto& p:jd::blocks()) block(p);
        for (const auto& gap:jd::promenades()) promenade(gap);
        for (int i=0;i<3;i++) lot(i);
        deck();
        elevatedBridge();
        mountains();
        boulevard();
        // Visible garden walls return around the outer streets. No invisible
        // blockers; leave the two northbound mountain gateways open.
        for (int s:{-1,1}) {
            if(s>0){artBoundary();continue;}
            double x=-867.;
            box(Solid,Brick,x,-546,1.2,1,1750,2.4);
            box(Main,Roof,x,-546,2.45,1.46,1750,.23);
            for (int i=0;i<51;i++) tree(x+6*s,-1380+33*i,1.5);
        }
        for(auto span:{jd::Node{-867.5,jd::driftGate.x-jd::driftHalfGate},
                       jd::Node{jd::driftGate.x+jd::driftHalfGate,709.5}}){
            box(Solid,Brick,(span.x+span.y)*.5,328,1.2,span.y-span.x,1,2.4);
            box(Main,Roof,(span.x+span.y)*.5,328,2.45,span.y-span.x,1.46,.23);
        }
        driftPractice();
        serviceGates();
        for (auto interval:{jd::Node{-868,-130},jd::Node{-110,486},jd::Node{504,710}})
            box(Solid,Brick,(interval.x+interval.y)*.5,-1419,1.64,interval.y-interval.x,1.,3.28);
        // Precast stone sections along the panoramic viewpoint.
        auto parapet=[&](double x,double y,double length,bool vertical){
            const int sections=FMath::CeilToInt(length/4.);
            const double span=length/sections;
            for(int i=0;i<sections;++i){
                const double at=(i+.5)*span-length*.5;
                const double px=x+(vertical?0.:at),py=y+(vertical?at:0.);
                const auto rail=fixture({px,py,100.},1.02,175.,1.24,.41);
                box(Prop,Stone,px,py,100.49,vertical?.62:span-.02,vertical?span-.02:.62,1.06);
            }
        };
        parapet(604,-2821,264.,false);
        for(int s:{-1,1})parapet(604+s*132,-2735,172.,true);
    }
};
}
bool IsCityStreetProp(const UPrimitiveComponent* Component){
    return Component && Component->ComponentHasTag(jd_city::streetPropTag());
}
FCityPropContact CityPropContact(const FHitResult& Hit){
    auto* district=Hit.GetActor();
    for(const auto& rig:jd_city::PropRigs)if(rig.district.Get()==district){
        const auto* indices=rig.colliders.Find(Hit.GetComponent());
        const auto* index=indices?indices->Find(Hit.Item):nullptr;
        if(index && !rig.fixtures[*index].down)return {district,*index,rig.fixtures[*index].mass};
        break;
    }
    return {};
}
bool KnockDownCityProp(FCityPropContact Prop,const FVector& Impulse){
    for(auto& rig:jd_city::PropRigs)if(rig.district.Get()==Prop.District)
        for(auto& night:jd_city::NightRigs)if(night.district.Get()==Prop.District)
            return rig.strike(Prop.Index,Impulse,night);
    return false;
}
bool GetCityPropMotion(const UWorld* World,const FVector& Base,FCityPropMotion& Motion){
    for(const auto& rig:jd_city::PropRigs)if(rig.district.IsValid() && rig.district->GetWorld()==World)
        for(const auto& prop:rig.fixtures)if(FVector::DistSquared2D(prop.base,Base)<50.*50.){
            const auto* actor=prop.debris.Get();
            if(actor){
                Motion={actor->GetActorLocation()-prop.base,prop.peakLift,prop.settled};
                return true;
            }
        }
    return false;
}
void UpdateCityNight(AActor* District,float Darkness,const FVector& Viewer){
    if(!IsValid(District))return;
    for(auto& props:jd_city::PropRigs)
        if(props.district.Get()==District){props.tick(District->GetWorld()->GetTimeSeconds());break;}
    for(auto& rig:jd_city::NightRigs)
        if(rig.district.Get()==District){rig.update(District,Darkness,Viewer);return;}
}
void BuildCity(AActor* Owner) {
    if (!Owner || !Owner->GetRootComponent()) return;
    jd_city::Builder city;
    city.build();
    city.artDistrict(Owner);
    city.cafe(Owner);
    city.outskirts(Owner);
    city.finish(Owner);
    city.signMaterial(Owner);
    TArray<UMaterialInstanceDynamic*> accents;
    jd_wangjing::Build(Owner,accents);
    for(auto* material:accents)city.lighting.channels.Add({material,0.f,3.15f,false});
    city.nightSpill(Owner);
    city.lighting.bind(Owner);
    city.props.district=Owner;
    jd_city::PropRigs.RemoveAll([Owner](const auto& rig){return !rig.district.IsValid() || rig.district.Get()==Owner;});
    jd_city::PropRigs.Add(MoveTemp(city.props));
    jd_city::NightRigs.RemoveAll([Owner](const auto& rig){return !rig.district.IsValid() || rig.district.Get()==Owner;});
    jd_city::NightRigs.Add(MoveTemp(city.lighting));
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(),TEXT("JDRoadCheck"))) {
        // Wait for asynchronous ISM physics state creation. An empty Chaos
        // scene must never be counted as a successful clearance test.
        FTimerHandle once;
        Owner->GetWorld()->GetTimerManager().SetTimer(once,
            FTimerDelegate::CreateWeakLambda(Owner,[Owner](){
                FHitResult control;
                const auto hitRail=Owner->GetWorld()->SweepSingleByChannel(control,
                    FVector(49500.,-143000.,313.),FVector(50400.,-143000.,313.),
                    FQuat::Identity,ECC_WorldStatic,FCollisionShape::MakeBox(FVector(213,91,56)));
                if(!hitRail || control.GetActor()!=Owner || CityPropContact(control).Mass<=0.){
                    UE_LOG(LogTemp,Error,TEXT("JD lanes: INVALID - positive-control guardrail missing"));
                    return;
                }
                UE_LOG(LogTemp,Display,TEXT("JD guardrail control passed at %s"),*control.Location.ToString());
                enum class Probe { Clear, Structure, StreetProp };
                // Check the contact policy along with the visible collider.
                auto fixtureProbe=[Owner](const TCHAR* name,FVector a,FVector b,Probe expected){
                    FHitResult result;
                    const bool hit=Owner->GetWorld()->LineTraceSingleByChannel(
                        result,a*100.,b*100.,ECC_WorldStatic) && result.GetActor()==Owner;
                    const auto actual=!hit?Probe::Clear:
                        IsCityStreetProp(result.GetComponent())?Probe::StreetProp:Probe::Structure;
                    if(actual!=expected)
                        UE_LOG(LogTemp,Error,TEXT("JD fixture mismatch: %s expected %d got %d"),name,int(expected),int(actual));
                    return actual==expected;
                };
                bool valid=fixtureProbe(TEXT("lamp"),{5.65,-65,1.05},{6.33,-65,1.05},Probe::StreetProp);
                valid&=fixtureProbe(TEXT("bollard"),{5.84,-23.97,.59},{6.47,-23.97,.59},Probe::StreetProp);
                valid&=fixtureProbe(TEXT("parking lamp"),{17.5,19,.73},{18.5,19,.73},Probe::StreetProp);
                valid&=fixtureProbe(TEXT("rail"),{5.5,-92.75,.875},{6.1,-92.75,.875},Probe::StreetProp);
                valid&=fixtureProbe(TEXT("rail gap"),{5.5,-80.25,.875},{6.1,-80.25,.875},Probe::Clear);
                valid&=fixtureProbe(TEXT("cafe door"),{848.73,-917.73,1.27},{849.40,-918.40,1.27},Probe::Structure);
                valid&=fixtureProbe(TEXT("798 lamp"),{764.6,-913.3,1.1},{765.4,-913.3,1.1},Probe::StreetProp);
                valid&=fixtureProbe(TEXT("798 tree"),{721.6,-912.7,.73},{722.4,-912.7,.73},Probe::StreetProp);
                for(const auto point:{jd::bridgeEntrance,jd::bridgeExit})
                    for(double offset:{-4.,0.,4.})
                        valid&=fixtureProbe(TEXT("798 ramp opening"),{point.x,point.y+offset,.7},
                            {jd::bridgeWallX+8.,point.y+offset,.7},Probe::Clear);
                const double railZ=jd::bridgeDeckHeight(1195.)+.53;
                valid&=fixtureProbe(TEXT("bridge parapet"),{1195.,jd::bridgeStart.y+5.,railZ},
                    {1195.,jd::bridgeStart.y+7.,railZ},Probe::Structure);
                for(const auto p:{jd::northLoopTurn,jd::southLoopTurn})
                    for(double dy:{-4.,0.,4.})
                        valid&=fixtureProbe(TEXT("west ramp opening"),{p.x,p.y+dy,.7},
                            {p.x-24.,p.y+dy,.7},Probe::Clear);
                for(const auto p:{jd::northLoopJoin,jd::southLoopJoin}){
                    const double side=p.y==jd::northLoopJoin.y?-1.:1.,z=jd::height(p.x,p.y,true)+.53;
                    for(double dx:{-4.,0.,4.})
                        valid&=fixtureProbe(TEXT("flyover entrance"),{p.x+dx,p.y,z},
                            {p.x+dx,p.y+10.*side,z},Probe::Clear);
                    valid&=fixtureProbe(TEXT("flyover opposite rail"),{p.x,p.y,z},
                        {p.x,p.y-8.*side,z},Probe::Structure);
                }
                for(double z:{.7,jd::height(-811.,-360.,true)+.7})
                    valid&=fixtureProbe(TEXT("west grade separation"),{-811.,-362.,z},
                        {-811.,-358.,z},Probe::Clear);
                valid&=fixtureProbe(TEXT("retail building north"),{32,-83,38},{32,-83,2},Probe::Structure);
                valid&=fixtureProbe(TEXT("retail building gap"),{32,-64.65,38},{32,-64.65,2},Probe::Clear);
                valid&=fixtureProbe(TEXT("retail building south"),{32,-46,38},{32,-46,2},Probe::Structure);
                if(!valid)return;
                UE_LOG(LogTemp,Display,TEXT("JD fixture controls passed"));
                int32 blocked=0;
                for(const auto& link:jd::roads()){
                    const auto a=jd::nodes()[link.a],b=jd::nodes()[link.b];
                    const bool west=link.elevated && link.run!=jd::BridgeRun::East;
                    const auto point=[west](jd::Node p){
                        return FVector(p.x*100.,p.y*100.,jd::height(p.x,p.y,west)*100.+73.);
                    };
                    const int segments=(link.curved || link.elevated)?FMath::CeilToInt(std::hypot(b.x-a.x,b.y-a.y)/2.):1;
                    FVector A=point(a);
                    for(int j=1;j<=segments;++j){
                        const auto B=point(jd::roadPoint(link,double(j)/segments));
                        auto aim=(B-A).Rotation();
                        if((A.Y+B.Y)*.005 < -1400. && (A.Y+B.Y)*.005 > -2650.)
                            aim.Roll=FMath::RadiansToDegrees(std::atan(.08*std::cos(FMath::DegreesToRadians(aim.Yaw))));
                        FHitResult hit;
                        if(Owner->GetWorld()->SweepSingleByChannel(hit,A,B,aim.Quaternion(),ECC_WorldStatic,
                            FCollisionShape::MakeBox(FVector(213,91,56)))){
                            UE_LOG(LogTemp,Warning,TEXT("JD road obstruction %d to %d at %s by %s"),
                                link.a,link.b,*hit.Location.ToString(),*GetNameSafe(hit.GetComponent()));
                            ++blocked;
                            break;
                        }
                        A=B;
                    }
                }
                UE_LOG(LogTemp,Display,TEXT("JD lanes: %d clear / %d blocked, static centreline sweeps"),
                       int(jd::roads().size())-blocked,blocked);
            }),.7f,false);
    }
#endif
}
