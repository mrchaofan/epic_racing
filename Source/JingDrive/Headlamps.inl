// Included inside jdcar. Local centimetres, from the JD01 lamp apertures.
// x is just in front of the lens / bumper, y and z are measured from the
// vehicle origin. Only the front optic gets the radiance map: several donors
// share their lamp slot with fog lights, repeaters and trim.
struct BeamMount
{
    double x,y,z,width,height;
    bool halogen;
    // Optional shared cross-car hinge. Local X and Z, then opening angle.
    double hingeX=0., hingeZ=0., lift=0.;
};
static constexpr BeamMount LowBeamMounts[]={
    {197.,60.95,65.13,14.6,12.,false},  // E46 outer projector
    {204.,61.,65.6,31.,13.,false},
    {177.,65.3,68.1,19.7,19.4,true},
    {183.,61.6,69.61,20.6,14.,true,150.,70.5,35.},  // RX-7 FD
    {209.,59.,56.4,25.,16.,true},
    {195.,59.6,69.84,20.8,12.4,true,153.,69.4,31.}, // NSX NA1
    {173.,49.85,73.55,15.3,15.3,true},
    {204.,78.8,67.8,17.,15.4,true},
    {210.,62.,57.3,28.,9.8,false},
    {207.,59.,71.1,33.,15.,false},
    {219.,73.,67.7,16.5,16.5,false},
    {170.,65.,54.8,11.,11.,true}
};

// Each aperture gets its own full UV range. The same transform is used for
// both sides, from the grille to the outer edge and from top to bottom.
static FVector2D coverUV(const V& p,double inside,double outside,double bottom,double top)
{
    return {FMath::Clamp((FMath::Abs(p.Y)-inside)/(outside-inside),.002,.998),
            FMath::Clamp((top-p.Z)/(top-bottom),.002,.998)};
}

static UTexture2D* headlampMap(const TCHAR* kind,bool normal=false)
{
    const FString name=FString(TEXT("T_JDBeam"))+kind+(normal?TEXT("N"):TEXT(""));
    const FString path=FString::Printf(TEXT("/Game/Art/%s.%s"),*name,*name);
    return LoadObject<UTexture2D>(nullptr,*path,nullptr,LOAD_NoWarn);
}

static void prepareHeadlamps(Factory& f,bool e46)
{
    if(e46){
        // The face keeps the original E46 albedo, roughness and micro normal.
        // Only the blue channel changes, carrying an arc and diffraction halo.
        if(auto* mask=headlampMap(TEXT("Projector")))
            f.material[E46Projector]->SetTextureParameterValue(TEXT("Surface"),mask);
        return;
    }
    auto* finish=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDE46Finish.M_JDE46Finish"),nullptr,LOAD_NoWarn);
    const int model=f.model;
    const bool halogen=LowBeamMounts[model].halogen;
    const bool square=model==3 || model==5;
    const bool compound=model==1 || model==4 || model==8 || model==9;
    const TCHAR* kind=square?TEXT("Halogen"):compound?TEXT("BiLens"):TEXT("Round");
    auto* optic=headlampMap(kind);
    if(!optic)optic=headlampMap(TEXT("Lens"));
    if(!finish || !optic)return;
    auto* lens=MID::Create(finish,f.owner);
    f.material[Dipped]=lens;
    lens->SetTextureParameterValue(TEXT("Surface"),optic);
    if(auto* normal=headlampMap(kind,true))lens->SetTextureParameterValue(TEXT("MicroNormal"),normal);
    lens->SetScalarParameterValue(TEXT("Roughness"),compound?.177f:.198f);
    lens->SetScalarParameterValue(TEXT("Metallic"),.608f);
    lens->SetScalarParameterValue(TEXT("CoatRoughness"),.094f);
    lens->SetScalarParameterValue(TEXT("SkyReflection"),f.hero?.152f:.221f);
    lens->SetScalarParameterValue(TEXT("Relief"),compound?.48f:.59f);
    color(lens,halogen?C(.805,.68,.478):C(.698,.756,.798));
    // Only individual player and opponent bodies get the second surface.
    // Non-hero shells retain their original number of material batches.
    if(!f.hero || model==0)return;
    auto* glass=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDOpticalCover.M_JDOpticalCover"),nullptr,LOAD_NoWarn);
    if(!glass)glass=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDE46Glass.M_JDE46Glass"),nullptr,LOAD_NoWarn);
    if(!glass)return;
    auto* cover=MID::Create(glass,f.owner);
    f.material[FrontCover]=cover;
    cover->SetScalarParameterValue(TEXT("TintDensity"),compound?.109f:.129f);
    cover->SetScalarParameterValue(TEXT("Detail"),compound?.84f:1.16f);
    cover->SetScalarParameterValue(TEXT("EdgeTint"),compound?.86f:.74f);
    cover->SetVectorParameterValue(TEXT("Reflectance"),C(.691,.77,.84));
}

