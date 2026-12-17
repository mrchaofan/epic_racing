// Included in jd_city. Light positions are authored with the fixtures, in
// metres. Only the small set selected below ever becomes an Unreal light.
constexpr uint32 AmberGate=0xc34624, PaperPane=0x49626c, ShopLED=0xffeed1,
                 IceLED=0xe2f2fc, CampusLogo=0xe05912, NeonWhite=0xe3dfd2,
                 SignalRed=0xab291d, ServiceLED=0x57f2be;
struct NightRig {
    struct Source {
        FVector origin;
        FLinearColor colour;
        float candela,radius,weight;
        int32 spillVertex=INDEX_NONE;
        bool enabled=true,groundSpill=true;
    };
    struct Slot {
        TWeakObjectPtr<UPointLightComponent> light;
        int index=-1;
        float amount=0.f;
    };
    struct Channel {
        TWeakObjectPtr<UMaterialInstanceDynamic> material;
        float day,night;
        bool tint;
    };
    static constexpr int Limit=20;
    TWeakObjectPtr<AActor> district;
    TWeakObjectPtr<UProceduralMeshComponent> spill;
    TArray<Source> sources;
    TArray<Channel> channels;
    Slot slots[Limit];
    float previous=-1.f;
    FVector lastViewer=FVector::ZeroVector;
    void add(FVector p,uint32 colour,float power,float radius,float priority=1.f,bool groundSpill=true){
        sources.Add({p*100.,FLinearColor::FromSRGBColor(FColor(
            uint8(colour>>16),uint8(colour>>8),uint8(colour),255)),power,radius*100.f,priority,
            INDEX_NONE,true,groundSpill});
    }
    void street(FVector p){
        add(p,p.X>150. && p.Y< -970. ? 0xe3f2ff:0xffdea9,268.f,19.7f,1.36f);
    }
    void disable(int32 index,const FVector& base){
        auto& src=sources[index];
        src.enabled=false;
        lastViewer+=FVector(20000.);
        auto* mesh=spill.Get();
        const auto* section=mesh?mesh->GetProcMeshSection(0):nullptr;
        if(!section || src.spillVertex==INDEX_NONE)return;
        TArray<FVector> positions;
        positions.Reserve(section->ProcVertexBuffer.Num());
        for(int i=0;i<section->ProcVertexBuffer.Num();++i)
            positions.Add(i>=src.spillVertex && i<src.spillVertex+4?base:section->ProcVertexBuffer[i].Position);
        mesh->UpdateMeshSection(0,positions,{},{},{},{});
    }
    void paint(UMaterialInstanceDynamic* mat,uint32 rgb){
        float day=0.f,power=0.f;
        switch(rgb) {
        case Warm: day=2.2f;power=9.f;break;
        case IceLED: case ShopLED: day=1.1f;power=24.f;break;
        case AmberGate: power=5.f;break;
        case PaperPane: power=1.02f;break;
        case CampusLogo: case NeonWhite: power=3.8f;break;
        case SignalRed: power=18.f;break;
        case ServiceLED: day=.72f;power=5.8f;break;
        default: return;
        }
        mat->SetScalarParameterValue(TEXT("Emission"),day);
        channels.Add({mat,day,power,rgb==PaperPane});
    }
    // Each batch retains its dynamic material. There is no per-building or
    // per-window component and no material enumeration during gameplay.
    void bind(AActor* owner){
        district=owner;
        TInlineComponentArray<UProceduralMeshComponent*> meshes(owner);
        TMap<FName,UMaterialInstanceDynamic*> surfaces;
        for(auto* mesh:meshes)for(int k=0;k<mesh->GetNumMaterials();k++){
            auto* base=mesh->GetMaterial(k);
            if(!base)continue;
            const FName name=base->GetFName();
            if(name!=TEXT("M_JDCStore") && name!=TEXT("M_JDCGlass") && name!=TEXT("M_JDCSign") &&
               name!=TEXT("M_JDWangjing") && name!=TEXT("M_JD798Print") && name!=TEXT("M_JDCafePrint"))continue;
            auto*& mat=surfaces.FindOrAdd(name);
            if(!mat){
                mat=UMaterialInstanceDynamic::Create(base,owner);
                channels.Add({mat,-1.f,1.f,false});
            }
            mesh->SetMaterial(k,mat);
        }
        UE_LOG(LogTemp,Display,TEXT("JD city lighting: %d fixture sites, %d material channels, %d local light slots"),
            sources.Num(),channels.Num(),Limit);
    }
    static float fade(float x){
        x=FMath::Clamp(x,0.f,1.f);
        return x*x*(3.f-2.f*x);
    }
    void update(AActor* owner,float darkness,const FVector& eye){
        const float dial=fade(darkness);
        const bool changed=!FMath::IsNearlyEqual(dial,previous,1.e-5f);
        if(!changed && (dial<=0.f || FVector::DistSquared(eye,lastViewer)<100.*100.))return;
        lastViewer=eye;
        if(changed && (previous<=0.f || dial<=0.f) && spill.IsValid())
            spill->SetVisibility(dial>0.f);
        previous=dial;
        if(changed)for(const Channel& c:channels)if(auto* mat=c.material.Get()){
            if(c.day<0.f)mat->SetScalarParameterValue(TEXT("CityNight"),dial);
            else{
                mat->SetScalarParameterValue(TEXT("Emission"),FMath::Lerp(c.day,c.night,dial));
                if(c.tint)mat->SetVectorParameterValue(TEXT("Color"),FMath::Lerp(
                    FLinearColor(.067f,.122f,.15f),FLinearColor(.71f,.344f,.127f),dial));
            }
        }
        // Rank in true 3D for the aerial survey camera. Scale distance only
        // for spill priority. The first excluded light defines a continuous
        // fade-out radius, so two sources swap slots at zero intensity.
        struct Pick { int index; float distance; };
        TArray<Pick,TInlineAllocator<128>> best;
        constexpr float far2=10500.f*10500.f;
        if(dial>0.f)for(int i=0;i<sources.Num();i++){
            const Source& src=sources[i];
            if(!src.enabled)continue;
            const float distance=float(FVector::DistSquared(eye,src.origin))/(src.weight*src.weight);
            if(distance<far2)best.Add({i,distance});
        }
        best.Sort([](const Pick& a,const Pick& b){return a.distance<b.distance;});
        const float cutoff=best.Num()>Limit ? best[Limit].distance:far2;
        const int count=FMath::Min(Limit,best.Num());
        for(auto& slot:slots){
            if(slot.index<0)continue;
            bool keep=false;
            for(int i=0;i<count;i++)if(best[i].index==slot.index){keep=true;break;}
            if(!keep){
                if(auto* light=slot.light.Get())light->SetVisibility(false);
                slot.index=-1;
            }
        }
        for(int i=0;i<count;i++){
            const auto& src=sources[best[i].index];
            const float strength=dial*fade((1.f-best[i].distance/FMath::Max(1.f,cutoff))/.71f);
            Slot* chosen=nullptr;
            for(auto& slot:slots)if(slot.index==best[i].index){chosen=&slot;break;}
            if(!chosen)for(auto& slot:slots)if(slot.index<0){chosen=&slot;break;}
            if(!chosen)continue;
            auto* light=chosen->light.Get();
            if(!light){
                light=NewObject<UPointLightComponent>(owner);
                light->SetupAttachment(owner->GetRootComponent());
                light->SetMobility(EComponentMobility::Movable);
                light->SetAffectTranslucentLighting(false);
                light->SetIntensityUnits(ELightUnits::Candelas);
                light->SetCastShadows(false);
                light->SetVisibility(false);
                light->SetSourceRadius(14.f);
                light->SetSpecularScale(.58f);
                owner->AddInstanceComponent(light);
                light->RegisterComponent();
                chosen->light=light;
            }
            if(chosen->index!=best[i].index){
                light->SetWorldLocation(src.origin);
                light->SetLightColor(src.colour);
                light->SetAttenuationRadius(src.radius);
                chosen->index=best[i].index;
                chosen->amount=-1.f;
            }
            const float power=src.candela*strength;
            if(!FMath::IsNearlyEqual(power,chosen->amount,.002f)){
                light->SetIntensity(power);
                light->SetVisibility(power>.002f);
                chosen->amount=power;
            }
        }
    }
};
// Weak references let simultaneous editor worlds use independent night
// states. Discard stale registries on the next district creation.
static TArray<NightRig> NightRigs;
