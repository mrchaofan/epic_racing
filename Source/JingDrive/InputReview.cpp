#include "Driver.h"

#if !UE_BUILD_SHIPPING
#include "TitleScreen.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "InputKeyEventArgs.h"

// Inject at the controller boundary. This exercises the runtime mapping context,
// command edges, garage transactions and SaveGame serializer without a physical pad.
void AJDDriver::CheckInputs(){
    if(!Pilot || Clock<1 || FinishedTest)return;
    auto* Viewport=GetWorld()->GetGameViewport()->Viewport;
    const FInputDeviceId Device=FInputDeviceId::CreateFromInternalId(0);
    auto Key=[&](int Start,FKey KeyCode,int Duration=3){
        if(KeyFrame==Start||KeyFrame==Start+Duration)Pilot->InputKey(FInputKeyEventArgs(
            Viewport,Device,KeyCode,KeyFrame==Start?IE_Pressed:IE_Released,
            KeyFrame==Start?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    auto Axis=[&](int Start,FKey KeyCode,float Amount,int Duration){
        if(KeyFrame>=Start&&KeyFrame<=Start+Duration) Pilot->InputKey(FInputKeyEventArgs(
            Viewport,Device,KeyCode,KeyFrame<Start+Duration?Amount:0.f,1.f/60,1,FPlatformTime::Cycles64()));
    };
    auto Claim=[](bool Passed,const TCHAR* Test){
        UE_LOG(LogTemp,Display,TEXT("JD input %s | %s"),Passed?TEXT("PASS"):TEXT("FAIL"),Test);
    };
    Key(0,EKeys::Tab);
    if(KeyFrame==5){
        Claim(Map,TEXT("map keyboard"));
        Claim(Car.tc.enabled && !Car.escEnabled && Car.absEnabled,TEXT("default TC and ABS on, ESC off"));
    }
    Key(7,EKeys::Gamepad_FaceButton_Right);
    if(KeyFrame==12)Claim(!Map,TEXT("pad close"));
    Key(14,EKeys::F);
    if(KeyFrame==19)Claim(Street.racing,TEXT("race sign-up"));

    if(KeyFrame==24 && Street.racing && Clock<6)return;
    Key(21,EKeys::X);
    if(KeyFrame==26)Claim(!Street.racing&&Street.result==jd::Result::Aborted,TEXT("abort"));
    Key(28,EKeys::G);
    Key(35,EKeys::Down);
    Key(42,EKeys::Right);
    if(KeyFrame==47)Claim(Garage && Look.paint==1,TEXT("garage preview"));
    Key(49,EKeys::X);
    if(KeyFrame==54)Claim(!Garage&&Look.paint==0,TEXT("undo"));
    Key(56,EKeys::G);
    Key(63,EKeys::Down);Key(70,EKeys::Right);
    Key(77,EKeys::Down);Key(84,EKeys::Right);
    Key(91,EKeys::Down);Key(98,EKeys::Right);
    static const FString SaveSlot=TEXT("JingDrive_QA_Input");
    constexpr const TCHAR* SaveCheck=TEXT("paint/rim/wing save & reload");
    // A previous run can have the same outfit. Clear the input-only slot
    // immediately before confirmation so the reload requires a fresh write.
    if(KeyFrame==105 && UGameplayStatics::DoesSaveGameExist(SaveSlot,0) &&
       !UGameplayStatics::DeleteGameInSlot(SaveSlot,0)){
        Claim(false,SaveCheck);
        UE_LOG(LogTemp,Error,TEXT("JD input could not clear the QA save slot"));
        FinishedTest=true;
        UKismetSystemLibrary::QuitGame(this,Pilot,EQuitPreference::Quit,false);
        return;
    }
    Key(105,EKeys::F);
    if(KeyFrame==110){
        auto* Loaded=Cast<UJDProfile>(UGameplayStatics::LoadGameFromSlot(SaveSlot,0));
        Claim(!Garage&&Loaded&&Loaded->Paint==1&&Loaded->Rim==1&&!Loaded->Wing,SaveCheck);
    }
    Key(112,EKeys::W,14);
    Key(113,EKeys::D,9);
    if(KeyFrame==120){
        Claim(Raw.throttle>.9&&Raw.steer>.9&&Car.u>0,TEXT("gas & right keyboard"));
        Claim(Raw.keyboardThrottle && Car.gasKey.pressed && Car.throttle>0.,TEXT("W drives the keyboard pedal"));
    }
    if(KeyFrame==129)Claim(Raw.throttle==0. && Raw.keyboardThrottle && !Car.gasKey.pressed &&
        Car.throttle>0. && Car.throttle<1.,TEXT("W release carries partial pedal travel between taps"));
    Axis(130,EKeys::Gamepad_RightTriggerAxis,.72,13);
    Axis(130,EKeys::Gamepad_LeftX,-.6,13);
    if(KeyFrame==137){
        Claim(Pad&&Raw.throttle>.45&&Raw.throttle<.9&&Raw.steer<-.25,TEXT("analog RT & LX"));
        Claim(!Raw.keyboardThrottle && Car.gasKey.travel==0. && Car.throttle==Raw.throttle,
            TEXT("RT replaces residual keyboard pedal travel"));
    }
    Key(137,EKeys::A,5);
    if(KeyFrame==141)Claim(!Raw.gamepad && Raw.steer<-.99 && !Raw.keyboardThrottle &&
        Car.throttle>.45 && Car.throttle==Raw.throttle,TEXT("RT stays analog with keyboard steering"));
    if(KeyFrame==146)Claim(Raw.throttle==0. && Car.throttle==0.,TEXT("RT release has no pedal tail"));
    Axis(146,EKeys::Gamepad_LeftTriggerAxis,.88,23);
    // LT may already have stopped the car. Approach the keyboard-only stop
    // under power so the first S press unambiguously starts in forward motion.
    Key(170,EKeys::W,30);
    Axis(180,EKeys::Gamepad_LeftX,.14f,10);
    if(KeyFrame==186)Claim(Raw.gamepad && Raw.keyboardThrottle && Car.gasKey.pressed &&
        Car.throttle>0.,TEXT("W retains keyboard pedal with stick steering"));
    if(KeyFrame==201)Claim(Car.u>.2 && Car.gear>0,TEXT("moving forward before brake press"));
    // Check the physical pedals and actual selected gear while the same
    // physical key remains down across each stop.
    Key(202,EKeys::S,58);
    if(KeyFrame==208)Claim(Car.brake>.9 && Car.throttle==0. && Car.gear>0 && Car.u>0.,
        TEXT("S brakes in forward gear while still moving"));
    Axis(245,EKeys::Gamepad_LeftX,.16,10);
    if(KeyFrame==257)Claim(Raw.brake>.9 && Car.throttle>0. && Car.brake==0. && Car.gear<0 && Car.u<0.,
        TEXT("holding S through the stop drives in reverse"));
    Key(260,EKeys::W,49);
    if(KeyFrame==266)Claim(Raw.keyboardThrottle && Raw.throttle>.9 && Car.gear<0 && Car.brake>0. && Car.throttle==0.,
        TEXT("W brakes in reverse before selecting forward"));
    if(KeyFrame==305)Claim(Raw.keyboardThrottle && Raw.throttle>.9 && Car.brake==0. && Car.throttle>0. && Car.gear>0 && Car.u>0.,
        TEXT("holding W through the stop drives forward"));
    Key(319,EKeys::Left,30);
    if(KeyFrame==345){
        Claim(Inspect.Y<0 && OrbitWeight>.98 && FMath::Abs(Raw.steer)<.01,TEXT("left body camera without steering"));
        Shot(TEXT("LookLeft"));
    }
    Key(352,EKeys::Right,32);Key(352,EKeys::Down,32);
    if(KeyFrame==381){
        Claim(Inspect.Y>0 && Inspect.X>0 && OrbitWeight>.98,TEXT("diagonal body camera"));
        Shot(TEXT("LookDiagonal"));
    }
    Key(387,EKeys::Up,30);
    if(KeyFrame==413)Claim(Inspect.X<0 && !Telemetry,TEXT("up inspects without toggling telemetry"));
    Key(420,EKeys::M);
    if(KeyFrame==425)Claim(Map,TEXT("M opens map"));
    Key(427,EKeys::Right);
    if(KeyFrame==432)Claim(Map && Inspect.IsNearlyZero() && MapTarget==2,TEXT("map arrows navigate without orbit"));
    Key(434,EKeys::M);
    Key(441,EKeys::H,6);
    if(KeyFrame==445)Claim(!Map && Horn,TEXT("H horn"));
    Key(450,EKeys::C);
    if(KeyFrame==454)Claim(CameraMode==1,TEXT("C cycles chase camera"));
    Key(456,EKeys::SpaceBar,9);
    if(KeyFrame==462)Claim(Raw.handbrake>.9,TEXT("space handbrake"));
    Key(470,EKeys::W,140);Key(470,EKeys::S,150);
    // Keyboard pedals keep the keyboard prompts active. Steering still
    // reads the full stick range and uses only its own 8.5% dead zone.
    Axis(480,EKeys::Gamepad_LeftX,.10f,8);
    Axis(489,EKeys::Gamepad_LeftX,-.10f,8);
    Axis(498,EKeys::Gamepad_LeftX,.06f,8);
    Axis(507,EKeys::Gamepad_LeftX,-.42f,20);
    Key(509,EKeys::D,8);
    if(KeyFrame==485)Claim(Raw.gamepad && Raw.steer>.09 && Car.steer>0.,TEXT("small right stick with keyboard pedals"));
    if(KeyFrame==494)Claim(Raw.gamepad && Raw.steer<-.09 && Car.steer<0.,TEXT("small left stick with keyboard pedals"));
    if(KeyFrame==503)Claim(Raw.steer>.05 && Car.steer==0.,TEXT("stick centre dead zone"));
    if(KeyFrame==514)Claim(!Raw.gamepad && Raw.steer>.99 && Car.steer>0.,TEXT("keyboard overrides opposing stick"));
    if(KeyFrame==522)Claim(Raw.gamepad && Raw.steer<-.4 && Car.steer<0.,TEXT("stick takes over after key release"));
    if(KeyFrame==533)Claim(Raw.steer==0. && Car.steer==0.,TEXT("released steering returns to zero"));
    // Roll from one key to the other without first releasing the old key.
    // A repeat from the original direction arrives during each overlap.
    Key(535,EKeys::D,24);Key(541,EKeys::A,10);
    Key(566,EKeys::A,24);Key(572,EKeys::D,10);
    if(KeyFrame==544 || KeyFrame==575)Pilot->InputKey(FInputKeyEventArgs(
        Viewport,Device,KeyFrame==544?EKeys::D:EKeys::A,IE_Repeat,1.f,false,FPlatformTime::Cycles64()));
    if(KeyFrame==548)Claim(!Raw.gamepad && Raw.steer<-.99 && Car.steer<0.,TEXT("A overrides held and repeating D"));
    if(KeyFrame==556)Claim(Raw.steer>.99 && Car.steer>0.,TEXT("releasing A restores held D"));
    if(KeyFrame==579)Claim(!Raw.gamepad && Raw.steer>.99 && Car.steer>0.,TEXT("D overrides held and repeating A"));
    if(KeyFrame==587)Claim(Raw.steer<-.99 && Car.steer<0.,TEXT("releasing D restores held A"));
    if(KeyFrame==598)Claim(Raw.steer==0. && Car.steer==0.,TEXT("steering neutral after overlap"));
    if(KeyFrame==606)Claim(!Raw.reverse && Car.throttle>.9 && Car.brake>.9 &&
        Car.brakeNm[0]>0. && Car.brakeNm[2]>0.,TEXT("W+S applies throttle and both brake circuits"));
    if(KeyFrame==617)Claim(Raw.throttle==0. && Raw.brake>.9 && (Car.gear<0 || (Car.throttle==0. && Car.brake>0.)),
        TEXT("releasing W leaves only S active"));
    Key(623,EKeys::Down,13);
    Axis(625,EKeys::Gamepad_LeftTriggerAxis,.92,8);
    if(KeyFrame==630)Claim(!Raw.reverse && Raw.brake>.7 && Inspect.X>0,TEXT("LT stays brake during keyboard orbit"));
    Key(633,EKeys::Gamepad_LeftShoulder,15);
    if(KeyFrame==637)Claim(Raw.reverse && Raw.throttle<.01 && Car.throttle<.01 && Car.gear<0,
        TEXT("LB selects reverse without throttle"));
    Axis(638,EKeys::Gamepad_RightTriggerAxis,.42,8);
    if(KeyFrame==643)Claim(Raw.reverse && Raw.throttle>.34 && Raw.throttle<.50 &&
        Car.throttle>.34 && Car.throttle<.50 && Car.gear<0,TEXT("LB+RT applies analog reverse throttle"));
    Key(640,EKeys::T);
    if(KeyFrame==644)Claim(Telemetry,TEXT("T toggles telemetry"));
    Key(645,EKeys::T);
    Key(650,EKeys::J);
    if(KeyFrame==655)Claim(!Car.tc.enabled && !Car.escEnabled,TEXT("J toggles TC independently"));
    Key(660,EKeys::K);
    if(KeyFrame==665){
        const auto* loaded=Cast<UJDProfile>(UGameplayStatics::LoadGameFromSlot(SaveSlot,0));
        Claim(!Car.tc.enabled && Car.escEnabled && loaded && !loaded->TractionControl && loaded->StabilityControl,
            TEXT("K toggles ESC independently and saves both settings"));
    }
    Key(670,EKeys::J);Key(672,EKeys::T);
    if(KeyFrame==677){
        Claim(Car.tc.enabled && Car.escEnabled && Telemetry,TEXT("TC and ESC enabled together"));
        Shot(TEXT("DriverAssists"));
    }
    Key(680,EKeys::Gamepad_LeftThumbstick);Key(681,EKeys::T);
    // LB+RT left us rolling backwards. Hold W long enough to stop and
    // build forward pedal travel before testing pause and release.
    Key(683,EKeys::W,37);
    if(KeyFrame==685)Claim(!Car.tc.enabled && !Car.escEnabled,TEXT("LS cycles from both to off"));
    Key(690,EKeys::Gamepad_LeftThumbstick);
    if(KeyFrame==695)Claim(Car.tc.enabled && !Car.escEnabled,TEXT("LS cycles from off to TC only"));
    Key(700,EKeys::J);
    if(KeyFrame==705)Claim(!Car.tc.enabled && !Car.escEnabled,TEXT("return to manual for fleet launches"));
    Key(707,EKeys::L);
    Key(702,EKeys::D,18);
    if(KeyFrame==712)Claim(!Car.absEnabled,TEXT("L toggles ABS independently"));
    Key(713,EKeys::J);
    if(KeyFrame==715)Claim(Raw.keyboardThrottle && Car.gear>0 && Car.gasKey.pressed && Car.throttle>0. &&
        Car.steeringKeys.held>.16,TEXT("W and sustained D held before pause"));
    Key(715,EKeys::Escape);
    if(KeyFrame==720){
        BenchTime=Clock;
        Claim(GameMenu && GameMenuRow==0,TEXT("Escape opens pause menu"));
    }
    if(KeyFrame==725){
        Claim(GameMenu && Clock==BenchTime,TEXT("pause menu freezes driving clock"));
        Claim(GameMenu && Car.gasKey.travel==0. && Raw.throttle==0. && Car.steeringKeys.held==0. &&
            Car.steeringKeys.last==0,TEXT("pause clears keyboard pedal travel and steering history"));
    }
    Key(727,EKeys::Escape);
    if(KeyFrame==732){
        Claim(!GameMenu,TEXT("Escape closes menu and resumes"));
        Claim(Raw.throttle==0. && Car.throttle==0.,TEXT("W released in menu stays released after resume"));
    }
    Key(735,EKeys::F2);
    if(KeyFrame==740)Claim(GameMenu && GameMenuRow==3,TEXT("F2 opens menu at ABS"));
    Key(742,EKeys::Enter);
    if(KeyFrame==747){
        const auto* loaded=Cast<UJDProfile>(UGameplayStatics::LoadGameFromSlot(SaveSlot,0));
        Claim(GameMenu && Car.absEnabled && loaded && loaded->AntiLockBrakes,TEXT("menu toggles and saves ABS"));
        Shot(TEXT("PauseMenu"));
    }
    Key(750,EKeys::Gamepad_FaceButton_Right);
    if(KeyFrame==755)Claim(!GameMenu,TEXT("pad B returns to driving"));
    Key(760,EKeys::Gamepad_Special_Right);
    if(KeyFrame==765)Claim(GameMenu && GameMenuRow==0,TEXT("pad Menu opens pause menu"));
    Key(767,EKeys::Gamepad_FaceButton_Left);
    if(KeyFrame==772)Claim(!GameMenu,TEXT("menu continue resumes driving"));
    Key(774,EKeys::J);
    Key(775,EKeys::W,12);
    if(KeyFrame==783){
        Claim(Raw.keyboardThrottle && Car.gasKey.pressed && Car.throttle>0.,TEXT("W held before focus loss"));
        Pilot->FlushPressedKeys();
        Claim(!Raw.keyboardThrottle && Raw.throttle==0. && Car.gasKey.travel==0.,
            TEXT("focus loss cancels keyboard pedal immediately"));
    }
    if(KeyFrame==790)Claim(!Raw.keyboardThrottle && Raw.throttle==0. && Car.throttle==0.,
        TEXT("no stale throttle after focus loss"));
    constexpr int FleetStart=795;
    if(KeyFrame>=FleetStart){
        // Dedicated turntable pass. Reset only between independent vehicle test cases.
        // Reserve extra frames for brake and reverse checks on the open NA.
        int Frame=KeyFrame-FleetStart;
        const bool LampFrames=Frame>=7*36 && Frame<7*36+100;
        if(Frame>=7*36+100)Frame-=100;
        int Index=LampFrames?6:Frame/36,Local=LampFrames?36+(Frame-7*36):Frame%36;
        if(Index<Car.count()){
            if(Local==0){
                Look={Index,0,0,true};Body(true);Car.reset(0,0,-UE_DOUBLE_HALF_PI,Index);
                ViewOverride=3;Clean=true;
            }
            if(Local==9)Shot(FString::Printf(TEXT("Fleet%02d"),Index));
            if(Local==10)ViewOverride=5;
            if(Local==20)Shot(FString::Printf(TEXT("Front%02d"),Index));
            if(Local==21)ViewOverride=6;
            if(Local==32)Shot(FString::Printf(TEXT("Side%02d"),Index));
            Raw={};
            if(Local<36)Raw.throttle=1.;
            else{
                ViewOverride=7;
                Raw.brake=Local>=50 && Local<90?1.:0.;
                Raw.reverse=Local>=90;
                if(Local>=90)Raw.throttle=.33;
                if(Local==48)Shot(TEXT("MiataLens"));
                if(Local==76)Shot(TEXT("MiataBrake"));
                if(Local==127)Shot(TEXT("MiataReverse"));
                if(Local==132) UE_LOG(LogTemp,Display,TEXT("JD NA reverse gear %d"),Car.gear);
            }
            if(Local==34){
                FString Label=FString::Printf(TEXT("launch %02d %s | speed %.2f km/h"),Index,UTF8_TO_TCHAR(Car.name(Index)),Car.u*3.6);
                Claim(Car.u>0 && Car.y<0,*Label);
            }
        }else{
            const int end=FleetStart+36*Car.count()+100;
            Key(end,EKeys::Escape);
            if(KeyFrame==end+5)Claim(GameMenu && GameMenuRow==0,TEXT("Escape keeps the application open"));
            Key(end+8,EKeys::Up);
            if(KeyFrame==end+13)Claim(GameMenu && GameMenuRow==5,TEXT("menu exit is selectable"));
            Key(end+15,EKeys::Up);
            if(KeyFrame==end+20)Street.choose(1);
            Key(end+22,EKeys::F);
            if(KeyFrame==end+27)Claim(!GameMenu && Street.nearby==0 && Street.destination<0 &&
                jd::dist({Car.x,Car.y},jd::place(jd::meet(0)))<16.,TEXT("menu return selection teleports to the meet"));
            if(KeyFrame==end+34){Car.x=2.7;Car.y=-52.;Street.choose(1);}
            Key(end+36,EKeys::Escape);
            Key(end+42,EKeys::Home);
            if(KeyFrame==end+47)Claim(!GameMenu && Street.nearby==0 && Street.destination<0 &&
                jd::dist({Car.x,Car.y},jd::place(jd::meet(0)))<16.,TEXT("Home returns directly from pause menu"));
            Key(end+51,EKeys::Escape);
            Key(end+56,EKeys::Up);
            Key(end+62,EKeys::F);
            if(KeyFrame==end+92){
                Claim(false,TEXT("menu exit did not quit application"));
                FinishedTest=true;
                UKismetSystemLibrary::QuitGame(this,Pilot,EQuitPreference::Quit,false);
            }
        }
    }
    ++KeyFrame;
}

// Advance the actual game clock using the bound keys. The simulation keeps
// running normally while the sky, city and vehicle share one light state.
void AJDDriver::LightCheck(){
    if(!Environment || !Pilot || FinishedTest)return;
    auto key=[&](FKey code,bool down){
        Pilot->InputKey(FInputKeyEventArgs(GetWorld()->GetGameViewport()->Viewport,
            FInputDeviceId::CreateFromInternalId(0),code,down?IE_Pressed:IE_Released,
            down?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    auto& day=Environment->Day;
    // Release S at rest to keep the dawn and noon shots parked.
    if(Stage>=11 && Pilot->BrakeKey() && FMath::Abs(Car.u)<.06)key(EKeys::S,false);
    if(Clock>39.){
        UE_LOG(LogTemp,Error,TEXT("JD time FAIL timeout at stage %d"),Stage);
        FinishedTest=true;UKismetSystemLibrary::QuitGame(this,Pilot,EQuitPreference::Quit,false);
        return;
    }
    switch(Stage){
        case 0: if(Clock>2.1){Shot(TEXT("SunDrive"));key(EKeys::N,true);++Stage;}break;
        case 1: key(EKeys::N,false);++Stage;break;
        case 2: if(LocalHour>17.9){Shot(TEXT("Sunset"));++Stage;}break;
        case 3: if(LocalHour>18.76){Shot(TEXT("Twilight"));++Stage;}break;
        case 4: if(Night>.999f && day.duration==0.){key(EKeys::P,true);++Stage;}break;
        case 5: key(EKeys::P,false);BenchTime=Clock;BenchMark=LocalHour;++Stage;break;
        case 6: if(Clock>BenchTime+1.){
            if(!day.frozen || FMath::Abs(LocalHour-BenchMark)>.001 || Lamps<.999f)break;
            Shot(TEXT("NightDrive"));++Stage;
        }break;
        case 7:
            if(Clock>BenchTime+1.25){ViewOverride=5;Clean=true;}
            if(Clock>BenchTime+2.1){Shot(TEXT("NightFront"));++Stage;}break;
        case 8:
            if(Clock>BenchTime+2.4)ViewOverride=3;
            if(Clock>BenchTime+3.3){Shot(TEXT("NightRear"));++Stage;}
            break;
        case 9:
            if(Clock>BenchTime+3.5 && ViewOverride==3){ViewOverride=2;key(EKeys::W,true);}
            if(Car.u>8. && ViewOverride==2 && !KeyFrame){Shot(TEXT("NightBeam"));KeyFrame=1;}
            else if(KeyFrame==1){ViewOverride=-1;Clean=false;KeyFrame=2;}
            if(Car.u>17.){Shot(TEXT("NightMotion"));key(EKeys::W,false);key(EKeys::P,true);++Stage;}break;
        case 10: key(EKeys::S,true);key(EKeys::P,false);key(EKeys::N,true);++Stage;break;
        case 11: key(EKeys::N,false);++Stage;break;
        case 12: if(LocalHour>5.51 && LocalHour<6.2){Shot(TEXT("Dawn"));++Stage;}break;
        case 13: if(day.duration==0. && !day.frozen && Night<.001f && Lamps<.001f && LocalHour>12.){
            Shot(TEXT("Noon"));BenchTime=Clock;++Stage;
        }break;
        case 14: if(Clock>BenchTime+.5){
            UE_LOG(LogTemp,Display,TEXT("JD time PASS | sunset, night, pause, drive, dawn, noon | %.2f | %.3f | %.3f | %.1f m"),LocalHour,Night,Lamps,-Car.y);
            FinishedTest=true;UKismetSystemLibrary::QuitGame(this,Pilot,EQuitPreference::Quit,false);
        }break;
    }
}

// Test the actual startup screen through the local controller. The game
// must stay parked through a movie loop and consume the dismissal key.
void AJDDriver::CheckTitle(){
    if(FinishedTest)return;
    auto send=[&](FKey key,EInputEvent event){
        Pilot->InputKey(FInputKeyEventArgs(GetWorld()->GetGameViewport()->Viewport,
            FInputDeviceId::CreateFromInternalId(0),key,event,event==IE_Released?0.f:1.f,false,FPlatformTime::Cycles64()));
    };
    const FKey key=FParse::Param(FCommandLine::Get(),TEXT("JDTitlePad"))?EKeys::Gamepad_FaceButton_Left:
        FParse::Param(FCommandLine::Get(),TEXT("JDTitleMouse"))?EKeys::LeftMouseButton:EKeys::F;
    if(Title && Elapsed<15.){
        const double playhead=Title->VideoSeconds();
        if(!Stage && Elapsed>.25){
            send(EKeys::MouseX,IE_Axis);
            if(Title->IsPlayingVideo() && playhead>.45){
                Shot(TEXT("TitleEarly"));Stage=1;
            }
        }else if(Stage==1 && playhead>2.35){
            Shot(TEXT("TitleLater"));Stage=2;
        }else if(Stage==2 && playhead>4.){
            Stage=3;
        }else if(Stage==3 && playhead<1.8 && playhead>.85){
            Shot(TEXT("TitleLoop"));Stage=4;BenchTime=Elapsed;
        }else if(Stage==4 && Elapsed>BenchTime+.3){
            const bool frozen=Clock==0. && !Motor && !Street.racing && Car.u==0.;
            UE_LOG(LogTemp,Display,TEXT("JD title playback %s | loop at %.2f | sim %.2f | key %s"),
                frozen?TEXT("PASS"):TEXT("FAIL"),playhead,Clock,*key.ToString());
            send(key,IE_Pressed);Stage=5;
        }
        return;
    }
    if(!Title && Stage==5 && Clock>.2){
        send(key,IE_Repeat);send(key,IE_Released);
        Shot(TEXT("TitleCity"));Stage=6;
    }
    if(Elapsed>=15. || (!Title && Clock>.65)){
        const bool pass=Stage==6 && !Title && !Street.racing && !GameMenu && Street.nearby==0 && !Garage &&
            Car.u==0. && !Pilot->AwaitingStart && !Pilot->Held(EJDCommand::Confirm);
        UE_LOG(LogTemp,Display,TEXT("JD title continue %s | stage %d | sim %.3f | video %.3f"),
            pass?TEXT("PASS"):TEXT("FAIL"),Stage,Clock,Title?Title->VideoSeconds():-1.);
        FinishedTest=true;
        UKismetSystemLibrary::QuitGame(this,Pilot,EQuitPreference::Quit,false);
    }
}

#endif // !UE_BUILD_SHIPPING