// The housing stays inside its measured contour, including when a pop-up
// lamp rotates. A separate thin exterior follows the donor's visible face.
// Do not copy ancillary bulbs and trim sharing the same source material.
static void layerHeadlamp(Factory& f,Section& source,Section& glass,
                          int32 baseVertex,int32 first,const FQuat& raised,const V& pivot)
{
    const auto& lamp=LowBeamMounts[f.model];
    const V forward=raised.UnrotateVector(X),up=raised.UnrotateVector(Z);
    const bool layered=f.material[FrontCover]!=nullptr;
    const int32 shift=glass.p.Num()-baseVertex;
    const double depth=f.model==6?.082:f.model==5?.41:.68;
    for(int32 i=baseVertex;i<source.p.Num();++i){
        V& p=source.p[i];
        const V n=source.n[i],axis=p.Y<0.?-Y:Y;
        V tangent=(axis-n*(n|axis)).GetSafeNormal();
        if(tangent.IsNearlyZero())tangent=axis;
        source.tangents[i]=FProcMeshTangent(tangent,((n^tangent)|up)>0.);
        if(!layered)continue;
        const V deployed=pivot+raised.RotateVector(p-pivot);
        const double u=(FMath::Abs(deployed.Y)-lamp.y)*2./lamp.width;
        const double v=(deployed.Z-lamp.z)*2./lamp.height;
        const double centre=sat(1.-u*u-v*v);
        // Preserve shallow clearances inside the MX-5 sealed beam.
        glass.p.Add(p+forward*(.125+.137*centre)+n*.055);
        glass.n.Add(n);
        glass.tangents.Add(source.tangents[i]);
        glass.uv.Add(source.uv[i]);
        p-=forward*(depth*centre);
    }
    if(!layered)return;
    for(int32 i=first;i<source.tris.Num();i+=3){
        const int32 a=source.tris[i],b=source.tris[i+1],c=source.tris[i+2];
        const V average=(source.n[a]+source.n[b]+source.n[c]).GetSafeNormal();
        const V centre=(glass.p[a+shift]+glass.p[b+shift]+glass.p[c+shift])/3.;
        const V point=pivot+raised.RotateVector(centre-pivot);
        if(FMath::Abs(FMath::Abs(point.Y)-lamp.y)>.63*lamp.width ||
           FMath::Abs(point.Z-lamp.z)>.63*lamp.height)continue;
        if((average|forward)+.43*(point.Y<0.?-average.Y:average.Y)<.10)continue;
        glass.tris.Append({a+shift,b+shift,c+shift});
    }
    if(glass.tris.IsEmpty())glass=Section();
    UE_LOG(LogTemp,Display,TEXT("JD optical cover car %d, %d triangles"),f.model,glass.tris.Num()/3);
}

static USpotLightComponent* lowBeam(Factory& f, const BeamMount& lamp, double side,
                                    UMaterialInterface* pattern)
{
    auto* light=mount<USpotLightComponent>(f.owner,f.root,side<0?TEXT("LeftLowBeam"):TEXT("RightLowBeam"),
                                          V(lamp.x,side*lamp.y,lamp.z));
    light->SetAffectTranslucentLighting(false);
    light->SetCastShadows(true);
    light->ShadowResolutionScale=.35f;
    light->SetShadowBias(.42f);
    light->SetUseInverseSquaredFalloff(true);
    light->SetIntensityUnits(ELightUnits::Candelas);
    light->SetIntensity(0.f);
    light->SetLightColor(lamp.halogen?C(1.,.761,.492):C(1.,.947,.84));
    light->SetAttenuationRadius(6600.f);
    light->SetSourceRadius(3.6f);
    light->SetSoftSourceRadius(5.2f);
    light->SetInnerConeAngle(pattern?18.f:4.f);
    light->SetOuterConeAngle(pattern?30.f:18.f);
    if(pattern){
        light->SetLightFunctionMaterial(pattern);
        light->SetLightFunctionScale(V::OneVector);
        light->SetLightFunctionFadeDistance(12500.f);
        light->SetLightFunctionDisabledBrightness(.003f);
    }else{
        // An unmasked fallback must never use the projected light's peak intensity.
        light->SetRelativeRotation(FRotator(-7.,side*2.,0.));
    }
    light->SetVisibility(false);
    light->RegisterComponent();
    return light;
}

// Wide near field of each dipped beam. The long-throw distribution by itself
// leaves too little incident light at grazing incidence on dark, rough asphalt.
// Use a soft range falloff so the first metre does not turn into a hot disk.
static USpotLightComponent* nearBeam(Factory& f,const BeamMount& lamp,double side)
{
    auto* light=mount<USpotLightComponent>(f.owner,f.root,side<0?TEXT("LeftNearBeam"):TEXT("RightNearBeam"),
                                          V(lamp.x,side*lamp.y,lamp.z));
    light->SetRelativeRotation(FRotator(-6.7,side*3.4,0.));
    light->SetAffectTranslucentLighting(false);
    light->SetCastShadows(false);
    light->SetUseInverseSquaredFalloff(false);
    light->SetIntensityUnits(ELightUnits::Unitless);
    light->SetLightFalloffExponent(2.35f);
    light->SetIntensity(0.f);
    light->SetLightColor(lamp.halogen?C(1.,.755,.514):C(.856,.928,1.));
    light->SetAttenuationRadius(3740.f);
    light->SetSourceRadius(4.8f);
    light->SetSoftSourceRadius(8.f);
    light->SetSpecularScale(.46f);
    light->SetInnerConeAngle(7.f);
    light->SetOuterConeAngle(26.f);
    light->SetVisibility(false);
    light->RegisterComponent();
    return light;
}
