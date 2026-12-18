#include "Driver.h"
#include "Dash.h"
#include "TitleScreen.h"
#include "RoadSurface.h"
#include "ServiceZones.h"
#if !UE_BUILD_SHIPPING
#include "LoopReplay.h"
#endif
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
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
FVector RoadPoint(jd::Node P,double Z=0.,bool westDeck=false){
    return FVector(100*P.x,100*P.y,100*jd::height(P.x,P.y,westDeck)+Z);
}
FRotator RoadPose(jd::Node P,double Yaw,bool westDeck=false){
    const auto grade=jd::groundGradient(P,westDeck);
    const double c=std::cos(Yaw),s=std::sin(Yaw);
    return FRotator(FMath::RadiansToDegrees(std::atan(grade.x*c+grade.y*s)),
        FMath::RadiansToDegrees(Yaw),FMath::RadiansToDegrees(std::atan(grade.x*s-grade.y*c)));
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
constexpr jd::Node MeetSpawn{2.7,-11.};
constexpr double MeetHeading=-UE_DOUBLE_HALF_PI;
constexpr double RespawnHold=5.;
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
    Pilot=Cast<AJDPilot>(GetController());
    if(!Pilot)Pilot=Cast<AJDPilot>(UGameplayStatics::GetPlayerController(this,0));
#if !UE_BUILD_SHIPPING
    LightQA=FParse::Param(FCommandLine::Get(),TEXT("JDLightTest"));
    NoShots=FParse::Param(FCommandLine::Get(),TEXT("JDNoShots"));
    InputTest=FParse::Param(FCommandLine::Get(),TEXT("JDInputs"));
    TitleQA=FParse::Param(FCommandLine::Get(),TEXT("JDTitleTest"));
    PowerSlideQA=FParse::Param(FCommandLine::Get(),TEXT("JDPowerCircleTest"));
    KeyCircleQA=FParse::Param(FCommandLine::Get(),TEXT("JDKeyCircleTest"));
    CircleQA=KeyCircleQA || PowerSlideQA || FParse::Param(FCommandLine::Get(),TEXT("JDGripCircleTest"));
    Clip=FParse::Param(FCommandLine::Get(),TEXT("JDClip"));
    Survey=FParse::Param(FCommandLine::Get(),TEXT("JDSurvey"));
    RouteTest=FParse::Param(FCommandLine::Get(),TEXT("JDRouteTest"));
    PatrolTest=FParse::Param(FCommandLine::Get(),TEXT("JDPatrolTest"));
    BrakeQA=FParse::Param(FCommandLine::Get(),TEXT("JDBrakeTest"));
    HighSpeedQA=FParse::Param(FCommandLine::Get(),TEXT("JDHighSpeedTest"));
    CornerQA=FParse::Param(FCommandLine::Get(),TEXT("JDCornerTest"));
    SkidQA=FParse::Param(FCommandLine::Get(),TEXT("JDDriftTest"));
    DonutQA=FParse::Param(FCommandLine::Get(),TEXT("JDDonutTest"));
    BurnQA=FParse::Param(FCommandLine::Get(),TEXT("JDBurnTest"));
    DirtQA=FParse::Param(FCommandLine::Get(),TEXT("JDDirtTest"));
    CrashTest=FParse::Param(FCommandLine::Get(),TEXT("JDCrashTest"));
    TrafficContactQA=FParse::Param(FCommandLine::Get(),TEXT("JDTrafficCheck"));
    BridgeTrafficQA=FParse::Param(FCommandLine::Get(),TEXT("JDBridgeTrafficTest"));
    LocalTrafficQA=BridgeTrafficQA||FParse::Param(FCommandLine::Get(),TEXT("JDLocalTraffic"));
    ServiceQA=FParse::Param(FCommandLine::Get(),TEXT("JDServiceTest"));
    WestQA=FParse::Param(FCommandLine::Get(),TEXT("JDWestLayersTest"));
    DriveTest=WestQA||ServiceQA||CrashTest||TrafficContactQA||BridgeTrafficQA||LightQA||HandlingQA()||Survey||RouteTest||PatrolTest||FParse::Param(FCommandLine::Get(),TEXT("JDTest"));
    BridgeRaceQA=FParse::Param(FCommandLine::Get(),TEXT("JDBridgeRaceTest"));
    if(FParse::Param(FCommandLine::Get(),TEXT("JDNorthLoopTest")))LoopQA=jd::northLoopMeet;
    if(FParse::Param(FCommandLine::Get(),TEXT("JDSouthLoopTest")))LoopQA=jd::southLoopMeet;
    RaceTest=LoopQA>=0 || BridgeRaceQA||FParse::Param(FCommandLine::Get(),TEXT("JDRaceTest"));
#endif
    if(!TitleQA && !InputTest && !DriveTest && !RaceTest && UGameplayStatics::DoesSaveGameExist(Slot,0))
        Profile=Cast<UJDProfile>(UGameplayStatics::LoadGameFromSlot(Slot,0));
    if(!Profile)Profile=NewObject<UJDProfile>(this);
    Look={FMath::Clamp(Profile->Model,0,jd::Sim::count()-1),FMath::Clamp(Profile->Paint,0,2),
        FMath::Clamp(Profile->Rim,0,2),Profile->Wing};
    Street.credits=FMath::Max(0,Profile->Credits);
    for(int i=0;i<jd::meetingCount && Profile->Records.IsValidIndex(i);i++)Street.best[i]=Profile->Records[i];
    Rumbling=Profile->Rumble;
#if !UE_BUILD_SHIPPING
    if(CrashTest)Car.reset(98.,418.,0.,Look.model);
    else if(WestQA)Car.reset(-847.,-360.,0.,Look.model);
    else if(ServiceQA)Car.reset(0.,68.,-UE_DOUBLE_HALF_PI,Look.model);
    else if(CornerQA)Car.reset(jd::driftPad.x-50.,jd::driftPad.y-24.,0.,Look.model);
    else if(KeyCircleQA)Car.reset(KeyCircle.start().x,KeyCircle.start().y,0.,Look.model);
    else if(CircleQA)Car.reset(jd::driftPad.x,jd::driftPad.y-jd::PowerCircleReplay::radius,0.);
    else if(LoopQA>=0){
        Street.westDeck=true;
        const auto& loop=jd::loopCourse(LoopQA);
        const auto start=jd::place(loop.front());
        const double yaw=jd::bearing(start,jd::place(loop[1]));
        Car.reset(start.x-1.5*std::sin(yaw),start.y+1.5*std::cos(yaw),yaw,Look.model);
        Heading=FMath::RadiansToDegrees(yaw);
    }
    else if(SkidQA||DonutQA||BurnQA)Car.reset(125.,370.,0.,Look.model);
    else if(DirtQA)Car.reset(646.,-2680.,-UE_DOUBLE_HALF_PI,Look.model);
    else if(BridgeTrafficQA)Car.reset(1200.,jd::bridgeFinish.y-1.65,UE_DOUBLE_PI,Look.model);
    else if(BridgeRaceQA){
        // Start inside 798 so this replay must drive through the east wall.
        Car.reset(jd::bridgeEntrance.x-34.,jd::bridgeEntrance.y,0.,Look.model);
    }
    // Stage in the outbound lane within the meet area, clear of its cross street.
    else if(LocalTrafficQA || (!DriveTest && !RaceTest && !InputTest))Car.reset(MeetSpawn.x,MeetSpawn.y,MeetHeading,Look.model);
    else Car.reset(0,0,-UE_DOUBLE_HALF_PI,Look.model);
    // Replays choose their own assists independently of the player's car.
    if((!DriveTest && !RaceTest) || HighSpeedQA || CornerQA || WestQA || ServiceQA || (CircleQA && !PowerSlideQA) || LoopQA>=0)ApplyAssists();
    else if(BrakeQA || CircleQA)Car.absEnabled=true;
    else if(DonutQA)Car.tc.enabled=FParse::Param(FCommandLine::Get(),TEXT("JDSportTCTest"));
#else
    Car.reset(MeetSpawn.x,MeetSpawn.y,MeetHeading,Look.model);
    ApplyAssists();
#endif
    Tracks.Prepare(this);Effects.Prepare(this);Impacts.Prepare(this);
    Street.classify({Car.x,Car.y});Body(true);
#if !UE_BUILD_SHIPPING
    if(HighSpeedQA || CornerQA || ServiceQA || WestQA || CircleQA){
        for(auto& agent:Street.cars)agent.visible=false;
    }else if(LocalTrafficQA || TrafficContactQA || (!DriveTest && !RaceTest && !InputTest))
#endif
    {
        Street.enableTraffic();
        Street.refreshTraffic({Car.x,Car.y},{std::cos(Car.yaw),std::sin(Car.yaw)},0.,{});
    }
#if !UE_BUILD_SHIPPING
    else if(BridgeRaceQA || LoopQA>=0){
        // Isolate the course replay without changing the live traffic graph.
        for(int i=jd::Street::firstCivilian;i<Street.fleetSize();++i)Street.cars[i].visible=false;
        UE_LOG(LogTemp,Display,TEXT("JD bridge replay | civilian traffic off | rival and collisions enabled"));
    }
#endif
    for(int i=0;i<Street.fleetSize();i++)
        Fleet.Add(MakeBody(GetWorld(),FleetModel(i),i==0?1:i==1?2:i<jd::Street::firstCivilian?i+2:3));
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
        if(!InputTest && !DriveTest && !RaceTest){
            Title=CreateWidget<UJDTitleScreen>(Pilot,UJDTitleScreen::StaticClass());
            if(Title){
                Pilot->AwaitingStart=true;
                Title->AddToViewport(100);
            }
        }
        if(!Title)StartMotor();
    }
