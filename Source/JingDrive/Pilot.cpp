#include "Driver.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "InputKeyEventArgs.h"
#include "Misc/ConfigCacheIni.h"

namespace {
struct FJDPair { const TCHAR* Label; FKey Key; FKey Pad; };
const FJDPair Bindings[]={
    {TEXT("Gas"),EKeys::W,EKeys::Gamepad_RightTriggerAxis},
    {TEXT("Brake"),EKeys::S,EKeys::Gamepad_LeftTriggerAxis},
    {TEXT("Left"),EKeys::A,{}},{TEXT("Right"),EKeys::D,{}},
    {TEXT("Steer"),{},EKeys::Gamepad_LeftX},
    {TEXT("Handbrake"),EKeys::SpaceBar,EKeys::Gamepad_FaceButton_Bottom},
    {TEXT("Reverse"),{},EKeys::Gamepad_LeftShoulder},
    {TEXT("Rear"),EKeys::Q,EKeys::Gamepad_RightThumbstick},
    {TEXT("Camera"),EKeys::C,EKeys::Gamepad_FaceButton_Top},
    {TEXT("Map"),EKeys::M,EKeys::Gamepad_Special_Left},
    {TEXT("Confirm"),EKeys::F,EKeys::Gamepad_FaceButton_Left},
    {TEXT("Cancel"),EKeys::X,EKeys::Gamepad_FaceButton_Right},
    {TEXT("Garage"),EKeys::G,EKeys::Gamepad_RightShoulder},
#if UE_BUILD_SHIPPING
    {}, // Keep command indices stable without a telemetry binding.
#else
    {TEXT("Debug"),EKeys::T,{}},
#endif
    {TEXT("Vibration"),EKeys::V,{}},{TEXT("Up"),EKeys::Up,EKeys::Gamepad_DPad_Up},
    {TEXT("Down"),EKeys::Down,EKeys::Gamepad_DPad_Down},
    {TEXT("Previous"),EKeys::Left,EKeys::Gamepad_DPad_Left},
    {TEXT("Next"),EKeys::Right,EKeys::Gamepad_DPad_Right},
    {TEXT("HideUI"),EKeys::F9,{}},{TEXT("Menu"),EKeys::Escape,EKeys::Gamepad_Special_Right},
    {TEXT("MapAlt"),EKeys::Tab,{}},{TEXT("Horn"),EKeys::H,{}},
    {TEXT("NextLight"),EKeys::N,{}},{TEXT("HoldTime"),EKeys::P,{}},
    {TEXT("TractionControl"),EKeys::J,{}},{TEXT("StabilityControl"),EKeys::K,{}},
    {TEXT("CycleAssists"),{},EKeys::Gamepad_LeftThumbstick},
    {TEXT("AntiLockBrakes"),EKeys::L,{}},{TEXT("AssistMenu"),EKeys::F2,{}},
    {TEXT("MenuConfirm"),EKeys::Enter,{}},{TEXT("ReturnToMeet"),EKeys::Home,{}}
};
static_assert(UE_ARRAY_COUNT(Bindings)==int(EJDCommand::Count));
}
void AJDPilot::BeginPlay(){
    Super::BeginPlay();
    if(!IsLocalPlayerController())return;
    Context=NewObject<UInputMappingContext>(this);
    for(auto& Row:Bindings){
        auto* Action=NewObject<UInputAction>(this);
        Action->ValueType=EInputActionValueType::Axis1D;
        Actions.Add(Action);
        if(!Row.Label){
            // Ignore even a saved key remap for a command omitted from this build.
            Keys.AddDefaulted(2);
            continue;
        }
        for(int i=0;i<2;i++){
            FKey Key=i?Row.Pad:Row.Key;
            FString Text;
            const TCHAR* device=i?TEXT(".Pad"):TEXT(".Key");
            const auto section=TEXT("JingDrive.Bindings");
            if(GConfig->GetString(section,*(FString(Row.Label)+device),Text,GInputIni) ||
               (&Row==&Bindings[int(EJDCommand::Menu)] && GConfig->GetString(section,*(FString(TEXT("Quit"))+device),Text,GInputIni))){
                FKey Remap{FName(*Text)};
                if(Remap.IsValid())Key=Remap;
            }
            Keys.Add(Key);
            if(Key.IsValid())Context->MapKey(Action,Key);
        }
    }
    if(auto* Subsystem=ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer())){
        Subsystem->AddMappingContext(Context,10);
    }
    SetInputMode(FInputModeGameOnly());
    SetShowMouseCursor(false);
}
bool AJDPilot::InputKey(const FInputKeyEventArgs& Params){
    // Listen at the controller boundary so even unmapped keys can start.
    // Mouse movement, stick drift and key repeats cannot dismiss the movie.
    if(AwaitingStart){
        if(Params.Event==IE_Pressed && Params.Key.IsValid() && !Params.Key.IsAnalog() &&
           Params.Key!=EKeys::MouseScrollUp && Params.Key!=EKeys::MouseScrollDown){
            StartButton=Params.Key;
            AwaitingStart=false;
            UsingPad=Params.IsGamepad();
        }
        return true;
    }
    // Consume the whole press so F cannot enter a race and Escape cannot
    // open the menu. A fresh press is valid even after a lost key-up.
    if(StartButton.IsValid() && Params.Key==StartButton){
        if(Params.Event==IE_Repeat)return true;
        StartButton=FKey();
        if(Params.Event==IE_Released)return true;
    }
    // Preserve press order even if both steering keys arrive in one frame.
    // OS repeats from the first key must not undo a deliberate reversal.
    if(Params.Event==IE_Pressed && Params.Key.IsValid()){
        auto mapped=[&](EJDCommand command){
            const int i=2*int(command);
            return Keys.IsValidIndex(i+1) && (Keys[i]==Params.Key || Keys[i+1]==Params.Key);
        };
        const bool left=mapped(EJDCommand::Left),right=mapped(EJDCommand::Right);
        if(left || right)LastSteerSide=int(right)-int(left);
    }
    return Super::InputKey(Params);
}
void AJDPilot::FlushPressedKeys(){
    Super::FlushPressedKeys();
    LastSteerSide=0;
    GasKeyActive=false;
    // Losing focus cancels a press outright, including any pedal travel
    // carried between taps. The simulation may be suspended until refocus.
    if(auto* driver=Cast<AJDDriver>(GetPawn())){
        driver->Raw={};
        driver->DriveKeys={};
        driver->Car.gasKey={};
        driver->Car.steeringKeys={};
    }
}
double AJDPilot::Value(EJDCommand Key) const {
    const auto* Input=Cast<UEnhancedPlayerInput>(PlayerInput);
    return Input && Actions.IsValidIndex(int(Key)) ? Input->GetActionValue(Actions[int(Key)]).Get<float>():0.;
}
bool AJDPilot::Held(EJDCommand Key) const {return Value(Key)>.5;}
bool AJDPilot::Pressed(EJDCommand Key) const {return Edges[int(Key)];}
void AJDPilot::SyncHeldButtons(){
    // PlayerTick stops during world pause but the controller still processes
    // physical keys. Don't interpret a button held through respawn as a tap.
    for(int i=0;i<Actions.Num();++i){
        Edges[i]=false;
        Previous[i]=(Keys[2*i].IsValid() && IsInputKeyDown(Keys[2*i])) ||
                    (Keys[2*i+1].IsValid() && IsInputKeyDown(Keys[2*i+1]));
    }
}
bool AJDPilot::BrakeKey() const {
    const int i=2*int(EJDCommand::Brake);
    if(!Keys.IsValidIndex(i+1) || !Keys[i].IsValid() || Keys[i].IsAnalog())return false;
    return IsInputKeyDown(Keys[i]) && (!Keys[i+1].IsValid() || GetInputAnalogKeyState(Keys[i+1])==0.f);
}
void AJDPilot::PlayerTick(float Dt){
    Super::PlayerTick(Dt);
    // The trigger can be used with A/D, and W with the stick. Track the
    // accelerator binding separately through gaps between digital presses.
    const int gas=2*int(EJDCommand::Gas);
    if(Keys.IsValidIndex(gas) && Keys[gas].IsValid() && !Keys[gas].IsAnalog() && IsInputKeyDown(Keys[gas]))
        GasKeyActive=true;
    else if(Value(EJDCommand::Gas)>0.)GasKeyActive=false;
    for(int i=0;i<Actions.Num();i++){
        const bool Down=Held(EJDCommand(i));
        Edges[i]=Down&&!Previous[i];Previous[i]=Down;
        for(int j=0;j<2;j++){
            const FKey& Key=Keys[2*i+j];
            if(Key.IsValid() && FMath::Abs(GetInputAnalogKeyState(Key))>.12f)UsingPad=(j!=0);
        }
    }
}
jd::Input AJDPilot::Sample() const {
    using K=EJDCommand;
    jd::Input Raw;
    Raw.reverse=Held(K::Reverse);
    Raw.throttle=Value(K::Gas);
    Raw.keyboardThrottle=GasKeyActive && !Raw.reverse;
    Raw.brake=Value(K::Brake);
    // The last device that changed the button hints is independent of
    // steering. Read even the smallest stick corrections before shaping.
    const double left=Value(K::Left),right=Value(K::Right);
    const bool digital=left>.5 || right>.5;
    Raw.steer=digital?right-left:Value(K::Wheel);
    if(left>.5 && right>.5)Raw.steer=LastSteerSide;
    Raw.handbrake=Value(K::EBrake);
    Raw.gamepad=!digital && Raw.steer!=0.;
    return Raw;
}
