// The intact street keeps its instancing. Only a struck fixture gets a
// movable root, using the same parts and materials as the upright fixture.
struct PropRig {
    struct Part {
        TWeakObjectPtr<UInstancedStaticMeshComponent> mesh;
        int32 index;
    };
    struct Span {
        int32 firstVertex=0,vertices=0,firstIndex=0,indices=0;
    };
    struct Fixture {
        FVector base;
        double height,mass,restAngle,throwScale;
        TArray<Part,TInlineAllocator<8>> parts;
        TArray<int32,TInlineAllocator<2>> lights;
        TWeakObjectPtr<UProceduralMeshComponent> canopy;
        TWeakObjectPtr<AActor> debris;
        Span crown[2];
        double peakLift=0.;
        bool down=false,settled=false;
    };
    static constexpr double gravity=9.81,landingSpeedShare=.55;
    struct Fall {
        int32 fixture;
        FVector direction,axis;
        double horizontalSpeed,upwardSpeed,airTime,slideTime,restAngle,groundOffset,lastUpdate;
        double age=0.;
    };
    struct GroundLimit {
        FVector direction;
        double minimumHeight,angle;
        void include(const FVector& relative){
            // The released footing can embed. Upper branches and lamp heads
            // come to rest as the leading part reaches the ground.
            const double ahead=FVector::DotProduct(relative,direction);
            if(relative.Z>minimumHeight && ahead>0.)angle=std::min(angle,std::atan2(relative.Z,ahead));
        }
    };
    TWeakObjectPtr<AActor> district;
    TArray<Fixture> fixtures;
    TMap<const UPrimitiveComponent*,TMap<int32,int32>> colliders;
    TArray<Fall> falling;

    static double ground(const FVector& position){
        const jd::Node p{position.X*.01,position.Y*.01};
        return 100.*(jd::height(p.x,p.y)+jd::stepSupport(p));
    }

    static void moveCrown(const Fixture& prop,AActor* actor,USceneComponent* root,GroundLimit& limit) {
        auto* source=prop.canopy.Get();
        if(!source)return;
        auto* copy=NewObject<UProceduralMeshComponent>(actor);
        copy->SetupAttachment(root);
        copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        copy->SetCanEverAffectNavigation(false);
        for(int section=0;section<2;++section){
            const auto& range=prop.crown[section];
            const auto* original=source->GetProcMeshSection(section);
            if(!original || range.vertices==0)continue;
            TArray<FVector> vertices,normals,remaining;
            TArray<FVector2D> uv;
            TArray<FProcMeshTangent> tangents;
            TArray<int32> indices;
            vertices.Reserve(range.vertices); normals.Reserve(range.vertices);
            uv.Reserve(range.vertices); tangents.Reserve(range.vertices);
            for(int i=range.firstVertex;i<range.firstVertex+range.vertices;++i){
                const auto& vertex=original->ProcVertexBuffer[i];
                const FVector point=vertex.Position-prop.base;
                vertices.Add(point);
                limit.include(point);
                normals.Add(vertex.Normal);uv.Add(vertex.UV0);tangents.Add(vertex.Tangent);
            }
            indices.Reserve(range.indices);
            for(int i=range.firstIndex;i<range.firstIndex+range.indices;++i)
                indices.Add(int32(original->ProcIndexBuffer[i])-range.firstVertex);
            copy->CreateMeshSection(section,vertices,indices,normals,uv,{},tangents,false);
            copy->SetMaterial(section,source->GetMaterial(section));
            remaining.Reserve(original->ProcVertexBuffer.Num());
            for(int i=0;i<original->ProcVertexBuffer.Num();++i)
                remaining.Add(i>=range.firstVertex && i<range.firstVertex+range.vertices?
                    prop.base:original->ProcVertexBuffer[i].Position);
            // Keep the region and its neighbouring trees in the same section.
            source->UpdateMeshSection(section,remaining,{},{},{},{});
        }
        actor->AddInstanceComponent(copy);
        copy->RegisterComponent();
    }