#if !UE_BUILD_SHIPPING
    LastFrame=FPlatformTime::Seconds();
    Trace=TEXT("time_s,x_m,y_m,v_kmh,gear,rpm,raw_throttle,raw_brake,raw_steer,steer_rad,beta_rad,yaw_rate,frontSlip,rearSlip,FL_N,FR_N,RL_N,RR_N,heat,checkpoint,rank,impact_count\n");
    UE_LOG(LogTemp,Display,TEXT("JingDrive READY | %s | pilot=%s | %d profile(s)"),UTF8_TO_TCHAR(Car.name(Car.car)),*GetNameSafe(Pilot),Car.count());
#endif
}
void AJDDriver::StartMotor(){
    if(Motor || FParse::Param(FCommandLine::Get(),TEXT("NoSound")))return;
    Motor=NewObject<USoundWaveProcedural>(this);
    Motor->SetSampleRate(24000);Motor->NumChannels=1;Motor->Duration=INDEFINITELY_LOOPING_DURATION;
    Motor->SoundGroup=SOUNDGROUP_Effects;Motor->bLooping=false;
    Mix();UGameplayStatics::SpawnSound2D(this,Motor,.45f);
}
int AJDDriver::FleetModel(int id){
    if(id==0)return 1;
    if(id<jd::Street::firstCivilian)return 9;
    return jd::Street::civilianModel(id);
}

