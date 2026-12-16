// Included after Factory inside jdcar. Only the true brake-lamp slots receive
// the emitter. Several donors also use Tail on badges, trim and reflectors.
static void prepareTailOptics(Factory& f)
{
    if(f.model==6)return; // NA has its own multi-region rear lamp and high stop.
    auto* core=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDTailCore.M_JDTailCore"),nullptr,LOAD_NoWarn);
    auto* cover=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDTailGlass.M_JDTailGlass"),nullptr,LOAD_NoWarn);
    if(!core || !cover)return;
    auto layer=[&](Finish slot,const TCHAR* which,bool clear){
        auto image=[&](bool normal){
            const FString key=FString(TEXT("T_JDTail"))+which+(normal?TEXT("N"):TEXT(""));
            const FString path=FString::Printf(TEXT("/Game/Art/%s.%s"),*key,*key);
            return LoadObject<UTexture2D>(nullptr,*path,nullptr,LOAD_NoWarn);
        };
        auto* map=image(false);
        auto* bump=image(true);
        if(!map || !bump)return false;
        auto* m=MID::Create(core,f.owner);
        m->SetTextureParameterValue(TEXT("Surface"),map);
        m->SetTextureParameterValue(TEXT("MicroNormal"),bump);
        m->SetVectorParameterValue(TEXT("Reflector"),clear?C(.74,.75,.795):C(.502,.0074,.008));
        m->SetVectorParameterValue(TEXT("Emitter"),clear?C(.99,.898,.712):C(1.,.013,.005));
        m->SetScalarParameterValue(TEXT("Metallic"),clear?.52f:.17f);
        m->SetScalarParameterValue(TEXT("Relief"),clear?.37f:.26f);
        m->SetScalarParameterValue(TEXT("Flux"),clear?1.06f:.89f);
        f.material[slot]=m;
        return true;
    };
    if(!layer(Stop,f.model==0?TEXT("Stop"):f.model==1?TEXT("Ring"):TEXT("Fleet"),false))return;
    if(f.model==0 && f.material[E46Reverse]){
        layer(E46Clear,TEXT("Clear"),true);
        layer(E46Reverse,TEXT("Clear"),true);
    }
    auto* glazing=MID::Create(cover,f.owner);
    f.material[TailCover]=glazing;
    if(f.hero)f.probes.Emplace(glazing);
}

static void layerTailOptics(Factory& f,const FString& name,uint32 finish,Section& src,
                            int32 baseVertex,int32 first)
{
    if(!f.material[TailCover])return;
    if(f.model==0){
        if(name!=TEXT("RearOptics") || (finish!=Stop && finish!=E46Clear && finish!=E46Reverse))return;
    }else if(name!=TEXT("Taillights") || finish!=Stop)return;
    const bool glazed=f.hero;
    auto& glass=f[TailCover];
    const int32 offset=glass.p.Num()-baseVertex;
    const bool clear=finish!=Stop;
    for(int32 i=baseVertex;i<src.p.Num();i++){
        const auto& p=src.p[i];
        const auto& n=src.n[i];
        const double y=FMath::Abs(p.Y),side=p.Y<0.?-1.:1.;
        const double curve=f.model==0?0.:.21;
        const double arc=y+curve*(p.X+200.);
        // The two E46 lamp halves share one registered centimetre atlas.
        // The outer R35 red stop is physically circular. A continuous metric
        // pitch is used on strips and wrap-around lamps in the remaining fleet.
        if(f.model==0)src.uv[i]={(y-34.)/44.,(92.-p.Z)/22.};
        else if(f.model==1)src.uv[i]={.5+(y-63.225)/18.63,.5+(84.555-p.Z)/18.63};
        else src.uv[i]={arc/15.6,(106.-p.Z)/10.4};
        const V axis(curve,side,0.);
        V tangent=(axis-n*(n|axis)).GetSafeNormal();
        if(tangent.IsNearlyZero())tangent=Y*side;
        src.tangents[i]=FProcMeshTangent(tangent,((n^tangent)|Z)>0.);
        // Traffic keeps the faceted solid core but has no translucent pass.
        if(!glazed)continue;
        const V face=(-X+Y*(side*.71*ease((y-56.)/18.))).GetSafeNormal();
        glass.p.Add(p+face*.128+n*.061);
        glass.n.Add(n);
        glass.tangents.Add(src.tangents[i]);
        glass.uv.Emplace((y+.22*(p.X+217.))/14.,(105.-p.Z)/7.);
        glass.colors.Add(clear?FColor(210,225,240,255):FColor(228,101,87,255));
    }
    if(!glazed)return;
    for(int32 i=first;i<src.tris.Num();i+=3){
        const int32 a=src.tris[i],b=src.tris[i+1],c=src.tris[i+2];
        const V average=(src.n[a]+src.n[b]+src.n[c]).GetSafeNormal();
        const double outward=src.p[a].Y<0.?-average.Y:average.Y;
        if(-average.X+.56*outward<.13)continue;
        glass.tris.Append({a+offset,b+offset,c+offset});
    }
}
