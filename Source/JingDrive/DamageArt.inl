// Included after the lamp mounts and body builder, outside namespace jdcar.
#include "PanelCrush.h"
#include "Async/ParallelFor.h"
#include "HAL/PlatformTime.h"

struct FCarArt::FDamageState
{
    // Retain the authored vertices only for sections affected by a contact.
    // JD01 stores float positions and normals. Generated detail uses doubles.
    struct FOriginal {
        FVector Position;
        FVector3f Normal, Tangent;
        FColor Color;
    };
    struct FPart {
        TWeakObjectPtr<UProceduralMeshComponent> Mesh;
        int32 Section;
        TArray<FOriginal> Rest;
    };
    TArray<FPart> Parts;
    double FilamentLoad[4]{}; // Front L/R, rear L/R.
    double Flux(int i)const{
        return 1.-jdcar::ease((FilamentLoad[i]-.17)/.83);
    }
    FPart& Remember(UProceduralMeshComponent* mesh,int32 section,const TArray<FProcMeshVertex>& src){
        for(auto& part:Parts)if(part.Mesh.Get()==mesh && part.Section==section)return part;
        auto& part=Parts.AddDefaulted_GetRef();
        part.Mesh=mesh;part.Section=section;
        part.Rest.Reserve(src.Num());
        for(const auto& v:src)
            part.Rest.Add({v.Position,FVector3f(v.Normal),FVector3f(v.Tangent.TangentX),v.Color});
        return part;
    }
};

void FCarArt::UpdateBeams(float Power)
{
    for(int i=0;i<2;++i){
        const float brightness=Power*(DamageArt?float(DamageArt->Flux(i)):1.f);
        if(auto* light=LowBeams[i].Get()){
            light->SetIntensity(BeamCandela*brightness);
            light->SetVisibility(brightness>0.f);
        }
        if(auto* light=NearBeams[i].Get()){
            light->SetIntensity(22.f*brightness);
            light->SetVisibility(brightness>0.f);
        }
    }
}