void AJDDriver::RefreshTraffic(double dt,jd::Node player,jd::Node velocity){
    if(TrafficContactQA || Street.fleetSize()!=jd::Street::localFleet)return;
    TrafficRefresh-=dt;
    if(TrafficRefresh>0.)return;
    TrafficRefresh=.75;
    const FVector eye=Lens->GetComponentLocation();
    auto sheltered=[&](jd::Node p,bool westDeck){
        const FVector target=RoadPoint(p,145.,westDeck);
        const FVector across=FVector::CrossProduct(FVector::UpVector,target-eye).GetSafeNormal2D()*115.;
        // The roof and both sides must be hidden by street geometry.
        return GetWorld()->LineTraceTestByChannel(eye,target,ECC_Camera) &&
               GetWorld()->LineTraceTestByChannel(eye,target-across,ECC_Camera) &&
               GetWorld()->LineTraceTestByChannel(eye,target+across,ECC_Camera);
    };
    Street.refreshTraffic(player,{std::cos(Car.yaw),std::sin(Car.yaw)},std::hypot(velocity.x,velocity.y),sheltered);
}

#if !UE_BUILD_SHIPPING
void AJDDriver::CheckTrafficContact(){
    Raw={};
    if(FinishedTest)return;
    constexpr int last=jd::Street::localFleet-1;
    auto& target=Street.cars[last];
    if(!Stage){
        for(auto& car:Street.cars)car.visible=false;
        target=jd::Bot{};
        target.p={166.,418.};
        target.outOfService=true;
        Car.reset(125.,418.,0.,0);
        Previous.valid=false;
        Stage=1;
    }
    if(Clock>1.4)Raw.throttle=1.;
    if(ImpactCount==0 && Clock<8.)return;
    const bool pass=ImpactCount==1 && Car.damage.health<99.9 && target.damage.health<99.9 &&
        target.p.x>166. && target.healthOpacity()==1.f;
    UE_LOG(LogTemp,Display,TEXT("JD traffic contact %s | slot %d | player %.2f HP | civilian %.2f HP | impacts %d"),
        pass?TEXT("PASS"):TEXT("FAIL"),last,Car.damage.health,target.damage.health,ImpactCount);
    FinishedTest=true;
    UKismetSystemLibrary::QuitGame(this,Pilot,EQuitPreference::Quit,false);
}

