#pragma once
#include "ProceduralMeshComponent.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include <algorithm>
#include <cmath>

// Original architectural meshes in metres. Profiles are shared with the
// collision proxies in City.cpp. No imported building models or photographs.
namespace jd_wangjing {
struct Tower {
    double x,y,major,minor,height,angle,drift;
    int floors;
};
constexpr Tower Towers[]={
    {201.,-1169.,38.,23.,118.,-96.,-5.,29},
    {266.,-1204.,41.,26.,200.,-4.,-21.,48},
    {292.,-1151.,37.,20.,127.,-14.,12.,31}
};
struct Court { double x,y,w,d; };
constexpr Court Campus[]={{382.,-1158.,26.,23.},{447.,-1162.,27.,24.},{415.,-1211.,33.,20.}};

enum Surface { Windows, Silver, Inset, Pale, WarmMetal, Top, Cove, Atrium, Count };
struct Batch {
    TArray<FVector> vertices,normals;
    TArray<FVector2D> uv;
    TArray<int32> triangles;
    TArray<FColor> occupancy;
    TArray<FProcMeshTangent> tangents;
    void vertex(FVector position,FVector normal,FVector axis,double u,double v) {
        vertices.Add(position*100.);
        normals.Add(normal);
        tangents.Emplace(axis,false);
        uv.Emplace(u,v);
    }
};
struct Architecture {
    Batch section[Count];
    // A closed strip has a separate start/end UV at the seam. Average
    // tangents across the seam so the curved aluminium keeps its highlight.
    template<typename Shape>
    void belt(Surface finish,const Shape& outline,int n,double low,double high,
              double startLip,double endLip,int row=0) {
        Batch& batch=section[finish];
        const int origin=batch.vertices.Num();
        FVector prev=outline(n-1,low,startLip);
        FVector here=outline(0,low,startLip);
        const double v=.00175+row*.125;
        for(int i=0;i<=n;++i){
            FVector next=outline((i+1)%n,low,startLip);
            FVector upper=outline(i%n,high,endLip);
            FVector axis=(next-prev).GetSafeNormal();
            FVector normal=(axis^(upper-here)).GetSafeNormal();
            double u=i*.125+row*.117;
            batch.vertex(here,normal,axis,u,v+.1215);
            batch.vertex(upper,normal,axis,u,v);
            if(finish==Windows){
                // Vary the brightness of neighbouring suites independently
                // from the eight repeated atlas rows. Match the wrap seam.
                const int suite=(i%n)/4;
                const int seed=17*suite+int(low*44.)+7*row;
                const uint8 gain=uint8(186+((seed*53+suite*13)%70));
                const FColor lit(n==104?gain*9/10:gain,gain,n==104?gain:gain*4/5);
                batch.occupancy.Append({lit,lit});
            }
            if(finish==Windows && i<n){
                // Follow both the taper and the small rotation between
                // successive plates. Louvres cast shadows over these joints.
                auto& bars=section[Inset];
                int first=bars.vertices.Num();
                double half=n==120 ? .047:.034;
                for(auto base:{here,upper}) for(double side:{-half,half})
                    bars.vertex(base+normal*.058+axis*side,normal,axis,0.,0.);
                bars.triangles.Append({first,first+2,first+3,first,first+3,first+1});
            }
            if(i<n) {
                int k=origin+2*i;
                batch.triangles.Append({k,k+1,k+3,k,k+3,k+2});
            }
            prev=here;
            here=next;
        }
    }
    template<typename Shape>
    void cap(const Shape& outline,int n,double x,double y,double z,double rim) {
        Batch& batch=section[Top];
        int k=batch.vertices.Num();
        batch.vertex({x,y,z},FVector::UpVector,FVector::XAxisVector,0.,0.);
        for(int i=0;i<n;++i) {
            batch.vertex(outline(i,z,rim),FVector::UpVector,FVector::XAxisVector,0.,0.);
            batch.triangles.Append({k,k+1+(i+1)%n,k+1+i});
        }
    }
    void tower(const Tower& tower) {
        // Successive plates twist and lean with height. Radius collapses
        // faster at the crown, leaving a gently rounded, offset shoulder.
        constexpr int n=104;
        auto outline=[&](int i,double z,double lip){
            const double t=std::clamp(z/tower.height,0.,1.);
            const double a=2.*UE_DOUBLE_PI*i/n;
            const double b=(tower.angle+t*(tower.drift>0. ? 8.:-7.))*UE_DOUBLE_PI/180.;
            const double u=(tower.major*std::sqrt(1.-.924*t*t*t*t)+lip)*std::cos(a);
            const double v=(tower.minor*std::sqrt(1.-.871*t*t*t)+lip)*std::sin(a)*(1.-.145*std::cos(a));
            return FVector(tower.x+t*t*tower.drift+u*std::cos(b)-v*std::sin(b),
                           tower.y-3.*t*t+u*std::sin(b)+v*std::cos(b),z);
        };
        const double h=tower.height/tower.floors;
        for(int i=0;i<tower.floors;++i){
            const double base=i*h,upper=base+h;
            const double lip=i<3 ? 1.32:.594;
            // Deep retail eaves, a dark gasket, rolled upper edge and a
            // sloping projecting sill. These surfaces cast their own shadows.
            belt(Windows,outline,n,base,upper-1.16,0,0,(i*5+tower.floors)%8);
            belt(Inset,outline,n,upper-1.16,upper-1.044,0,.079);
            belt(Inset,outline,n,upper-1.044,upper-.974,.079,lip);
            belt(Silver,outline,n,upper-.974,upper-.116,lip,lip-.092);
            belt(Pale,outline,n,upper-.116,upper,lip-.092,0.);
            if(i==1 || i==2 || i%5==4 || i>=tower.floors-2)
                belt(Cove,outline,n,upper-.971,upper-.726,lip+.112,lip+.081);
        }
        const double z=tower.height;
        cap(outline,n,tower.x+tower.drift,tower.y-3.,z,0.);
    }
    void court(const Court& court,int index) {
        // Four wings cradle the tall glazed lobby of each of the three
        // linked buildings. Interpolate through the recesses and round the
        // outside corners, retaining straight window bays on the long runs.
        constexpr int sections=20, samples=6, n=sections*samples;
        const FVector2D points[sections]={
            {1.,.65},{.98,.93},{.62,1.},{.236,.60},{0.,.47},
            {-.236,.60},{-.62,1.},{-.98,.93},{-1.,.65},{-.56,0.},
            {-1.,-.65},{-.98,-.93},{-.62,-1.},{-.236,-.60},{0.,-.47},
            {.236,-.60},{.62,-1.},{.98,-.93},{1.,-.65},{.56,0.}};
        auto outline=[&](int i,double z,double lip){
            const int j=i/samples;
            const double f=double(i%samples)/samples;
            const auto a=points[(j+sections-1)%sections];
            const auto b=points[j];
            const auto c=points[(j+1)%sections];
            const auto p=b+(a-b)*(.5*(1.-f)*(1.-f))+(c-b)*(.5*f*f);
            return FVector(court.x+p.X*(court.w+lip),court.y+p.Y*(court.d+lip),z);
        };
        constexpr double h=4.53;
        for(int i=0;i<8;++i) {
            const double z=h*i,upper=z+h;
            const double lip=i==0 ? 1.21:(i+index)%3==1 ? .88:.62;
            belt(Windows,outline,n,z,upper-.81,0.,0.,(i*3+index)%8);
            belt(Inset,outline,n,upper-.81,upper-.745,0.,lip);
            belt(Pale,outline,n,upper-.745,upper-.247,lip,lip);
            belt(WarmMetal,outline,n,upper-.247,upper,lip,0.);
            if(i==0 || i==3 || i==7)
                belt(Atrium,outline,n,upper-.744,upper-.557,lip+.072,lip+.072);
            // Separate sunshades have a smaller projection than the floor
            // edge and expose a narrow warm return on their undersides.
            if (i>0){
                belt(WarmMetal,outline,n,upper-1.44,upper-1.401,0.,lip*.61);
                belt(Silver,outline,n,upper-1.401,upper-1.246,lip*.61,0.);
            }
        }
        belt(Pale,outline,n,8.*h,8.*h+.642,0.,0.);
        cap(outline,n,court.x,court.y,8.*h+.642,0.);
    }
    // Outdoor folded stainless-steel ribbon on a stone plinth. Model all
    // four sides of the section so it reads correctly from either street.
    void sculpture(double x,double y) {
        constexpr int samples=84;
        auto edge=[&](int i,double angle,double radial){
            double t=i*2.*UE_DOUBLE_PI/samples;
            FVector centre(x+2.58*std::sin(t),y+1.39*std::sin(2.*t),3.57+2.88*std::cos(t));
            FVector normal(std::sin(t),0.,std::cos(t));
            FVector tangent(2.58*std::cos(t),2.78*std::cos(2.*t),-2.88*std::sin(t));
            FVector lateral=(tangent^normal).GetSafeNormal();
            normal=(lateral^tangent).GetSafeNormal();
            return centre+normal*(radial*std::cos(angle+t))+lateral*(radial*std::sin(angle+t));
        };
        for(int i=0;i<4;++i){
            double angle=.5*UE_DOUBLE_PI*i;
            auto outline=[&](int j,double offset,double width){
                return edge(j,angle+offset,width);
            };
            belt(i%2==0 ? Silver:WarmMetal,outline,samples,.5*UE_DOUBLE_PI,0.,.398,.398);
        }
    }
    void attach(AActor* owner,TArray<UMaterialInstanceDynamic*>& accents) {
        auto* shell=NewObject<UProceduralMeshComponent>(owner);
        shell->SetupAttachment(owner->GetRootComponent());
        shell->SetMobility(EComponentMobility::Static);
        shell->SetCanEverAffectNavigation(false);
        shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        shell->SetGenerateOverlapEvents(false);
        shell->SetCastShadow(true);
        auto* base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDCar.M_JDCar"));
        auto* windows=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDCGlass.M_JDCGlass"));
        const uint32 colours[Count]={0x455769,0xe5e5df,0x38434a,0xd2cabe,0xb99a72,0x65696b,0x91d0f8,0xffc878};
        for(int i=0;i<Count;++i){
            const Batch& b=section[i];
            shell->CreateMeshSection(i,b.vertices,b.triangles,b.normals,b.uv,b.occupancy,b.tangents,false);
            if(i==Windows && windows) shell->SetMaterial(i,windows);
            else if(base) {
                auto* mat=UMaterialInstanceDynamic::Create(base,owner);
                const uint32 c=colours[i];
                mat->SetVectorParameterValue(TEXT("Color"),FLinearColor::FromSRGBColor(
                    FColor(uint8(c>>16),uint8(c>>8),uint8(c),255)));
                mat->SetScalarParameterValue(TEXT("Metallic"),i==Silver ? .57f:.23f);
                mat->SetScalarParameterValue(TEXT("Roughness"),i==Silver ? .31f:.49f);
                if(i==Cove || i==Atrium)accents.Add(mat);
                shell->SetMaterial(i,mat);
            }
        }
        owner->AddInstanceComponent(shell);
        shell->RegisterComponent();
    }
};
inline void Build(AActor* owner,TArray<UMaterialInstanceDynamic*>& accents) {
    Architecture model;
    for(const auto& t:Towers) model.tower(t);
    int index=0;
    for(const auto& c:Campus) model.court(c,index++);
    model.sculpture(312.,-978.);
    model.attach(owner,accents);
}
}