void FCarArt::Dent(double localX,double localY,double deltaV)
{
    using namespace jdcar;
    if(!BodyMount || !FMath::IsFinite(localX) || !FMath::IsFinite(localY) ||
       !FMath::IsFinite(deltaV) || deltaV<=2.2)return;
    const double began=FPlatformTime::Seconds();
    if(!DamageArt)DamageArt=MakeShared<FDamageState>();
    auto& damage=*DamageArt;
    const int model=HullId==12?9:HullId;
    const auto& hull=jd::crash::hulls[HullId];
    const jd::crash::PanelCrush crush(hull,localX,localY,deltaV,
        50.*jd::Sim::wheelbase(model),100.*jd::Sim::radius(model),50.*jd::Sim::track(model));
    const auto& lamp=LowBeamMounts[model];
    for(int side=0;side<2;++side){
        const double sign=side?1.:-1.;
        damage.FilamentLoad[side]+=crush.filamentLoad(lamp.x,sign*lamp.y,lamp.z);
        damage.FilamentLoad[2+side]+=crush.filamentLoad(12.-100.*hull.rear,sign*64.*hull.half,78.);
    }
    UpdateBeams(float(ease((LastNight-.18f)/.72f)));
    const double flux[]={damage.Flux(0),damage.Flux(1),damage.Flux(2),damage.Flux(3)};
    const V centre(crush.x,crush.y,crush.z);
    const V extent(std::hypot(crush.nx*crush.reach,crush.ny*crush.width),
                   std::hypot(crush.ny*crush.reach,crush.nx*crush.width),crush.height);
    const FBox bounds(centre-extent,centre+extent);
    const bool front=crush.x>0.;
    const int32 lampOffset=front?0:2;
    const bool forceSerial=!UE_BUILD_SHIPPING && FParse::Param(FCommandLine::Get(),TEXT("JDSerialDent"));
    constexpr int32 verticesPerRange=4096;
    struct FRangeResult {
        int32 points=0;
        double deepest=0.;
    };
    TArray<FRangeResult,TInlineAllocator<32>> ranges;
    int32 updated=0,points=0;
    double deepest=0.;
    // BodyMount owns only the sprung shell. Uprights, tyres and brakes are
    // siblings, never descendants, and lights aren't procedural meshes.
    Section scratch;
    const TArray<FVector2D> empty;
    for(USceneComponent* child:BodyMount->GetAttachChildren()){
        auto* mesh=Cast<UProceduralMeshComponent>(child);
        if(!mesh)continue;
        for(int32 i=0;i<mesh->GetNumSections();i++){
            const auto* section=mesh->GetProcMeshSection(i);
            if(!section || section->ProcVertexBuffer.IsEmpty())continue;
            const auto* mat=mesh->GetMaterial(i);
            const bool paint=mat && (mat==Coat || mat==Stripe);
            const bool bulb=mat && (front?mat==DippedLens.Get():
                (mat==Stop || mat==Reverse.Get() || mat==Optic));
            if(!bulb && !bounds.Intersect(section->SectionLocalBox))continue;
            const auto& vertices=section->ProcVertexBuffer;
            const int32 count=vertices.Num();
            // Confirm at least one vertex before retaining a rest pose.
            bool touched=false;
            for(const auto& v:vertices){
                const auto& p=v.Position;
                if(crush.weight(p.X,p.Y,p.Z)>.0001 ||
                   (bulb && flux[lampOffset+(p.Y>0.)]<1.)){
                    touched=true;break;
                }
            }
            if(!touched)continue;
            const auto& rest=damage.Remember(mesh,i,vertices).Rest;
            scratch.p.SetNum(count,EAllowShrinking::No);
            scratch.n.SetNum(count,EAllowShrinking::No);
            scratch.tangents.SetNum(count,EAllowShrinking::No);
            scratch.colors.SetNum(count,EAllowShrinking::No);
            scratch.uv.SetNum(paint?count:0,EAllowShrinking::No);
            const auto* input=vertices.GetData();
            const auto* originals=rest.GetData();
            auto* positions=scratch.p.GetData();
            auto* normals=scratch.n.GetData();
            auto* tangents=scratch.tangents.GetData();
            auto* colors=scratch.colors.GetData();
            auto* paintUV=scratch.uv.GetData();
            const bool parallel=!forceSerial && count>=3*verticesPerRange;
            const int32 rangeSize=parallel?verticesPerRange:count;
            const int32 rangeCount=FMath::DivideAndRoundUp(count,rangeSize);
            ranges.SetNum(rangeCount,EAllowShrinking::No);
            auto* results=ranges.GetData();
            // Workers read stable vertex data and write disjoint scratch ranges.
            // Access to meshes and the render update stay on the game thread.
            const auto deformRange=[&](int32 range){
                FRangeResult result{};
                const int32 begin=range*rangeSize;
                const int32 end=begin+FMath::Min(rangeSize,count-begin);
                for(int32 j=begin;j<end;j++){
                    const auto& v=input[j];
                    const V p=v.Position;
                    const V raw=originals[j].Position;
                    V n=v.Normal;
                    auto tangent=v.Tangent;
                    FColor tint=v.Color;
                    if(paint)paintUV[j]={(raw.X+.79*raw.Y)/96.,(raw.Z+.026*raw.X)/64.};
                    if(bulb && std::abs(raw.Y)>13.)
                        tint.B=uint8(FMath::RoundToInt(255.*flux[lampOffset+(raw.Y>0.)]));
                    const auto bend=crush.deform(p.X,p.Y,p.Z);
                    V shift(bend.dx,bend.dy,bend.dz);
                    // Only the remaining crush space is available on repeated
                    // contacts. Use one field for paint, stripes and lamp covers.
                    const double remaining=shift.IsZero()?0.:sat(1.-(p-raw).Size()/crush.limit);
                    shift*=remaining;
                    if(shift.SizeSquared()>1.e-7){
                        result.points++;
                        result.deepest=FMath::Max(result.deepest,shift.Size());
                        // Transport the original smooth tangent frame with the
                        // local gradient. Preserve split normals at UV seams.
                        const auto transport=[&](V axis){
                            const V q=p+axis*.06;
                            const auto b=crush.deform(q.X,q.Y,q.Z);
                            return axis*.06+V(b.dx,b.dy,b.dz)*remaining-shift;
                        };
                        const V u=transport(tangent.TangentX);
                        const V w=transport(n^tangent.TangentX);
                        const V face=(u^w).GetSafeNormal(1.e-15,n);
                        if((face|n)>.05)n=face;
                        tangent.TangentX=(u-n*(u|n)).GetSafeNormal(1.e-15,tangent.TangentX);
                        if(paint)tint.B=FMath::Min(tint.B,uint8(FMath::RoundToInt(255.*(1.-bend.abrasion))));
                    }
                    positions[j]=p+shift;
                    normals[j]=n;
                    tangents[j]=tangent;
                    colors[j]=tint;
                }
                results[range]=result;
            };
            if(parallel){
                // Leave worker capacity for rendering and audio on large sections.
                const int32 minRangesPerWorker=FMath::DivideAndRoundUp(rangeCount,6);
                ParallelForTemplate(TEXT("JingDrive deform panel"),rangeCount,minRangesPerWorker,
                                    deformRange,EParallelForFlags::Unbalanced);
            }else deformRange(0);
            for(const auto& range:ranges){
                points+=range.points;
                deepest=FMath::Max(deepest,range.deepest);
            }
            mesh->UpdateMeshSection(i,scratch.p,scratch.n,empty,scratch.uv,empty,empty,
                                    scratch.colors,scratch.tangents);
            updated++;
        }
    }
    UE_LOG(LogTemp,Display,TEXT("JD dent hull=%d xy=(%.2f,%.2f) dv=%.2f sections=%d moved=%d peak=%.2fcm light=%.2f/%.2f/%.2f/%.2f | game thread %.2f ms"),
           HullId,localX,localY,deltaV,updated,points,deepest,
           flux[0],flux[1],flux[2],flux[3],(FPlatformTime::Seconds()-began)*1000.);
}