void AJDDriver::ReportTraffic(){
    if(!LocalTrafficQA || Clock<TrafficReport)return;
    TrafficReport=Clock+4.;
    const FVector eye=Lens->GetComponentLocation();
    const FVector forward=Lens->GetForwardVector();
    const FVector playerForward=GetActorForwardVector();
    const jd::Node p{Car.x,Car.y};
    int near=0,seen=0,oncoming=0,following=0,highest=-1;
    for(int i=jd::Street::firstCivilian;i<Fleet.Num();++i){
        const auto& agent=Street.cars[i];
        if(!agent.visible || jd::dist(agent.p,p)>180.)continue;
        ++near;highest=i;
        const FVector roof=RoadPoint(agent.p,130.,agent.westDeck);
        if(FVector::DotProduct((roof-eye).GetSafeNormal(),forward)<.69 ||
           GetWorld()->LineTraceTestByChannel(eye,roof,ECC_Camera))continue;
        ++seen;
        const double head=playerForward.X*std::cos(agent.yaw)+playerForward.Y*std::sin(agent.yaw);
        if(head<-.70)++oncoming;
        if(head>.70)++following;
    }
    UE_LOG(LogTemp,Display,TEXT("JD traffic | player %.1f %.1f | within 180m %d | on-camera %d | oncoming %d | same direction %d | highest slot %d"),
        p.x,p.y,near,seen,oncoming,following,highest);
}
#endif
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
    if(TitleQA||DriveTest||RaceTest){Street.dirty=false;return;}
    const auto& Parts=Garage?SavedLook:Look;
    Profile->Model=Parts.model;Profile->Paint=Parts.paint;Profile->Rim=Parts.rim;Profile->Wing=Parts.wing;
    Profile->Credits=Street.credits;Profile->Rumble=Rumbling;
    Profile->Records.Reset();
    for(auto T:Street.best)Profile->Records.Add(T);
    const TCHAR* saveSlot=Slot;
#if !UE_BUILD_SHIPPING
    if(InputTest)saveSlot=TEXT("JingDrive_QA_Input");
