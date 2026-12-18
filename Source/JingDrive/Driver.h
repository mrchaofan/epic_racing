#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/SaveGame.h"
#include "DriveSim.h"
#include "KeyboardDrive.h"
#if !UE_BUILD_SHIPPING
#include "KeyCircleReplay.h"
#include "PowerCircleReplay.h"
#endif
#include "DayClock.h"
#include "Street.h"
#include "RoadSteps.h"
#include "CarArt.h"
#include "TyreTracks.h"
#include "TyreEffects.h"
#include "ImpactFX.h"
#include "Driver.generated.h"

class UInputAction;
class UInputMappingContext;
class UCameraComponent;
class USoundWaveProcedural;
class UJDTitleScreen;

UCLASS()
class UJDProfile : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY() int32 Model=0;
    UPROPERTY() int32 Paint=0;
    UPROPERTY() int32 Rim=0;
    UPROPERTY() bool Wing=true;
    UPROPERTY() int32 Credits=0;
    // Retain the legacy field for save games made before assists were removed.
    UPROPERTY() int32 Level=1;
    UPROPERTY() bool Rumble=true;
    UPROPERTY() bool TractionControl=true;
    UPROPERTY() bool StabilityControl=false;
    UPROPERTY() bool AntiLockBrakes=true;
    UPROPERTY() TArray<double> Records;
};

UCLASS()
class AJDState : public AGameStateBase
{
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadOnly) int32 ActivePatrols=0;
    UPROPERTY(BlueprintReadOnly) bool InRace=false;
    UPROPERTY(BlueprintReadOnly) int32 Ranking=0;
};

UCLASS()
class AJDMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AJDMode();
    void StartPlay() override;
    jd::DayClock Day;
    void AdvanceDay(double Dt);
    void CityLights(const FVector& Eye);
private:
    UPROPERTY() TObjectPtr<AActor> District;
    UPROPERTY() TObjectPtr<class UDirectionalLightComponent> Sun;
    UPROPERTY() TObjectPtr<class UDirectionalLightComponent> Bounce;
    UPROPERTY() TObjectPtr<class USkyLightComponent> Fill;
    UPROPERTY() TObjectPtr<class UExponentialHeightFogComponent> Haze;
    UPROPERTY() TObjectPtr<class UMaterialParameterCollection> Parameters;
    UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> Firmament;
};

enum class EJDCommand : uint8 {
    Gas, Brake, Left, Right, Wheel, EBrake, Reverse, Rear, View, Atlas, Confirm, Cancel,
    Shop, Debug, Vibrate, Up, Down, Prev, Next, Hide, Menu, MapAlt, Horn, NextLight, HoldTime,
    TractionControl, StabilityControl, CycleAssists, AntiLockBrakes, AssistMenu, MenuConfirm, ReturnToMeet, Count
};

UCLASS()
class AJDPilot : public APlayerController
{
    GENERATED_BODY()
public:
    void BeginPlay() override;
    void PlayerTick(float Dt) override;
    bool InputKey(const FInputKeyEventArgs& Params) override;
    void FlushPressedKeys() override;
    bool AwaitingStart=false;
    jd::Input Sample() const;
    bool Held(EJDCommand Key) const;
    bool Pressed(EJDCommand Key) const;
    void SyncHeldButtons();
    bool BrakeKey() const;
    bool UsingPad=false;
private:
    UPROPERTY() TObjectPtr<UInputMappingContext> Context;
    UPROPERTY() TArray<TObjectPtr<UInputAction>> Actions;
    TArray<FKey> Keys;
    FKey StartButton;
    bool GasKeyActive=false;
    int LastSteerSide=0;
    bool Previous[int(EJDCommand::Count)]{}, Edges[int(EJDCommand::Count)]{};
    double Value(EJDCommand Key) const;
};

struct FJDVisual {
    AActor* Owner=nullptr;
    FCarArt Art;
    uint32 SpawnSerial=0;
};

