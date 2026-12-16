#include "Driver.h"
#include "Dash.h"
#include "RoadSurface.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponentCube.h"
#include "Engine/TextureRenderTargetCube.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Sound/SoundWaveProcedural.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include <algorithm>
#include <cmath>

namespace {
FVector RoadPoint(jd::Node P,double Z=0.){
    return FVector(100*P.x,100*P.y,100*jd::height(P.x,P.y)+Z);
}
double RoadGrade(double y){
    // Average across the wheelbase at the two transitions into the mountain grade.
    return (jd::height(0,y+1.4)-jd::height(0,y-1.4))/2.8;
}
FRotator RoadPose(jd::Node P,double Yaw){
    const double Grade=RoadGrade(P.y);
    return FRotator(FMath::RadiansToDegrees(std::atan(Grade*std::sin(Yaw))),
        FMath::RadiansToDegrees(Yaw),FMath::RadiansToDegrees(std::atan(-Grade*std::cos(Yaw))));
}
FJDVisual MakeBody(UWorld* World,int Model,int Style){
    FJDVisual V;
    V.Owner=World->SpawnActor<AActor>();
    auto* Root=NewObject<USceneComponent>(V.Owner);
    Root->SetMobility(EComponentMobility::Movable);
    V.Owner->SetRootComponent(Root);Root->RegisterComponent();
    V.Art.Build(V.Owner,Root,Model,Style);
    // Near-field contact darkening under the sills and at all four contact patches.
    auto* Occlusion=NewObject<UStaticMeshComponent>(V.Owner);
    Occlusion->SetupAttachment(Root);
    Occlusion->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Occlusion->SetCastShadow(false);
    Occlusion->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane")));
    Occlusion->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Art/M_JDContact.M_JDContact")));
    Occlusion->SetRelativeScale3D(FVector(7.4,4.2,1));
    Occlusion->SetRelativeRotation(FRotator::ZeroRotator);
    Occlusion->SetRelativeLocation(FVector(0,0,2.5));
    Occlusion->RegisterComponent();
    return V;
}
constexpr const TCHAR* Slot=TEXT("JingDrive_01");
}