    bool strike(int32 index,const FVector& impulse,NightRig& lights) {
        if(!fixtures.IsValidIndex(index) || !district.IsValid())return false;
        auto& prop=fixtures[index];
        if(prop.down)return false;
        const FVector direction=impulse.GetSafeNormal2D();
        if(direction.IsNearlyZero())return false;
        auto* world=district->GetWorld();
        FActorSpawnParameters spawn;
        spawn.Owner=district.Get();
        auto* actor=world->SpawnActor<AActor>(AActor::StaticClass(),FVector::ZeroVector,FRotator::ZeroRotator,spawn);
        if(!actor)return false;
        auto* root=NewObject<USceneComponent>(actor);
        actor->SetRootComponent(root);
        root->SetMobility(EComponentMobility::Movable);
        root->RegisterComponent();
        actor->SetActorLocation(prop.base);
        GroundLimit limit{direction,prop.height*24.,prop.restAngle};
        TMap<UInstancedStaticMeshComponent*,UInstancedStaticMeshComponent*> copies;
        for(const auto& part:prop.parts){
            auto* source=part.mesh.Get();
            FTransform upright;
            if(!source || !source->GetInstanceTransform(part.index,upright,true))continue;
            auto*& copy=copies.FindOrAdd(source);
            if(!copy){
                copy=NewObject<UInstancedStaticMeshComponent>(actor);
                copy->SetupAttachment(root);
                copy->SetMobility(EComponentMobility::Movable);
                copy->SetStaticMesh(source->GetStaticMesh());
                copy->SetMaterial(0,source->GetMaterial(0));
                copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                copy->SetCanEverAffectNavigation(false);
                copy->SetCastShadow(source->CastShadow);
                actor->AddInstanceComponent(copy);
            }
            FTransform local=upright;
            local.AddToTranslation(-prop.base);
            copy->AddInstance(local);
            const FBox bounds=source->GetStaticMesh()->GetBounds().GetBox();
            for(int corner=0;corner<8;++corner){
                const FVector point(corner&1?bounds.Max.X:bounds.Min.X,corner&2?bounds.Max.Y:bounds.Min.Y,
                    corner&4?bounds.Max.Z:bounds.Min.Z);
                limit.include(local.TransformPosition(point));
            }
            // Zero scale terminates this instance's Chaos body and preserves
            // the indices of every other object in the source batch.
            upright.SetScale3D(FVector::ZeroVector);
            source->UpdateInstanceTransform(part.index,upright,true,false,true);
        }
        for(const auto& pair:copies){
            pair.Key->MarkRenderStateDirty();
            pair.Value->RegisterComponent();
        }
        moveCrown(prop,actor,root,limit);
        for(int32 lamp:prop.lights)lights.disable(lamp,prop.base);
        prop.down=true;
        prop.debris=actor;
        // A short projected toss, with the heavier-looking fixtures moving less.
        const double impact=impulse.Size2D()/prop.mass;
        const double size=1./std::sqrt(.90+.25*prop.height);
        double horizontal=std::clamp(.85*impact+.9,1.2,10.5)*size*prop.throwScale;
        const double upward=std::clamp(.30*impact+.76,.76,4.)*std::sqrt(size*prop.throwScale);
        const double airTime=2.*upward/gravity;
        const double slideTime=.34+std::min(.035*impact,.31);
        const double range=horizontal*(airTime+.5*landingSpeedShare*slideTime)*100.;
        const FVector traceStart=prop.base+FVector(0.,0.,55.);
        FHitResult obstacle;
        if(world->SweepSingleByChannel(obstacle,traceStart,traceStart+direction*range,FQuat::Identity,
            ECC_WorldStatic,FCollisionShape::MakeSphere(16.f))){
            horizontal*=std::max(0.,double(obstacle.Time)-6./range);
        }
        falling.Add({index,direction,FVector::CrossProduct(FVector::UpVector,direction),horizontal,upward,
            airTime,slideTime,limit.angle,prop.base.Z-ground(prop.base),world->GetTimeSeconds()});
        return true;
    }

    void tick(double now) {
        for(int i=falling.Num()-1;i>=0;--i){
            auto& fall=falling[i];
            auto& prop=fixtures[fall.fixture];
            auto* actor=prop.debris.Get();
            if(!actor){falling.RemoveAtSwap(i);continue;}
            fall.age+=std::clamp(now-fall.lastUpdate,0.,.125);
            fall.lastUpdate=now;
            const double air=std::min(fall.age,fall.airTime);
            const double onGround=std::clamp(fall.age-fall.airTime,0.,fall.slideTime);
            const double landing=onGround/fall.slideTime,launch=air/fall.airTime;
            const double distance=fall.horizontalSpeed*(air+landingSpeedShare*onGround*(1.-.5*landing));
            const double lift=100.*std::max(0.,fall.age<fall.airTime?
                air*(fall.upwardSpeed-.5*gravity*air):onGround*(.33*fall.upwardSpeed-.5*gravity*onGround));
            const double tilt=fall.restAngle*(.84*launch*(1.24-.24*launch)+.16*landing*(2.-landing));
            FVector position=prop.base+fall.direction*(100.*distance);
            const double floor=ground(position)+fall.groundOffset;
            position.Z=floor+lift;
            actor->SetActorLocationAndRotation(position,FQuat(fall.axis,tilt));
            prop.peakLift=std::max(prop.peakLift,actor->GetActorLocation().Z-floor);
            if(onGround>=fall.slideTime){
                prop.settled=true;
                falling.RemoveAtSwap(i);
            }
        }
    }
};
static TArray<PropRig> PropRigs;