UCLASS()
class AJDDriver : public APawn
{
    GENERATED_BODY()
public:
    AJDDriver();
    void BeginPlay() override;
    void Tick(float Dt) override;
    void EndPlay(const EEndPlayReason::Type Why) override;
    jd::Sim Car;
    jd::Input Raw;
    jd::KeyboardDrive DriveKeys;
    jd::Street Street;
    jd::Outfit Look;
    bool WingCompatible=true;
    bool Map=false, Garage=false, Pad=false, Clean=false, Rumbling=true;
    bool GameMenu=false;
    int GameMenuRow=0;
    int CameraMode=0, MenuRow=0, MapTarget=1;
    double TimeNotice=0,AssistNotice=0,LocalHour=14.35;
    bool TimeHeld=false;
    float Night=0,Lamps=0;
    double QuitHold=0;
#if !UE_BUILD_SHIPPING
    bool Telemetry=false;
    double FPS=0;
#endif
    double DamageNotice=0,RepairNotice=0;
    bool Wrecked() const {return VehicleWrecked;}
    bool OnTitle() const {return Title!=nullptr;}
    bool Respawning() const {return Wrecked() || Street.heat==jd::Heat::Busted;}
    float RespawnProgress() const;
    struct HealthMarker {
        FVector2f Position;
        float Distance,Range,Health,Opacity;
        bool Police,Rival,Disabled;
    };
    using HealthMarkers=TArray<HealthMarker,TInlineAllocator<32>>;
    void VisibleHealth(HealthMarkers& Markers) const;
private:
    UPROPERTY(Transient) TObjectPtr<UJDTitleScreen> Title;
#if UE_BUILD_SHIPPING
    static constexpr bool TitleQA=false, InputTest=false, DriveTest=false, RaceTest=false;
    static constexpr bool Survey=false, TrafficContactQA=false;
#else
    bool TitleQA=false, InputTest=false, DriveTest=false, RaceTest=false;
    bool Survey=false, TrafficContactQA=false;
    void CheckTitle();
#endif
    void StartMotor();
    UPROPERTY() TObjectPtr<UCameraComponent> Lens;
    UPROPERTY() TObjectPtr<USoundWaveProcedural> Motor;
    UPROPERTY() TObjectPtr<UJDProfile> Profile;
    UPROPERTY() TObjectPtr<AJDPilot> Pilot;
    UPROPERTY() TObjectPtr<AJDState> State;
    TArray<FJDVisual> Fleet;
    FJDVisual MyArt;
    FJDTyreTracks Tracks;
    FJDTyreEffects Effects;
    FVector2D Inspect=FVector2D::ZeroVector;
    bool Horn=false;
    double HornGain=0.,OrbitAngle=0.,OrbitWeight=0.;
#if !UE_BUILD_SHIPPING
    bool BrakeQA=false,SkidQA=false,DonutQA=false,BurnQA=false,DirtQA=false,HighSpeedQA=false,CornerQA=false;
    bool CircleQA=false,PowerSlideQA=false,KeyCircleQA=false;
    jd::KeyCircleReplay KeyCircle;
    jd::PowerCircleReplay Circle;
    void CircleView();
    bool HandlingQA() const {return BrakeQA||SkidQA||DonutQA||BurnQA||DirtQA||HighSpeedQA||CornerQA||CircleQA;}
    bool CrashChecksPassed=false;
    double BenchTime=0.,BenchMark=0.,BenchDistance=0.,SlideDuration=0.,MaxBeta=0.;
    double LaunchTrim=0.,LaunchMean=0.,LaunchPeak=0.,LaunchStep=0.,LaunchOverspeed=0.;
    void BenchInput(double Dt);
    void BenchView();
#endif
    UPROPERTY() TObjectPtr<class USceneCaptureComponentCube> StreetCamera;
    UPROPERTY() TObjectPtr<class UTextureRenderTargetCube> StreetTarget;
    UPROPERTY() TObjectPtr<AJDMode> Environment;

    struct Motion {
        double x=0,y=0,yaw=0,steer=0,pitch=0,roll=0,spin[4]{};
        bool valid=false;
        jd::StepRide stepRide{};
        jd::WheelSteps stepWheels{};
    } Previous;
    jd::StepSuspension StepSuspension;
    jd::Node StepPosition{};
    double StepYaw=0.;
    int StepCar=-1;
    void AdvanceStepRide(jd::Node old,double yaw,double dt);
    struct AgentPose {jd::Node p{};double yaw=0,spin=0;bool visible=false;};
    AgentPose Before[jd::Street::localFleet]{};
    static constexpr int ParkingSlots=12;
    static int FleetModel(int id);
    double TrafficRefresh=0.;
    void RefreshTraffic(double dt,jd::Node player,jd::Node velocity);
    double CameraSpeed=0,ArmDistance=0,RestTime=0;
    void RememberPose();
    bool ProbeReset=true;
    void ReflectStreet();
    jd::Outfit SavedLook;
    TArray<jd::Bot> Parked;
    TArray<FJDVisual> Stationary;
    FJDImpactFX Impacts;
    double CrashPulse=0.,CrashSide=0.,Crunch=0.,Grind=0.,BoomPhase=0.;
    double LastImpact=-1.,MaxOverlap=0.,ChaseLift=0.;
    int CompressionRun=0,LongestCompression=0;
    double CameraVehicleFloor(FVector eye) const;
    FVector CameraClearance(FVector eye,FVector centre,float dt);
    void Repair();
    void ResolveTraffic(double Dt,jd::Node origin,double yaw,bool fixed);
    jd::Street::Sight Eyes{};
    bool LookBack=false;
    int ViewOverride=-1, ImpactCount=0;
#if !UE_BUILD_SHIPPING
    bool CrashTest=false, Clip=false, FinishedTest=false;
    bool LightQA=false, NoShots=false, RouteTest=false, PatrolTest=false;
    bool LocalTrafficQA=false, BridgeTrafficQA=false;
    double TrafficReport=0.;
    std::vector<int> Tour;
    void ReportTraffic();
    void CheckTrafficContact();
    void LightCheck();
    void TestRoads();
    void SurveyStreet();
    bool CheckCameraClearance();
    void CollisionCheck();
    void CheckStreetProps();
    void CheckCurb();
    void CheckInputs();
    int KeyFrame=0;
    bool BridgeRaceQA=false,ServiceQA=false,WestQA=false;
    int LoopQA=-1;
    void CheckLoop();
    void CheckService();
    void CheckWest();
    double BridgePeak=0.;
    int Stage=0;
    double Elapsed=0, LastFrame=0, LastLog=0;
    TArray<double> Timings;
    FString Trace;
    void CheckDrive();
    void RunTest();
    void Shot(const FString& Label);
    void WriteReport();
#endif
    double Clock=0, Remainder=0, Heading=-90, LookTime=0, SightTime=0, ShakeTime=0;
    double SoundTime=0, Pulse=0, Whine=0, MotorHz=58;
    uint32 Noise=123456;
    void Body(bool Rebuild);
    void Store();
    void ApplyAssists();
    bool VehicleWrecked=false;
    double RespawnStart=0.;
    void PauseForRespawn();
    void TickRespawn(double now);
    void ReturnToMeet();
    void Handle();
    void Step(double Dt);
    void Follow(float Dt);
    void Mix();
    void Vehicles();
};