AJDDriver::AJDDriver(){
    PrimaryActorTick.bCanEverTick=true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Chassis")));
    Lens=CreateDefaultSubobject<UCameraComponent>(TEXT("Follow"));
    Lens->SetupAttachment(GetRootComponent());
    Lens->SetAbsolute(true,true,true);
    Lens->bConstrainAspectRatio=false;
    Lens->SetFieldOfView(76);
    Lens->PostProcessSettings.bOverride_AutoExposureBias=true;
    Lens->PostProcessSettings.AutoExposureBias=-.27f;
    auto& PP=Lens->PostProcessSettings;
    PP.bOverride_AmbientOcclusionIntensity=true;PP.AmbientOcclusionIntensity=1.47f;
    PP.bOverride_AmbientOcclusionRadius=true;PP.AmbientOcclusionRadius=106.f;
    PP.bOverride_ColorSaturation=true;PP.ColorSaturation=FVector4(1.,1.,1.,.94);
    PP.bOverride_ColorContrast=true;PP.ColorContrast=FVector4(1.,1.,1.,1.068);
    PP.bOverride_ColorGainShadows=true;PP.ColorGainShadows=FVector4(.96,1.,1.03,1.);
    PP.bOverride_ScreenSpaceReflectionIntensity=true;PP.ScreenSpaceReflectionIntensity=100.f;
    PP.bOverride_ScreenSpaceReflectionQuality=true;PP.ScreenSpaceReflectionQuality=75.f;
    Lens->PostProcessSettings.bOverride_VignetteIntensity=true;
    Lens->PostProcessSettings.VignetteIntensity=.30f;
    Lens->PostProcessSettings.bOverride_BloomIntensity=true;
    Lens->PostProcessSettings.BloomIntensity=.24f;
}
void AJDDriver::BeginPlay(){
    Super::BeginPlay();
    State=GetWorld()->GetGameState<AJDState>();
    Environment=GetWorld()->GetAuthGameMode<AJDMode>();
    if(Environment){
        LocalHour=Environment->Day.local();
        Night=Environment->Day.light().night;
        Lamps=Environment->Day.light().lamps;
    }
    LightQA=FParse::Param(FCommandLine::Get(),TEXT("JDLightTest"));
    NoShots=FParse::Param(FCommandLine::Get(),TEXT("JDNoShots"));
    Pilot=Cast<AJDPilot>(GetController());
    if(!Pilot)Pilot=Cast<AJDPilot>(UGameplayStatics::GetPlayerController(this,0));
    InputTest=FParse::Param(FCommandLine::Get(),TEXT("JDInputs"));
    Clip=FParse::Param(FCommandLine::Get(),TEXT("JDClip"));
    Survey=FParse::Param(FCommandLine::Get(),TEXT("JDSurvey"));
    RouteTest=FParse::Param(FCommandLine::Get(),TEXT("JDRouteTest"));
    PatrolTest=FParse::Param(FCommandLine::Get(),TEXT("JDPatrolTest"));
    BrakeQA=FParse::Param(FCommandLine::Get(),TEXT("JDBrakeTest"));
    SkidQA=FParse::Param(FCommandLine::Get(),TEXT("JDDriftTest"));
    DonutQA=FParse::Param(FCommandLine::Get(),TEXT("JDDonutTest"));
    BurnQA=FParse::Param(FCommandLine::Get(),TEXT("JDBurnTest"));
    DirtQA=FParse::Param(FCommandLine::Get(),TEXT("JDDirtTest"));
    CrashTest=FParse::Param(FCommandLine::Get(),TEXT("JDCrashTest"));
    DriveTest=CrashTest||LightQA||HandlingQA()||Survey||RouteTest||PatrolTest||FParse::Param(FCommandLine::Get(),TEXT("JDTest"));
    RaceTest=FParse::Param(FCommandLine::Get(),TEXT("JDRaceTest"));
    if(!InputTest && !DriveTest && !RaceTest && UGameplayStatics::DoesSaveGameExist(Slot,0))
        Profile=Cast<UJDProfile>(UGameplayStatics::LoadGameFromSlot(Slot,0));
    if(!Profile)Profile=NewObject<UJDProfile>(this);
    Look={FMath::Clamp(Profile->Model,0,jd::Sim::count()-1),FMath::Clamp(Profile->Paint,0,2),
        FMath::Clamp(Profile->Rim,0,2),Profile->Wing};
    Street.credits=FMath::Max(0,Profile->Credits);
    for(int i=0;i<3 && Profile->Records.IsValidIndex(i);i++)Street.best[i]=Profile->Records[i];
    Rumbling=Profile->Rumble;
    if(CrashTest)Car.reset(98.,418.,0.,Look.model);
    else if(SkidQA||DonutQA||BurnQA)Car.reset(125.,370.,0.,Look.model);
    else if(DirtQA)Car.reset(646.,-2680.,-UE_DOUBLE_HALF_PI,Look.model);
    else Car.reset(0,0,-UE_DOUBLE_HALF_PI,Look.model);
    // Replays choose their own assists independently of the player's car.
    if(!DriveTest && !RaceTest)ApplyAssists();
    else if(BrakeQA)Car.absEnabled=true;
    else if(DonutQA)Car.tc.enabled=FParse::Param(FCommandLine::Get(),TEXT("JDSportTCTest"));
    Tracks.Prepare(this);Effects.Prepare(this);Impacts.Prepare(this);
    Street.classify({Car.x,Car.y});Body(true);
    for(int i=0;i<int(Street.cars.size());i++)
        Fleet.Add(MakeBody(GetWorld(),i==0?1:i<=2?9:(i*5)%12,i==0?1:i==1?2:i==2?4:3));
    for(int m=0;m<3;++m){
        auto Site=jd::place(jd::meet(m));
        for(int Side:{-1,1})for(int Row:{-1,1}){
            jd::Node P{Site.x+14*Side,Site.y+Row*8};
            auto V=MakeBody(GetWorld(),int(Parked.Num()+2)%12,3);
            V.Owner->SetActorLocationAndRotation(RoadPoint(P,2),FRotator(0,Side>0?180:0,0));
            jd::Bot parked;
            parked.p=P;parked.yaw=Side>0?UE_DOUBLE_PI:0.;
            Parked.Add(parked);
            Stationary.Add(MoveTemp(V));
        }
    }
    Vehicles();Follow(0.f);
    if(Pilot && Pilot->IsLocalPlayerController()){
        Pilot->SetViewTarget(this);
        if(auto* Dash=CreateWidget<UJDDash>(Pilot,UJDDash::StaticClass()))Dash->AddToViewport();
        if(!FParse::Param(FCommandLine::Get(),TEXT("NoSound"))){
            Motor=NewObject<USoundWaveProcedural>(this);
            Motor->SetSampleRate(24000);Motor->NumChannels=1;Motor->Duration=INDEFINITELY_LOOPING_DURATION;
            Motor->SoundGroup=SOUNDGROUP_Effects;Motor->bLooping=false;
            Mix();UGameplayStatics::SpawnSound2D(this,Motor,.45f);
        }
    }
    LastFrame=FPlatformTime::Seconds();
    Trace=TEXT("time_s,x_m,y_m,v_kmh,gear,rpm,raw_throttle,raw_brake,raw_steer,steer_rad,beta_rad,yaw_rate,frontSlip,rearSlip,FL_N,FR_N,RL_N,RR_N,heat,checkpoint,rank,impact_count\n");
    UE_LOG(LogTemp,Display,TEXT("JingDrive READY | %s | pilot=%s | %d profile(s)"),UTF8_TO_TCHAR(Car.name(Car.car)),*GetNameSafe(Pilot),Car.count());
}
void AJDDriver::Body(bool Rebuild){
    if(Rebuild){
        if(IsValid(MyArt.Owner))MyArt.Owner->Destroy();
        MyArt=MakeBody(GetWorld(),Look.model,0);
        ProbeReset=true;Previous.valid=false;
        Tracks.ResetContacts();
    }
    WingCompatible=MyArt.Art.SupportsWing();
    MyArt.Art.Customize(Look.paint,Look.rim,Look.wing);
}
void AJDDriver::Store(){
    if(DriveTest||RaceTest){Street.dirty=false;return;}
    const auto& Parts=Garage?SavedLook:Look;
    Profile->Model=Parts.model;Profile->Paint=Parts.paint;Profile->Rim=Parts.rim;Profile->Wing=Parts.wing;
    Profile->Credits=Street.credits;Profile->Rumble=Rumbling;
    Profile->Records.Reset();
    for(auto T:Street.best)Profile->Records.Add(T);
    Street.dirty=!UGameplayStatics::SaveGameToSlot(Profile,InputTest?TEXT("JingDrive_QA_Input"):Slot,0);
    if(Street.dirty)UE_LOG(LogTemp,Warning,TEXT("JingDrive could not save profile"));
}
void AJDDriver::ApplyAssists(){
    if(!Profile->TractionControl)Car.tc={};
    Car.tc.enabled=Profile->TractionControl;
    Car.escEnabled=Profile->StabilityControl;
    Car.absEnabled=Profile->AntiLockBrakes;
}
void AJDDriver::Handle(){
    using K=EJDCommand;
    if(!Pilot)return;
    Pad=Pilot->UsingPad;
    auto Press=[&](K Action){return Pilot->Pressed(Action);};
    if(Press(K::Menu) || Press(K::AssistMenu)){
        const bool focusAssists=Press(K::AssistMenu);
        GameMenu=focusAssists || !GameMenu;
        GameMenuRow=focusAssists?3:0;
        Raw={};
        return;
    }
    const bool Cancel=Press(K::Cancel);
    const int Down=int(Press(K::Down))-int(Press(K::Up));
    if(GameMenu){
        Raw={};
        if(Cancel){GameMenu=false;return;}
        GameMenuRow=(GameMenuRow+Down+5)%5;
        if(!Press(K::Confirm) && !Press(K::MenuConfirm))return;
        switch(GameMenuRow){
        case 0: GameMenu=false; return;
        case 1: Profile->TractionControl=!Profile->TractionControl; break;
        case 2: Profile->StabilityControl=!Profile->StabilityControl; break;
        case 3: Profile->AntiLockBrakes=!Profile->AntiLockBrakes; break;
        case 4:
            Store();
            if(InputTest){
                FinishedTest=true;
                UE_LOG(LogTemp,Display,TEXT("JD input PASS | menu exit selected"));
                UE_LOG(LogTemp,Display,TEXT("JD input COMPLETE"));
            }
            UKismetSystemLibrary::QuitGame(this,Pilot,EQuitPreference::Quit,false);
            return;
        }
        ApplyAssists();
        AssistNotice=2.;
        Store();
        return;
    }
    Raw=Pilot->Sample();LookBack=Pilot->Held(K::Rear);
    const bool menu=Map||Garage;
    // Brake is latched for the whole physical press. Crossing zero with S
    // held cannot engage reverse. A fresh brake press from rest can.
    if(menu||Raw.throttle>.01||!Pilot->BrakeKey(false))KeyboardReverse=false;
    else if(Pilot->BrakeKey(true) && !Street.countdown && Street.heat!=jd::Heat::Busted)
        KeyboardReverse=std::hypot(Car.u,Car.v)<.12 || (Car.gear<0 && Car.u<0.);
    if(KeyboardReverse){
        Raw.reverse=true;Raw.throttle=1.;Raw.brake=0.;
    }
    Horn=!menu && Pilot->Held(K::Horn);
    Inspect=menu?FVector2D::ZeroVector:FVector2D(
        int(Pilot->Held(K::Down))-int(Pilot->Held(K::Up)),
        int(Pilot->Held(K::Next))-int(Pilot->Held(K::Prev)));
    const bool atlas=Press(K::Atlas)||Press(K::MapAlt);
    const int Across=int(Press(K::Next))-int(Press(K::Prev));
    if(Garage){
        MenuRow=(MenuRow+Down+4)%4;
        if(Across){
            if(MenuRow==0)Look.model=(Look.model+Across+Car.count())%Car.count();
            if(MenuRow==1)Look.paint=(Look.paint+Across+3)%3;
            if(MenuRow==2)Look.rim=(Look.rim+Across+3)%3;
            if(MenuRow==3 && WingCompatible)Look.wing=!Look.wing;
            Body(MenuRow==0);
        }
        if(Cancel||Press(K::Shop)){
            bool Changed=Look.model!=SavedLook.model;
            Look=SavedLook;Body(Changed);Garage=false;
        }else if(Press(K::Confirm)){
            Car.reset(Car.x,Car.y,Car.yaw,Look.model);
            ApplyAssists();
            Garage=false;Store();
        }
        Raw={};return;
    }
    if(Map){
        constexpr int Options=jd::destinationCount+1;
        MapTarget=(MapTarget+Across+Down+Options)%Options;
        if(Cancel||atlas)Map=false;
        if(Press(K::Confirm)){
            if(!Street.racing)Street.choose(MapTarget==jd::destinationCount?-1:MapTarget);
            Map=false;
        }
        return;
    }
    if(Environment && Press(K::NextLight)){
        Environment->Day.skip();
        TimeNotice=Environment->Day.duration+2.;
    }
    if(Environment && Press(K::HoldTime)){
        Environment->Day.frozen=!Environment->Day.frozen;
        TimeNotice=2.25;
    }
    if(Press(K::Debug))Telemetry=!Telemetry;
    if(Press(K::Hide))Clean=!Clean;
    if(Press(K::Vibrate)){Rumbling=!Rumbling;Store();}
    const bool toggleTraction=Press(K::TractionControl),toggleStability=Press(K::StabilityControl);
    const bool toggleAbs=Press(K::AntiLockBrakes);
    const bool cycleAssists=Press(K::CycleAssists);
    if(toggleTraction || toggleStability || toggleAbs || cycleAssists){
        if(toggleTraction)Profile->TractionControl=!Profile->TractionControl;
        if(toggleStability)Profile->StabilityControl=!Profile->StabilityControl;
        if(toggleAbs)Profile->AntiLockBrakes=!Profile->AntiLockBrakes;
        if(cycleAssists){
            const int mode=(int(Profile->TractionControl)+2*int(Profile->StabilityControl)+1)%4;
            Profile->TractionControl=(mode&1)!=0;
            Profile->StabilityControl=(mode&2)!=0;
        }
        ApplyAssists();
        AssistNotice=2.;
        Store();
    }
    if(Press(K::View))CameraMode=(CameraMode+1)%3;
    if(atlas)Map=true;
    if(Street.racing && Pilot->Held(K::Cancel)){
        QuitHold+=GetWorld()->GetDeltaSeconds();
        if(QuitHold>=1.0){Street.cancel();QuitHold=0;}
    }else QuitHold=0;
    if(Press(K::Confirm) && std::abs(Car.u)<2.)Street.enter({Car.x,Car.y});
    if(Press(K::Shop)&&!Street.racing&&!Street.wanted()&&Street.heat!=jd::Heat::Busted&&Street.nearby>=0&&std::abs(Car.u)<.6){
        Repair();SavedLook=Look;Garage=true;LookTime=0;MenuRow=0;
    }
}
void AJDDriver::Step(double Dt){
    if(HandlingQA())BenchInput(Dt);
    jd::Node Old{Car.x,Car.y};
    const double yawBefore=Car.yaw;
    // A tyre crosses the edge of a shoulder over a finite contact patch.
    const double grip=jd::looseSurface(Car.x,Car.y)?.64:1.;
    Car.surfaceGrip+=(grip-Car.surfaceGrip)*(1.-std::exp(-Dt*25.));
    Car.grade=RoadGrade(Car.y)*std::sin(Car.yaw);
    const bool fixed=Street.countdown>0 || Street.heat==jd::Heat::Busted || Garage;
    if(fixed){
        Tracks.ResetContacts();Effects.Step(Car,Dt,false);
        Car.u=Car.v=Car.r=0.;
        for(auto& W:Car.omega)W=0;
    }else{
        Car.step(Raw,Dt);
        Tracks.Record(Car,Raw,Dt);
        Effects.Step(Car,Dt);
    }
    jd::Node P{Car.x,Car.y};
    SightTime-=Dt;
    if(SightTime<=0){
        SightTime=.1;
        for(int i=0;i<2;i++){
            jd::Node Patrol=Street.cars[i+1].p;
            Eyes[i]=jd::dist(P,Patrol)<180. && !GetWorld()->LineTraceTestByChannel(
                RoadPoint(P,115),RoadPoint(Patrol,115),ECC_Visibility);
        }
    }
    ResolveTraffic(Dt,Old,yawBefore,fixed);
    Impacts.Step(Car,Dt);
    Clock+=Dt;
}
// Keep gameplay on exact 120 Hz steps and present a coherent point between
// the last two. The camera, wheels and body share one interpolation phase.
void AJDDriver::RememberPose(){
    Previous={Car.x,Car.y,Car.yaw,Car.steer,Car.pitch,Car.roll,{},true};
    for(int i=0;i<4;++i)Previous.spin[i]=Car.spin[i];
    for(int i=0;i<Fleet.Num();++i){
        const auto& c=Street.cars[i];
        Before[c.patrolUnit?c.patrolUnit:i]={c.p,c.yaw,c.spin,c.visible};
    }
}
void AJDDriver::Vehicles(){
    const double a=Previous.valid?FMath::Clamp(Remainder*120.,0.,1.):1.;
    auto mix=[a](double x,double y){return x+(y-x)*a;};
    jd::Node P{mix(Previous.x,Car.x),mix(Previous.y,Car.y)};
    auto Place=RoadPoint(P,2.4);
    auto Direction=RoadPose(P,Previous.yaw+a*jd::wrap(Car.yaw-Previous.yaw));
    SetActorLocationAndRotation(Place,Direction);
    MyArt.Owner->SetActorLocationAndRotation(Place,Direction);
    double wheels[4];
    for(int i=0;i<4;++i)wheels[i]=mix(Previous.spin[i],Car.spin[i]);
    MyArt.Art.Pose(mix(Previous.steer,Car.steer),mix(Previous.pitch,Car.pitch),mix(Previous.roll,Car.roll),wheels);
    MyArt.Art.SetNight(Lamps);
    MyArt.Art.Brakes(Car.brake>.07||Raw.handbrake>.1,Car.gear<0);
    for(int i=0;i<Fleet.Num();i++){
        auto& Agent=Street.cars[i];
        auto& View=Fleet[Agent.patrolUnit?Agent.patrolUnit:i];
        const bool Show=Agent.visible && jd::dist(P,Agent.p)<480;
        if(View.Owner->IsHidden()==Show)View.Owner->SetActorHiddenInGame(!Show);
        if(!Show){
            if(Agent.patrolUnit)View.Art.Siren(false,false);
            continue;
        }
        const auto& old=Before[Agent.patrolUnit?Agent.patrolUnit:i];
        const bool connected=old.visible && jd::dist(old.p,Agent.p)<1.;
        const jd::Node q=connected?jd::Node{mix(old.p.x,Agent.p.x),mix(old.p.y,Agent.p.y)}:Agent.p;
        const double yaw=connected?old.yaw+a*jd::wrap(Agent.yaw-old.yaw):Agent.yaw;
        const double angle=connected?mix(old.spin,Agent.spin):Agent.spin;
        View.Owner->SetActorLocationAndRotation(RoadPoint(q,2.4),RoadPose(q,yaw));
        View.Art.SetNight(Lamps);
        if(Agent.patrolUnit){
            View.Art.PatrolPose(Clock+Remainder,yaw,Agent.speed,angle);
            View.Art.Siren(Street.wanted()&&i<=Street.policeCount&&!Agent.outOfService,(int(Clock*8)+Agent.patrolUnit)%2!=0);
            continue;
        }
        double Spin[]={angle,angle,angle,angle};
        View.Art.Pose(0,0,0,Spin);
    }
    for(int i=0;i<Parked.Num();++i){
        auto& q=Parked[i];
        if(q.damage.health==100. && q.skid<=0. && !q.spin)continue;
        Stationary[i].Owner->SetActorLocationAndRotation(RoadPoint(q.p,2.),RoadPose(q.p,q.yaw));
    }
    if(State){
        State->ActivePatrols=0;
        if(Street.wanted())for(int i=1;i<=Street.policeCount;i++)if(!Street.cars[i].outOfService)++State->ActivePatrols;
        State->InRace=Street.racing;State->Ranking=Street.racing?Street.rank:0;
    }
}
// The material keeps its HDR fallback until the scene has been assembled.
// Six-face capture is reserved for a settled stop or garage preview.
void AJDDriver::ReflectStreet(){
    static const bool disabled=FParse::Param(FCommandLine::Get(),TEXT("JDNoStreetProbe"));
    if(disabled || Look.model!=0 || Clock<.6 || !IsValid(MyArt.Owner) || Night>.85f)return;
    if(!Garage && (RestTime<.52 || Raw.throttle>.03))return;
    if(!StreetCamera){
        StreetTarget=NewObject<UTextureRenderTargetCube>(this);
        StreetTarget->bForceLinearGamma=true;
        StreetTarget->Init(256,PF_FloatRGBA);
        StreetCamera=NewObject<USceneCaptureComponentCube>(this);
        StreetCamera->ProfilingEventName=TEXT("JingDrive street reflection");
        StreetCamera->bCaptureEveryFrame=false;
        StreetCamera->bCaptureOnMovement=false;
        StreetCamera->CaptureSource=SCS_SceneColorHDR;
        StreetCamera->TextureTarget=StreetTarget;
        StreetCamera->ShowFlags.SetDynamicShadows(false);
        StreetCamera->ShowFlags.SetPostProcessing(false);
        StreetCamera->ShowFlags.SetTranslucency(false);
        StreetCamera->ShowFlags.SetScreenSpaceReflections(false);
        StreetCamera->ShowFlags.SetAmbientOcclusion(false);
        StreetCamera->ShowFlags.SetMotionBlur(false);
        StreetCamera->RegisterComponent();
    }
    const FVector Target=GetActorLocation()+FVector(0.,0.,121.);
    const float Span=(std::abs(Car.x)<80. && std::abs(Car.y)<540.)?2400.f:5500.f;
    // At speed the screen-space reflections carry local motion.
    if(!ProbeReset && FVector::DistSquared(Target,StreetCamera->GetComponentLocation())<Span*Span)return;
    StreetCamera->HiddenActors.Reset();
    StreetCamera->HiddenActors.Add(MyArt.Owner);
    StreetCamera->SetWorldLocationAndRotation(Target,FRotator::ZeroRotator);
    if(NoShots)UE_LOG(LogTemp,Display,TEXT("JD street reflection | sim %.3f s | elapsed %.3f s | x %.2f y %.2f"),
        Clock,Elapsed,Car.x,Car.y);
    StreetCamera->CaptureScene();
    MyArt.Art.SetStreetProbe(StreetTarget);
    ProbeReset=false;
}
void AJDDriver::Follow(float Dt){
    const FVector Center=GetActorLocation();
    const double Desired=GetActorRotation().Yaw;
    Heading=Dt>0?Heading+FMath::FindDeltaAngleDegrees(Heading,Desired)*(1.-std::exp(-Dt*9.8)):Desired;
    int View=ViewOverride>=0?ViewOverride:CameraMode;
    const double GoalSpeed=FMath::Clamp(std::hypot(Car.u,Car.v)/55.,0.,1.);
    CameraSpeed=Dt>0?FMath::Lerp(CameraSpeed,GoalSpeed,1.-std::exp(-Dt*6.)):GoalSpeed;
    const double Speed=CameraSpeed;
    FVector Eye,Focus;
    double Fov=68+Speed*12;
    const double Tilt=GetActorRotation().Pitch;
    if(View==4){
        Eye=Center+FVector(-9800,11500,16700);Focus=Center+FVector(5000,-9800,0);Fov=66;
    }else if(View==7){
        Eye=Center-GetActorForwardVector()*440+GetActorRightVector()*77+FVector(0,0,100);
        Focus=Center-GetActorForwardVector()*155+FVector(0,0,66);Fov=48.;
    }else if(View==6){
        Eye=Center+GetActorRightVector()*675+FVector(0,0,88);
        Focus=Center+FVector(0,0,71);Fov=48.;
    }else if(Garage || View==3 || View==5){
        LookTime+=Dt;
        const double Angle=Desired+(View==5?35.:145.)+(Garage?18.*std::sin(LookTime*.44):0.);
        Eye=Center+FRotator(0,Angle,0).Vector()*605+FVector(0,0,159);
        Focus=Center+FVector(0,0,74);Fov=52.;
        if(Garage)Focus+=FRotationMatrix((Focus-Eye).Rotation()).GetUnitAxis(EAxis::Y)*-116;
    }else if(View==2 && !LookBack){
        Eye=Center+GetActorForwardVector()*48+FVector(0,0,133);
        Focus=Eye+FRotator(Tilt-4,Desired,0).Vector()*1500;Fov=83+Speed*7;
    }else{
        FVector Forward=FRotator((LookBack?-1:1)*Tilt,Heading+(LookBack?180:0),0).Vector();
        double Far=View==1?1.:0.;
        Eye=Center-Forward*(680+Far*245+Speed*63)+FVector(0,0,208+Far*124+Speed*25+Car.pitch*120);
        Focus=Center+Forward*(368+Speed*120)+FVector(0,0,83+Far*18);
        FHitResult Hit;FVector Pivot=Center+FVector(0,0,130);
        if(GetWorld()->SweepSingleByChannel(Hit,Pivot,Eye,FQuat::Identity,ECC_Camera,FCollisionShape::MakeSphere(22)))
            Eye=Hit.Location+Hit.Normal*5.;
        // Retract immediately to avoid clipping, then ease out past the corner.
        const double allowed=(Eye-Pivot).Size();
        ArmDistance=(Dt<=0 || ArmDistance<=0 || allowed<ArmDistance)?allowed:
            FMath::Lerp(ArmDistance,allowed,1.-std::exp(-Dt*6.));
        Eye=Pivot+(Eye-Pivot).GetSafeNormal()*ArmDistance;
    }
    // Direction keys orbit in the car frame. Diagonals give a three-quarter
    // view. Menus keep their own navigation and never rotate the camera.
    const bool orbit=!Inspect.IsNearlyZero() && !Garage && !Map && ViewOverride<0;
    if(orbit){
        double angle=FMath::RadiansToDegrees(std::atan2(Inspect.Y,Inspect.X));
        OrbitAngle=OrbitWeight<.01?angle:OrbitAngle+FMath::FindDeltaAngleDegrees(OrbitAngle,angle)*(1.-std::exp(-Dt*18.));
    }
    OrbitWeight=FMath::FInterpConstantTo(OrbitWeight,orbit?1.:0.,Dt,6.8);
    if(OrbitWeight>0. && !Garage && !Map && ViewOverride<0){
        // Interpolate azimuth on a circle to avoid passing through the cabin.
        const double alpha=OrbitWeight*OrbitWeight*(3.-2.*OrbitWeight);
        const double origin=(Eye-Center).Rotation().Yaw;
        const double arc=origin+FMath::FindDeltaAngleDegrees(origin,Desired+OrbitAngle)*alpha;
        double dist=FMath::Lerp((Eye-Center).Size2D(),664.+Speed*88.,alpha);
        Eye=Center+FRotator(0,arc,0).Vector()*dist+FVector(0,0,FMath::Lerp(Eye.Z-Center.Z,132.+55.*Speed,alpha));
        Focus=FMath::Lerp(Focus,Center+FVector(0,0,80),alpha);
        Fov=FMath::Lerp(Fov,55.+Speed*9.,alpha);
        FVector pivot=Center+FVector(0,0,122);
        FHitResult hit;
        if(GetWorld()->SweepSingleByChannel(hit,pivot,Eye,FQuat::Identity,ECC_Camera,FCollisionShape::MakeSphere(21.)))
            Eye=hit.Location+hit.Normal*4.;
    }
    if(View==8){
        Eye=Center+GetActorRightVector()*-830.+GetActorForwardVector()*83.+FVector(0,0,265.);
        Focus=Center+GetActorForwardVector()*158.+FVector(0,0,72.);Fov=63.;
    }else if(View==9){
        Eye=Center+GetActorForwardVector()*315.-GetActorRightVector()*343.+FVector(0,0,136.);
        Focus=Center+GetActorForwardVector()*148.+FVector(0,0,68.);Fov=47.;
    }
    // Short, damped camera kick. No effect on vehicle pose or controls.
    CrashPulse*=std::exp(-Dt*9.);
    if(CrashPulse>.002 && !Garage){
        const double phase=(Clock-LastImpact)*53.;
        const double swing=CrashPulse*std::sin(phase);
        Eye+=GetActorRightVector()*(8.*swing*CrashSide)+FVector(0,0,swing*5.);
        Focus-=GetActorRightVector()*(11.*swing*CrashSide);
    }
    // Resolve clearance on the final eye, including impact shake.
    if((View<2 || OrbitWeight>0. || LookBack) && !Garage && !Survey && View!=8 && View!=9)
        Eye=CameraClearance(Eye,Center,Dt);
    Lens->SetWorldLocationAndRotation(Eye,(Focus-Eye).Rotation());
    Lens->SetFieldOfView(Fov);
}
void AJDDriver::Tick(float Dt){
    Super::Tick(Dt);
    const double Now=FPlatformTime::Seconds(),Delta=Now-LastFrame;LastFrame=Now;Elapsed+=Delta;
    FPS=FMath::Lerp(FPS,1./std::max(.001,Delta),.08);
    if(CrashTest)CollisionCheck();
    else if(LightQA){Handle();LightCheck();}
    else if(Survey||HandlingQA())Raw={};else if(DriveTest||RaceTest)RunTest();else Handle();
    if(InputTest)CheckInputs();
    if(GameMenu)return;
    if(Clip && RaceTest)Dt=1.f/30.f;
    Remainder+=std::min(.125,double(Dt));
    constexpr double H=1./120.;
    while(Remainder>=H){if(Remainder<2*H)RememberPose();Step(H);Remainder-=H;}
    RestTime=std::hypot(Car.u,Car.v)<.12?RestTime+Dt:0.;
    if(Environment){
        Environment->AdvanceDay(FMath::Min(Dt,.125f));
        const auto& Day=Environment->Day;
        LocalHour=Day.local();TimeHeld=Day.frozen;
        const auto light=Day.light();
        Night=light.night;Lamps=light.lamps;
        Lens->PostProcessSettings.AutoExposureBias=-.27f+.49f*Night;
        Lens->PostProcessSettings.BloomIntensity=.22f+.28f*Night;
    }
    DamageNotice=std::max(0.,DamageNotice-Dt);
    RepairNotice=std::max(0.,RepairNotice-Dt);
    AssistNotice=FMath::Max(0.,AssistNotice-Dt);
    TimeNotice=FMath::Max(0.,TimeNotice-Dt);
    if(Street.dirty && ShakeTime<=0)Store();
    Tracks.Render(this);
    Vehicles();ReflectStreet();Follow(Dt);Mix();
    if(HandlingQA())BenchView();
    if(Survey)SurveyStreet();
    if(Environment)Environment->CityLights(Lens->GetComponentLocation());
    Effects.Draw(this,Lens->GetComponentLocation());
    Impacts.Draw(this,Lens->GetComponentLocation());
    if(CrashTest || LightQA)return;
    if(Survey)return;
    if(HandlingQA())return;
    if(PatrolTest && (Stage==2 || Stage==3)){
        const auto T=Fleet[Street.cars[1].patrolUnit].Owner->GetActorTransform();
        auto E=T.TransformPosition(FVector(555,-435,114)),F=T.TransformPosition(FVector(12,0,76));
        Lens->SetWorldLocationAndRotation(E,(F-E).Rotation());
        Lens->SetFieldOfView(49.);
    }
    ShakeTime-=Dt;
    if(ShakeTime<=0 && Pilot){
        ShakeTime=.095;
        float Amplitude=Rumbling && Pad?FMath::Clamp(.045*std::abs(Car.ay)+CrashPulse,0.,1.):0;
        if(Amplitude>.04)Pilot->PlayDynamicForceFeedback(Amplitude,.105f,true,true,true,true);
    }
    if(DriveTest||RaceTest)CheckDrive();
}
void AJDDriver::EndPlay(const EEndPlayReason::Type Why){
    if((DriveTest||RaceTest)&&!FinishedTest)WriteReport();
    Super::EndPlay(Why);
}
