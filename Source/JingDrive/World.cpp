#include "Driver.h"
#include "City.h"
#include "Engine/World.h"
#include "Engine/TextureCube.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Components/StaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "GameFramework/PlayerStart.h"

AJDMode::AJDMode(){
    DefaultPawnClass=AJDDriver::StaticClass();
    PlayerControllerClass=AJDPilot::StaticClass();
    GameStateClass=AJDState::StaticClass();

}
void AJDMode::StartPlay(){
    District=GetWorld()->SpawnActor<AActor>();
    auto* Root=NewObject<USceneComponent>(District);
    Root->SetMobility(EComponentMobility::Static);District->SetRootComponent(Root);Root->RegisterComponent();
    Sun=NewObject<UDirectionalLightComponent>(District);
    Sun->SetupAttachment(Root);Sun->SetMobility(EComponentMobility::Movable);
    Sun->SetRelativeRotation(FRotator(-29.,-57.,0));
    Sun->SetAtmosphereSunLight(true);
    Sun->SetForwardShadingPriority(2);
    Sun->SetIntensity(8.45f);
    Sun->SetLightColor(FLinearColor(1,.834,.655));
    Sun->SetLightSourceAngle(1.15f);
    Sun->SetShadowBias(.37f);
    Sun->ContactShadowLength=.022f;
    Sun->SetDynamicShadowDistanceMovableLight(16500.f);Sun->SetDynamicShadowCascades(3);
    Sun->RegisterComponent();
    auto* Atmosphere=NewObject<USkyAtmosphereComponent>(District);
    Atmosphere->SetupAttachment(Root);Atmosphere->RegisterComponent();
    Haze=NewObject<UExponentialHeightFogComponent>(District);
    Haze->SetupAttachment(Root);Haze->SetFogDensity(.036f);Haze->SetStartDistance(1300.f);
    Haze->SetFogInscatteringColor(FLinearColor(.235f,.297f,.36f));
    Haze->SetDirectionalInscatteringColor(FLinearColor(.188f,.147f,.102f));
    Haze->SetDirectionalInscatteringExponent(6.f);
    Haze->SetDirectionalInscatteringStartDistance(4200.f);
    Haze->SetFogCutoffDistance(460000.f);
    Haze->SetFogHeightFalloff(.20f);Haze->SetFogMaxOpacity(.88f);Haze->RegisterComponent();
    auto* Sky=NewObject<UStaticMeshComponent>(District);
    Sky->SetupAttachment(Root);Sky->SetMobility(EComponentMobility::Static);
    Sky->SetCollisionEnabled(ECollisionEnabled::NoCollision);Sky->SetCastShadow(false);
    Sky->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere")));
    Sky->SetRelativeScale3D(FVector(27000));
    Parameters=LoadObject<UMaterialParameterCollection>(nullptr,TEXT("/Game/Art/MPC_JDTime.MPC_JDTime"));
    Firmament=UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDSky.M_JDSky")),District);
    Sky->SetMaterial(0,Firmament);
    Sky->RegisterComponent();
    BuildCity(District);
    Fill=NewObject<USkyLightComponent>(District);
    Fill->SetupAttachment(Root);Fill->SetMobility(EComponentMobility::Movable);
    if(auto* Probe=LoadObject<UTextureCube>(nullptr,TEXT("/Game/Art/modern_evening_street.modern_evening_street"))){
        Fill->SourceType=SLS_SpecifiedCubemap;
        Fill->CubemapResolution=512;
        Fill->bLowerHemisphereIsBlack=false;
        Fill->Cubemap=Probe;
        Fill->SourceCubemapAngle=28.f;
        Fill->SetIntensity(1.17f);
        Fill->SetLightColor(FLinearColor(.931,.956,.996));
    }else Fill->SetIntensity(3.f);
    Fill->SetCastShadows(false);
    Fill->RegisterComponent();Fill->RecaptureSky();
    Bounce=NewObject<UDirectionalLightComponent>(District);
    Bounce->SetupAttachment(Root);Bounce->SetMobility(EComponentMobility::Movable);
    Bounce->SetRelativeRotation(FRotator(-56.,103.,0.));
    Bounce->SetAtmosphereSunLight(false);Bounce->SetCastShadows(false);
    Bounce->SetIntensity(.42f);Bounce->SetLightColor(FLinearColor(.77,.88,1.));
    Bounce->RegisterComponent();
    float launch=14.35f,period=24.f;
#if !UE_BUILD_SHIPPING
    FParse::Value(FCommandLine::Get(),TEXT("JDHour="),launch);
    FParse::Value(FCommandLine::Get(),TEXT("JDDayMinutes="),period);
    Day.frozen=FParse::Param(FCommandLine::Get(),TEXT("JDLockTime"));
#endif
    Day.hours=launch;Day.rate=.4/FMath::Clamp(period,1.f,1440.f);
    AdvanceDay(0.);
    UE_LOG(LogTemp,Display,TEXT("JD solar clock %.2f | night %.3f | sky %d | parameters %d"),Day.local(),Day.light().night,int(IsValid(Firmament)),int(IsValid(Parameters)));
    Super::StartPlay();
}

void AJDMode::CityLights(const FVector& Eye){
    UpdateCityNight(District,float(Day.light().night),Eye);
}
void AJDMode::AdvanceDay(double Dt){
    Day.tick(Dt);
    const auto state=Day.light();
    const float night=float(state.night),day=float(state.day);
    const FVector toSun(state.x,state.y,state.z);
    auto mix=[](FLinearColor a,FLinearColor b,float t){return a+(b-a)*t;};
    if(Firmament)Firmament->SetVectorParameterValue(TEXT("SunDir"),FLinearColor(state.x,state.y,state.z,1.));
    if(Parameters)GetWorld()->GetParameterCollectionInstance(Parameters)->SetScalarParameterValue(TEXT("Night"),night);
    const float direct=FMath::SmoothStep(-.03f,.19f,float(state.z));
    if(direct>0.f)Sun->SetWorldRotation((-toSun).Rotation());
    Sun->SetIntensity(direct*(6.3f+6.6f*day));
    Sun->SetLightColor(mix({1,.363,.114},{1,.934,.815},day));
    Bounce->SetIntensity(.38f+.13f*day);
    Bounce->SetLightColor(mix({.352,.496,.965},{.73,.837,1},day));
    // Do not re-capture the sky for every step. The fixed irradiance map
    // stays resident while colour, intensity and the visual sky vary.
    Fill->SetIntensity(.11f+(1.f-night)*(.91f+.41f*day));
    Fill->SetLightColor(mix({.464,.616,1},{.911,.975,1.},day));
    Haze->SetFogDensity(.014f+.012f*night);
    Haze->SetStartDistance(3400.f);
    Haze->SetFogMaxOpacity(.75f);
    Haze->SetFogInscatteringColor(mix(mix({.414,.275,.234},{.314,.504,.74},day),{.021,.038,.086},night));
    Haze->SetDirectionalInscatteringColor(mix({.231,.171,.115},{.003,.006,.017},night));
}