void FCarArt::Repair()
{
    if(!DamageArt)return;
    const double began=FPlatformTime::Seconds();
    jdcar::Section scratch;
    const TArray<FVector2D> empty;
    for(const auto& part:DamageArt->Parts){
        auto* mesh=part.Mesh.Get();
        if(!mesh)continue;
        const auto* section=mesh->GetProcMeshSection(part.Section);
        const int32 count=part.Rest.Num();
        if(!section || section->ProcVertexBuffer.Num()!=count)continue;
        scratch.p.Reset(count);scratch.n.Reset(count);
        scratch.tangents.Reset(count);scratch.colors.Reset(count);
        for(int32 j=0;j<count;j++){
            const auto& v=part.Rest[j];
            scratch.p.Add(v.Position);scratch.n.Add(FVector(v.Normal));
            scratch.tangents.Emplace(FVector(v.Tangent),section->ProcVertexBuffer[j].Tangent.bFlipTangentY);
            scratch.colors.Add(v.Color);
        }
        mesh->UpdateMeshSection(part.Section,scratch.p,scratch.n,empty,scratch.colors,scratch.tangents);
    }
    const int32 restored=DamageArt->Parts.Num();
    DamageArt.Reset();
    UpdateBeams(float(jdcar::ease((LastNight-.18f)/.72f)));
    UE_LOG(LogTemp,Display,TEXT("JD repair hull=%d restored=%d | game thread %.2f ms"),
           HullId,restored,(FPlatformTime::Seconds()-began)*1000.);
}