#endif
    Street.dirty=!UGameplayStatics::SaveGameToSlot(Profile,saveSlot,0);
    if(Street.dirty)UE_LOG(LogTemp,Warning,TEXT("JingDrive could not save profile"));
}
void AJDDriver::ApplyAssists(){
    if(!Profile->TractionControl)Car.tc={};
    Car.tc.enabled=Profile->TractionControl;
    Car.escEnabled=Profile->StabilityControl;
    Car.absEnabled=Profile->AntiLockBrakes;
}
float AJDDriver::RespawnProgress() const{
    return float(std::clamp((FPlatformTime::Seconds()-RespawnStart)/RespawnHold,0.,1.));
}
void AJDDriver::PauseForRespawn(){
    Raw={};
    GameMenu=Map=Horn=false;
    Remainder=0.;
    if(Street.dirty)Store();
    if(Motor)Motor->ResetAudio();
    Crunch=Grind=HornGain=0.;
    // Only this pawn's real-time countdown continues. The world, AI, sky
    // and vehicle simulation stay on the exact substep that ended the drive.
    SetTickableWhenPaused(true);
    const bool paused=UGameplayStatics::SetGamePaused(this,true);
    RespawnStart=FPlatformTime::Seconds();
    UE_LOG(LogTemp,Display,TEXT("JD respawn %s | world paused %d | sim %.3f"),
        Wrecked()?TEXT("Wrecked"):TEXT("Busted"),int(paused),Clock);
}
void AJDDriver::TickRespawn(double now){
#if !UE_BUILD_SHIPPING
    // Keep recording frames when a replay is sampling. A pause isn't one long frame.
    if(!Timings.IsEmpty())Timings.Add(Elapsed);
    if(ServiceQA)CheckService();
    else if(PatrolTest)TestRoads();
#endif
    if(now-RespawnStart<RespawnHold)return;
    UE_LOG(LogTemp,Display,TEXT("JD respawn resume | world paused %d | real %.3f s | sim %.3f"),
        int(UGameplayStatics::IsGamePaused(this)),now-RespawnStart,Clock);
    UGameplayStatics::SetGamePaused(this,false);
    SetTickableWhenPaused(false);
    ReturnToMeet();
    if(Pilot){
        Pilot->SyncHeldButtons();
        // UE skips its normal camera update on a frame that began paused.
        Pilot->UpdateCameraManager(0.f);
    }
#if !UE_BUILD_SHIPPING
    if(ServiceQA || PatrolTest){
        // Measure the pause at unpause, before the screenshot stalls the next tick.
        BenchMark=now-RespawnStart;
        Shot(ServiceQA?TEXT("WreckReturn"):TEXT("BustedRespawn"));
    }
#endif
}
void AJDDriver::ReturnToMeet(){
    const TCHAR* reason=Wrecked()?TEXT("wrecked"):Street.heat==jd::Heat::Busted?TEXT("busted"):TEXT("menu");
    // Use the outbound staging lane when clear, with nearby alternatives on the plaza.
    constexpr jd::Node Positions[]={MeetSpawn,{7.5,-11.},{7.5,-5.},{2.7,-5.},
                                    {-5.8,-10.5},{-6.,-4.5},{6.5,6.5},{-6.5,7.}};
    jd::Node Site=MeetSpawn;
    double BestGap=-1.;
    for(const auto& Position:Positions){
        double Gap=1e6;
        const auto Check=[&](const jd::Bot& Bot){
            if(!Bot.visible)return;
            const jd::Node Ahead{Bot.p.x+std::cos(Bot.yaw)*Bot.speed*.28,
                                 Bot.p.y+std::sin(Bot.yaw)*Bot.speed*.28};
            Gap=std::min({Gap,jd::dist(Position,Bot.p),jd::dist(Position,Ahead)});
        };
        for(int i=1;i<Fleet.Num();++i)Check(Street.cars[i]);
        for(const auto& Bot:Parked)Check(Bot);
        if(Gap>BestGap){Site=Position;BestGap=Gap;}
        if(Gap>=4.9)break;
    }
    if(Garage){
        const bool Changed=Look.model!=SavedLook.model;
        Look=SavedLook;
        Garage=false;
        Body(Changed);
    }
    VehicleWrecked=false;
    Car.reset(Site.x,Site.y,MeetHeading,Look.model);
    MyArt.Art.Repair();
    ApplyAssists();
    Street.returnToMeet(Site);
    Raw={};
    DriveKeys={};
    Map=GameMenu=LookBack=Horn=false;
    GameMenuRow=MapTarget=0;
    ViewOverride=-1;
    Inspect=FVector2D::ZeroVector;
    QuitHold=OrbitWeight=ArmDistance=ChaseLift=CameraSpeed=RestTime=0.;
    CrashPulse=DamageNotice=RepairNotice=0.;
    for(auto& bot:Parked)bot.healthNotice=0.;
    Heading=FMath::RadiansToDegrees(MeetHeading);
    Tracks.ResetContacts();
    StepCar=-1;
    StepSuspension={};
    Previous.valid=false;
    SightTime=TrafficRefresh=0.;
    Eyes={};
    ProbeReset=true;
    Vehicles();
    Follow(0.f);
    if(Pilot && Pilot->PlayerCameraManager)Pilot->PlayerCameraManager->SetGameCameraCutThisFrame();
    UE_LOG(LogTemp,Display,TEXT("JD return to meet | %s | %.2f %.2f | %.1f HP | %d CR"),
        reason,Car.x,Car.y,Car.damage.health,Street.credits);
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
        if(Press(K::ReturnToMeet)){ReturnToMeet();return;}
        GameMenuRow=(GameMenuRow+Down+6)%6;
        if(!Press(K::Confirm) && !Press(K::MenuConfirm))return;
        switch(GameMenuRow){
        case 0: GameMenu=false; return;
        case 1: Profile->TractionControl=!Profile->TractionControl; break;
        case 2: Profile->StabilityControl=!Profile->StabilityControl; break;
        case 3: Profile->AntiLockBrakes=!Profile->AntiLockBrakes; break;
        case 4: ReturnToMeet(); return;
        case 5:
            Store();
#if !UE_BUILD_SHIPPING
            if(InputTest){
                FinishedTest=true;
                UE_LOG(LogTemp,Display,TEXT("JD input PASS | menu exit selected"));
                UE_LOG(LogTemp,Display,TEXT("JD input COMPLETE"));
            }
#endif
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
    const bool brakeKey=Pilot->BrakeKey();
    // W+S commands both pedals in the current gear, even when backing up.
    if(brakeKey && Raw.keyboardThrottle && Raw.throttle>.5)Raw.reverse=Car.gear<0;
    DriveKeys.select(Raw,brakeKey);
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
        DriveKeys={};Raw={};return;
    }
    if(Map){
        constexpr int Options=jd::destinationCount+jd::roadsideServiceCount+1;
        MapTarget=(MapTarget+Across+Down+Options)%Options;
        if(Cancel||atlas)Map=false;
        if(Press(K::Confirm)){
            if(!Street.racing){
                if(MapTarget<jd::destinationCount)Street.choose(MapTarget);
                else Street.chooseService(MapTarget-jd::destinationCount);
            }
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
#if !UE_BUILD_SHIPPING
    if(Press(K::Debug))Telemetry=!Telemetry;
#endif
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
#if !UE_BUILD_SHIPPING
    if(HandlingQA())BenchInput(Dt);
    if(LoopQA>=0 && Street.racing)Raw=jd::loopReplayInput(Car,Street);
#endif
    jd::Node Old{Car.x,Car.y};
    const double yawBefore=Car.yaw;
    // A tyre crosses the edge of a shoulder over a finite contact patch.
    const double grip=jd::looseSurface(Car.x,Car.y)?.64:1.;
    Car.surfaceGrip+=(grip-Car.surfaceGrip)*(1.-std::exp(-Dt*25.));
    const auto grade=jd::groundGradient(Old,Street.westDeck);
    Car.grade=grade.x*std::cos(Car.yaw)+grade.y*std::sin(Car.yaw);
    const bool fixed=Street.countdown>0 || Street.heat==jd::Heat::Busted || Garage;
    if(fixed){
        Tracks.ResetContacts();Effects.Step(Car,Dt,Street.westDeck,false);
        Car.u=Car.v=Car.r=0.;
        Car.tc.release();
        Car.gasKey={};
        Car.steeringKeys={};
        DriveKeys={};
        for(auto& W:Car.omega)W=0;
    }else{
        DriveKeys.apply(Raw,Car,Dt);
        Car.step(Raw,Dt);
        Tracks.Record(Car,Raw,Dt,Street.westDeck);
        Effects.Step(Car,Dt,Street.westDeck);
    }
    jd::Node P{Car.x,Car.y};
    SightTime-=Dt;
    if(SightTime<=0){
        SightTime=.1;
        for(int i=0;i<jd::Street::patrols;i++){
            jd::Node Patrol=Street.cars[i+1].p;
            Eyes[i]=jd::dist(P,Patrol)<180. && jd::sameLevel(P,Street.westDeck,Patrol,Street.cars[i+1].westDeck) && !GetWorld()->LineTraceTestByChannel(
                RoadPoint(P,115,Street.westDeck),RoadPoint(Patrol,115,Street.cars[i+1].westDeck),ECC_Visibility);
        }
    }
    ResolveTraffic(Dt,Old,yawBefore,fixed);
    // Use the swept, collision-resolved pose. Crossing a street under
    // the viaduct never changes level, even directly below a start gate.
    jd::updateDeck(Street.westDeck,Old,{Car.x,Car.y});
    AdvanceStepRide(Old,yawBefore,Dt);
    // Finish collision and kerb damage first. A fatal hit on the edge of
    // a repair zone cannot be undone by crossing it in the same substep.
    if(!fixed && Street.heat!=jd::Heat::Busted){
        if(Car.damage.health<=0.){
            Street.cancel();
            Map=GameMenu=false;
            Raw={};
            VehicleWrecked=true;
            UE_LOG(LogTemp,Display,TEXT("JD wrecked at %.2f %.2f | %.2f HP"),Car.x,Car.y,Car.damage.health);
        }else if(Car.damage.health<100. || Street.serviceTarget>=0){
            const int zone=jd::enteredServiceZone(Old,{Car.x,Car.y},Street.westDeck);
            if(zone>=0){
                if(zone>=jd::meetingCount && zone-jd::meetingCount==Street.serviceTarget)Street.choose(-1);
                if(Car.damage.health<100.){
                    UE_LOG(LogTemp,Display,TEXT("JD service crossing %d | %.2f HP | %.1f km/h"),
                        zone,Car.damage.health,3.6*std::hypot(Car.u,Car.v));
                    Repair();
                }
            }
        }
    }
    Impacts.Step(Car,Dt,Street.westDeck);
#if !UE_BUILD_SHIPPING
    if(KeyCircleQA)KeyCircle.observe(Car,Raw);
    else if(CircleQA)Circle.observe(Car,PowerSlideQA);
#endif
    Clock+=Dt;
}
// Keep gameplay on exact 120 Hz steps and present a coherent point between
// the last two. The camera, wheels and body share one interpolation phase.
void AJDDriver::RememberPose(){
    Previous={Car.x,Car.y,Car.yaw,Car.steer,Car.pitch,Car.roll,{},true};
    Previous.stepRide=StepSuspension.body;
    Previous.stepWheels=StepSuspension.wheels;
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
    const double heave=mix(Previous.stepRide.heave,StepSuspension.body.heave);
    const double pitch=mix(Previous.stepRide.pitch,StepSuspension.body.pitch);
    const double roll=mix(Previous.stepRide.roll,StepSuspension.body.roll);
    auto Place=RoadPoint(P,2.4+heave*100.,Street.westDeck);
    auto Direction=RoadPose(P,Previous.yaw+a*jd::wrap(Car.yaw-Previous.yaw),Street.westDeck);
    Direction.Pitch+=FMath::RadiansToDegrees(std::atan(pitch));
    Direction.Roll+=FMath::RadiansToDegrees(std::atan(roll));
    SetActorLocationAndRotation(Place,Direction);
    MyArt.Owner->SetActorLocationAndRotation(Place,Direction);
    double wheels[4],travel[4];
    for(int i=0;i<4;++i){
        wheels[i]=mix(Previous.spin[i],Car.spin[i]);
        const double x=(i<2?.5:-.5)*Car.setup.wheelbase,y=(i%2?.5:-.5)*Car.setup.track;
        const double floor=mix(Previous.stepWheels[i],StepSuspension.wheels[i]);
        travel[i]=100.*FMath::Clamp(floor-heave-x*pitch+y*roll,-.14,.14);
    }
    MyArt.Art.Pose(mix(Previous.steer,Car.steer),mix(Previous.pitch,Car.pitch),mix(Previous.roll,Car.roll),wheels,travel);
    MyArt.Art.SetNight(Lamps);
    MyArt.Art.Brakes(Car.brake>.07||Raw.handbrake>.1,Car.gear<0);
    for(int i=0;i<Fleet.Num();i++){
        auto& Agent=Street.cars[i];
        auto& View=Fleet[Agent.patrolUnit?Agent.patrolUnit:i];
        if(View.SpawnSerial!=Agent.spawnSerial){
            View.Art.Repair();
            View.SpawnSerial=Agent.spawnSerial;
        }
        const bool Show=Agent.visible && jd::dist(P,Agent.p)<jd::Street::drawDistance;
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
        View.Owner->SetActorLocationAndRotation(RoadPoint(q,2.4,Agent.westDeck),RoadPose(q,yaw,Agent.westDeck));
        View.Art.SetNight(Lamps);
        if(Agent.patrolUnit){
            View.Art.PatrolPose(Clock+Remainder,yaw,Agent.speed,angle);
            View.Art.Siren(Street.wanted()&&i<=Street.policeCount&&!Agent.outOfService,(int(Clock*8)+Agent.patrolUnit)%2!=0);
            continue;
        }
        double Spin[]={angle,angle,angle,angle};
        View.Art.Pose(0,0,0,Spin);
        View.Art.Brakes(Agent.braking);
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
// Use rendered roof positions so bars follow the interpolated cars and stay
// with the physical patrol unit when pursuit order changes.
void AJDDriver::VisibleHealth(HealthMarkers& Markers) const{
    if(!Pilot || !Lens)return;
    int32 width=0,height=0;
    Pilot->GetViewportSize(width,height);
    if(width<=0 || height<=0)return;
    const auto eye=Lens->GetComponentLocation();
    const auto add=[&](const jd::Bot& bot,const FJDVisual& view,bool rival,bool parked){
        const float opacity=bot.healthOpacity();
        if(opacity<=0.f || bot.westDeck!=Street.westDeck || !bot.visible || !view.Owner || view.Owner->IsHidden())return;
        const bool police=bot.patrolUnit!=0;
        const float range=police || rival?78.f:bot.damage.health<100.?46.f:parked?14.f:25.f;
        const float distance=float(jd::dist({Car.x,Car.y},bot.p));
        if(distance>=range)return;
        const FVector top=view.Owner->GetActorLocation()+FVector(0.,0.,police?187.:167.);
        FVector2D pixel;
        if(!Pilot->ProjectWorldLocationToScreen(top,pixel) || pixel.X<=0. || pixel.X>=width ||
           pixel.Y<=0. || pixel.Y>=height)return;
        if(GetWorld()->LineTraceTestByChannel(eye,top,ECC_Visibility))return;
        Markers.Add(HealthMarker{FVector2f(float(pixel.X/width),float(pixel.Y/height)),distance,range,
            float(bot.damage.health*.01),opacity,police,rival,bot.outOfService});
    };
    for(int i=0;i<Fleet.Num();++i){
        const auto& bot=Street.cars[i];
        add(bot,Fleet[bot.patrolUnit?bot.patrolUnit:i],i==0,false);
    }
    for(int i=0;i<Parked.Num();++i)add(Parked[i],Stationary[i],false,true);
}
// The material keeps its HDR fallback until the scene has been assembled.
// Six-face capture is reserved for a settled stop or garage preview.
void AJDDriver::ReflectStreet(){
    static const bool disabled=!UE_BUILD_SHIPPING && FParse::Param(FCommandLine::Get(),TEXT("JDNoStreetProbe"));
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
#if !UE_BUILD_SHIPPING
    if(NoShots)UE_LOG(LogTemp,Display,TEXT("JD street reflection | sim %.3f s | elapsed %.3f s | x %.2f y %.2f"),
        Clock,Elapsed,Car.x,Car.y);
#endif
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
        // Mount ahead of the windscreen and above the bonnet, over the front axle.
        Eye=Center+GetActorForwardVector()*(50.*Car.setup.wheelbase)+GetActorUpVector()*118.;
        Focus=Eye+FRotator(Tilt-5.,Desired,0).Vector()*1500.;Fov=84.;
    }else{
        FVector Forward=FRotator((LookBack?-1:1)*Tilt,Heading+(LookBack?180:0),0).Vector();
        const double Far=View==1?1.:0.;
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
    const double Now=FPlatformTime::Seconds();
#if !UE_BUILD_SHIPPING
    const double Delta=Now-LastFrame;LastFrame=Now;Elapsed+=Delta;
    FPS=FMath::Lerp(FPS,1./std::max(.001,Delta),.08);
    if(TitleQA)CheckTitle();
#endif
    if(Title){
        // Keep the media clock running without advancing the city, the
        // simulation accumulator or the driver's command state.
        if(Pilot->AwaitingStart)return;
        Title->RemoveFromParent();
        Title=nullptr;
        Pilot->SyncHeldButtons();
        StartMotor();
        return;
    }
    if(Respawning()){TickRespawn(Now);return;}
    const bool wasInMenu=GameMenu;
#if !UE_BUILD_SHIPPING
    if(WestQA)CheckWest();
    else if(ServiceQA)CheckService();
    else if(LoopQA>=0)CheckLoop();
    else if(CrashTest)CollisionCheck();
    else if(TrafficContactQA)CheckTrafficContact();
    else if(LightQA){Handle();LightCheck();}
    else if(Survey||HandlingQA())Raw={};else if(DriveTest||RaceTest)RunTest();else Handle();
    if(InputTest)CheckInputs();
#else
    Handle();
#endif
    // Menu commands consume the closing frame. Resume with live pedal input
    // on the next tick instead of running a physics step with cleared inputs.
    if(GameMenu || wasInMenu){Car.gasKey={};Car.steeringKeys={};DriveKeys={};return;}
#if !UE_BUILD_SHIPPING
    if(Clip && RaceTest)Dt=1.f/30.f;
    // After the real-time abort test, each injected input frame represents
    // two physics steps. Capture stalls must not extend a W or S press.
    if(InputTest && KeyFrame>=110)Dt=1.f/60.f;
    // Accelerate long automated circuit replays, retaining every 120 Hz step.
    if(LoopQA>=0 || CircleQA)Dt=1.f/12.f;
    if(WestQA)Dt=1.f/24.f;
#endif
    Remainder+=std::min(.125,double(Dt));
    constexpr double H=1./120.;
    while(Remainder>=H){
        if(Remainder<2*H)RememberPose();
        Step(H);
        Remainder-=H;
        if(Respawning()){PauseForRespawn();return;}
    }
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
#if !UE_BUILD_SHIPPING
    ReportTraffic();
    if(HandlingQA())BenchView();
    if(Survey)SurveyStreet();
#endif
    if(Environment)Environment->CityLights(Lens->GetComponentLocation());
    Effects.Draw(this,Lens->GetComponentLocation());
    Impacts.Draw(this,Lens->GetComponentLocation());
#if !UE_BUILD_SHIPPING
    if(CrashTest || TrafficContactQA || LightQA || ServiceQA || WestQA)return;
    if(Survey)return;
    if(HandlingQA())return;
    if(PatrolTest && (Stage==2 || Stage==3)){
        const auto T=Fleet[Street.cars[1].patrolUnit].Owner->GetActorTransform();
        auto E=T.TransformPosition(FVector(555,-435,114)),F=T.TransformPosition(FVector(12,0,76));
        Lens->SetWorldLocationAndRotation(E,(F-E).Rotation());
        Lens->SetFieldOfView(49.);
    }
#endif
    ShakeTime-=Dt;
    if(ShakeTime<=0 && Pilot){
        ShakeTime=.095;
        float Amplitude=Rumbling && Pad?FMath::Clamp(.045*std::abs(Car.ay)+CrashPulse,0.,1.):0;
        if(Amplitude>.04)Pilot->PlayDynamicForceFeedback(Amplitude,.105f,true,true,true,true);
    }
#if !UE_BUILD_SHIPPING
    if(DriveTest||RaceTest)CheckDrive();
#endif
}
void AJDDriver::EndPlay(const EEndPlayReason::Type Why){
    if(Title){Title->RemoveFromParent();Title=nullptr;}
#if !UE_BUILD_SHIPPING
    if((DriveTest||RaceTest)&&!FinishedTest)WriteReport();
#endif
    Super::EndPlay(Why);
}
