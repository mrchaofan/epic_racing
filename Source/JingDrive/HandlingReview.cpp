#include "Driver.h"

#if !UE_BUILD_SHIPPING
#include "Camera/CameraComponent.h"
#include "Kismet/KismetSystemLibrary.h"
#include <cmath>
#include <algorithm>

namespace {
constexpr int cornerTurn=118,cornerHold=54,cornerFinish=cornerTurn+390;
}

// Input replays start on the actual game map, using the same substep,
// collision, tyre and drivetrain code as a player. No velocity/pose injection.
void AJDDriver::BenchInput(double dt){
    if(KeyCircleQA){Raw=KeyCircle.input();return;}
    if(CircleQA){Raw=Circle.input(Car,PowerSlideQA);return;}
    Raw={};
    if(Clock<1.5)return;
    if(CornerQA){
        // Same open-loop key sequence as the 45-degree case in CornerTests.
        if(!Stage && Car.u*3.6<60.){Raw=jd::Input::keys(true);return;}
        if(!Stage){Stage=1;KeyFrame=0;}
        if(KeyFrame==cornerTurn){
            BenchMark=-FMath::RadiansToDegrees(Car.beta);
            UE_LOG(LogTemp,Display,TEXT("JD handling Corner reversal | slip %.2f deg | yaw %.2f deg/s"),
                BenchMark,FMath::RadiansToDegrees(Car.r));
        }
        if(KeyFrame==cornerTurn+24)BenchDistance=FMath::RadiansToDegrees(Car.r);
        if(KeyFrame>cornerTurn)MaxBeta=std::max(MaxBeta,-FMath::RadiansToDegrees(Car.steer));
        Raw=jd::Input::keys(KeyFrame<cornerTurn,KeyFrame<cornerTurn?1.:KeyFrame<cornerTurn+cornerHold?-1.:0.);
        Raw.handbrake=KeyFrame<18?1.:0.;
        ++KeyFrame;
        return;
    }
    if(HighSpeedQA){
        // Accelerate north, then alternate short key taps and small stick
        // corrections. No feedback from the car's heading or position.
        if(!Stage && Car.u<200./3.6){
            Raw=jd::Input::keys(true);
            // Read the last completed physics step. At launch the absolute
            // rear tread speed difference is more informative than a ratio.
            if(KeyFrame>0 && KeyFrame<=60){
                LaunchStep=std::max(LaunchStep,std::abs(Car.tc.reduction-LaunchTrim));
                LaunchTrim=Car.tc.reduction;
                if(KeyFrame<=18)LaunchMean+=LaunchTrim/18.;
                LaunchPeak=std::max(LaunchPeak,LaunchTrim);
                const double tread=.5*(Car.omega[2]+Car.omega[3])*Car.setup.radius;
                LaunchOverspeed=std::max(LaunchOverspeed,tread-Car.u);
                if(KeyFrame==60){
                    const bool pass=Car.throttle==1. && Car.brake==0. && LaunchMean<.19 &&
                        LaunchPeak>.2 && LaunchPeak<.50 && LaunchStep<.075 && LaunchOverspeed>5. && LaunchOverspeed<9.;
                    UE_LOG(LogTemp,Display,TEXT("JD handling launch %s | first 150 ms mean %.2f%% | first 0.5 s | peak trim %.2f%% | max step %.2f pp | tread overspeed %.2f m/s"),
                        pass?TEXT("PASS"):TEXT("FAIL"),LaunchMean*100.,LaunchPeak*100.,LaunchStep*100.,LaunchOverspeed);
                }
            }
            ++KeyFrame;
            return;
        }
        if(!Stage){Stage=1;BenchMark=Car.u*3.6;KeyFrame=0;}
        Raw.throttle=.25;
        constexpr int pulses=8,settle=120,keyTicks=12,stickTicks=18;
        constexpr int stickStart=pulses*keyTicks+settle;
        Raw.gamepad=KeyFrame>=stickStart;
        const int step=Raw.gamepad?KeyFrame-stickStart:KeyFrame;
        const int hold=Raw.gamepad?stickTicks:keyTicks;
        const double magnitude=Raw.gamepad?.35:1.;
        Raw.steer=step>=pulses*hold?0.:(step/hold)%2?-magnitude:magnitude;
        MaxBeta=std::max(MaxBeta,std::abs(FMath::RadiansToDegrees(Car.beta)));
        BenchDistance=std::max(BenchDistance,std::abs(Car.x));
        if(step==pulses*hold+settle-1){
            const double yaw=std::abs(FMath::RadiansToDegrees(Car.r));
            UE_LOG(LogTemp,Display,TEXT("JD handling highway %s | %.1f km/h | release yaw %.3f deg/s | beta %.3f deg"),
                Raw.gamepad?TEXT("pad"):TEXT("keys"),Car.u*3.6,yaw,FMath::RadiansToDegrees(Car.beta));
            if(yaw<1. && std::abs(Car.beta)<.005 && Car.steer==0.)++Stage;
        }
        ++KeyFrame;
    }else if(BrakeQA){
        if(!Stage && Car.u>=100./3.6){
            Stage=1;BenchMark=Car.y;BenchTime=Clock;
            UE_LOG(LogTemp,Display,TEXT("JD 0-100 %.3fs | brake entry %.3f km/h"),Clock-1.5,Car.u*3.6);
        }
        if(Stage==0)Raw.throttle=1.;
        else{
            Raw.brake=1.;
            if(Stage==1 && Car.u>3.){
                if(*std::max_element(Car.absReleaseNm,Car.absReleaseNm+4)>1.)SlideDuration+=dt;
                if(*std::min_element(Car.slip,Car.slip+4)<-.85)++KeyFrame;
            }
            if(Stage==1 && Car.u<.01){
                Stage=2;BenchDistance=BenchMark-Car.y;
                UE_LOG(LogTemp,Display,TEXT("JD 100-0 %.2f m %.3fs"),BenchDistance,Clock-BenchTime);
                BenchTime=Clock;
            }
        }
    }else if(SkidQA){
        Raw.throttle=1.;
        if(!Stage && Car.u>=55./3.6){Stage=1;BenchTime=Clock;KeyFrame=0;}
        if(Stage){
            constexpr int turnIn=64,exit=turnIn+39;
            Raw.steer=KeyFrame<turnIn?1.:KeyFrame<exit?-1.:0.;
            Raw.throttle=KeyFrame<exit?1.:0.;
            const double beta=-FMath::RadiansToDegrees(Car.beta);
            MaxBeta=std::max(MaxBeta,beta);
            if(beta>10. && beta<28. && Car.u>10. && Car.r>.1 && Car.r<1.25 &&
               Car.steer<-.01745 && .5*(Car.slip[2]+Car.slip[3])>.12)SlideDuration+=dt;
            if(KeyFrame>=exit)BenchDistance=std::min(BenchDistance,FMath::RadiansToDegrees(Car.r));
            ++KeyFrame;
        }
    }else if(DonutQA){
        Raw=jd::Input::keys(true,1.);
        const double rearSlip=.5*(Car.slip[2]+Car.slip[3]);
        MaxBeta=std::max(MaxBeta,std::abs(FMath::RadiansToDegrees(Car.beta)));
        if(Car.gear>0 && Car.brake==0. && std::hypot(Car.u,Car.v)<44./3.6 &&
           Car.beta<-.40 && Car.r>.70 && rearSlip>.23){
            BenchDistance+=FMath::RadiansToDegrees(Car.r)*dt;
            BenchMark=std::max(BenchMark,BenchDistance);
            SlideDuration+=dt;
        }else BenchDistance=0.;
    }else if(BurnQA){
        Raw.throttle=Clock<3.5?1.:0.;
        const double rearSlip=.5*(Car.slip[2]+Car.slip[3]);
        if(Raw.throttle>0. && Car.u>1. && rearSlip>.25)SlideDuration+=dt;
    }else{
        Raw.throttle=Clock<4.7?.72:0.;
        Raw.brake=Clock>=4.7?1.:0.;
    }
}
void AJDDriver::BenchView(){
    if(CircleQA){CircleView();return;}
    if(CornerQA){
        if(Stage==1 && KeyFrame>=cornerTurn+18){Shot(TEXT("CornerSlide"));Stage=2;}
        if(Stage==2 && KeyFrame>=cornerFinish-90){Shot(TEXT("CornerExit"));Stage=3;}
        if(!FinishedTest && (KeyFrame>=cornerFinish || Clock>16.)){
            const double nose=FMath::RadiansToDegrees(Car.yaw);
            const double course=FMath::RadiansToDegrees(Car.yaw+std::atan2(Car.v,Car.u));
            const bool pass=Stage==3 && KeyFrame>=cornerFinish && !ImpactCount &&
                Car.tc.enabled && Car.absEnabled && !Car.escEnabled && BenchMark>40. &&
                MaxBeta>40. && std::abs(BenchDistance)<50. && Car.u*3.6>15. &&
                std::abs(nose-90.)<10. && std::abs(course-90.)<10. &&
                std::abs(FMath::RadiansToDegrees(Car.beta))<2. && std::abs(FMath::RadiansToDegrees(Car.r))<3.;
            UE_LOG(LogTemp,Display,TEXT("JD handling Corner %s | peak opposite lock %.2f deg | yaw at 200 ms %.2f deg/s | exit nose %.2f deg | course %.2f deg | %.2f km/h | impacts %d"),
                pass?TEXT("PASS"):TEXT("FAIL"),MaxBeta,BenchDistance,nose,course,Car.u*3.6,ImpactCount);
            FinishedTest=true;
            UKismetSystemLibrary::QuitGame(this,Pilot,EQuitPreference::Quit,false);
        }
        return;
    }
    if(HighSpeedQA){
        if(Stage==1 && KeyFrame>24 && !BenchTime){BenchTime=Clock;Shot(TEXT("HighSpeed"));}
        if(!FinishedTest && (Stage==3 || Clock>34.)){
            const bool pass=Stage==3 && !ImpactCount && MaxBeta<2. &&
                BenchDistance<1. && Car.tc.enabled && Car.absEnabled && !Car.escEnabled;
            UE_LOG(LogTemp,Display,TEXT("JD handling highway %s | entry %.2f km/h | peak slip angle %.3f deg | peak offset %.3f m | impacts %d"),
                pass?TEXT("PASS"):TEXT("FAIL"),BenchMark,MaxBeta,BenchDistance,ImpactCount);
            FinishedTest=true;
            UKismetSystemLibrary::QuitGame(this,Pilot,EQuitPreference::Quit,false);
        }
        return;
    }
    Clean=true;
    const auto T=GetActorTransform();
    FVector eye,aim;double fov=59.;
    const double age=Clock-BenchTime;
    const TCHAR* name;
    bool done=false,pass=false;
    const TCHAR* picture=nullptr;
    if(BrakeQA){
        name=TEXT("BrakeMarks");
        eye={-1270.,345.,481.};aim={-374.,0.,19.};fov=57.;
        if(Stage==2 && age>.48){Stage=3;picture=name;}
        done=Stage==3 && age>1.1;
        pass=BenchDistance>31. && BenchDistance<38. && SlideDuration>1. && KeyFrame==0 &&
            Tracks.Deposited[0]>10. && Tracks.Deposited[1]>10.;
    }else if(SkidQA){
        name=TEXT("PowerSlide");
        eye={600.,-446.,177.};aim={-50.,5.,64.};fov=57.;
        if(Stage==1 && age>.80){Stage=2;picture=name;}
        if(Stage>1 && age>1.4){
            eye={-1070.,-430.,493.};aim={-215.,0.,36.};fov=64.;
            if(Stage==2 && age>1.65){Stage=3;picture=TEXT("DriftTracks");}
        }
        done=Stage==3 && age>2.85;
        pass=SlideDuration>.16 && MaxBeta>18. && MaxBeta<32. && BenchDistance>-4. &&
            std::abs(Car.beta)<.02 && Effects.SmokeCount>0 && Tracks.Deposited[2]>6.;
    }else if(DonutQA){
        name=TEXT("Donut");eye={-810.,-680.,465.};aim={2.,0.,25.};fov=62.;
        if(!Stage && (Car.tc.enabled?Clock>6.:BenchMark>=360.)){Stage=1;picture=name;}
        done=Clock>14.5;
        // With TC and no handbrake this same launch should stay on
        // the road calibration, even with both keys pinned.
        pass=Stage==1 && (Car.tc.enabled ?
            BenchMark==0. && MaxBeta<16. && Car.u>6. && Car.tc.reduction>.1 :
            BenchMark>720. && Effects.SmokeCount>30);
    }else if(BurnQA){
        name=TEXT("Burnout");eye={353.,-598.,105.};aim={-91.,0.,67.};fov=58.;
        if(!Stage && Clock>2.65){picture=name;Stage=1;}
        done=Stage==1 && Clock>3.65;
        pass=Effects.SmokeCount>30 && SlideDuration>1. && Car.x>130. &&
            Tracks.Deposited[2]>2. && Tracks.Deposited[3]>2.;
    }else{
        name=TEXT("Dirt");eye={538.,-511.,148.};aim={-107.,0.,52.};fov=57.;
        if(!Stage && Clock>4.51){picture=name;Stage=1;}
        done=Clock>5.32;
        pass=Effects.DustCount>15 && Effects.SmokeCount==0 && !Tracks.Segments;
    }
    FVector E=T.TransformPosition(eye),A=T.TransformPosition(aim);
    Lens->SetWorldLocationAndRotation(E,(A-E).Rotation());Lens->SetFieldOfView(fov);
    if(picture)Shot(picture);
    if(!FinishedTest && (done || Clock>16.)){
        if(BrakeQA)UE_LOG(LogTemp,Display,TEXT("JD handling ABS | release %.3f s, locked steps above 3 m/s %d"),SlideDuration,KeyFrame);
        if(SkidQA)UE_LOG(LogTemp,Display,TEXT("JD handling drift exit | opposite yaw %.2f deg/s | settled beta %.2f deg"),
            BenchDistance,FMath::RadiansToDegrees(Car.beta));
        if(DonutQA)UE_LOG(LogTemp,Display,TEXT("JD handling donut | TC %d | continuous %.1f deg, service brake %.2f"),int(Car.tc.enabled),BenchMark,Car.brake);
        UE_LOG(LogTemp,Display,TEXT("JD handling %s %s | tyre m %.1f/%.1f/%.1f/%.1f | smoke %d dust %d | slide %.3fs beta %.1f deg | impacts %d"),
            name,pass && done && !ImpactCount?TEXT("PASS"):TEXT("FAIL"),Tracks.Deposited[0],Tracks.Deposited[1],Tracks.Deposited[2],Tracks.Deposited[3],
            Effects.SmokeCount,Effects.DustCount,SlideDuration,MaxBeta,ImpactCount);
        FinishedTest=true;
        UKismetSystemLibrary::QuitGame(this,Pilot,EQuitPreference::Quit,false);
    }
}

void AJDDriver::CircleView(){
    const FString name=KeyCircleQA?TEXT("KeyCircle"):PowerSlideQA?TEXT("PowerCircle"):TEXT("GripCircle");
    const double laps=KeyCircleQA?KeyCircle.laps:Circle.laps;
    if(!Stage && laps>.15){
        Shot(name+TEXT("Drive"));Stage=1;
    }
    if(laps>.35 && laps<.65){
        Clean=true;
        const auto body=GetActorTransform();
        const FVector eye=body.TransformPosition(FVector(725.,-564.,191.));
        const FVector target=body.TransformPosition(FVector(-37.,0.,73.));
        Lens->SetWorldLocationAndRotation(eye,(target-eye).Rotation());
        Lens->SetFieldOfView(55.f);
        if(Stage==1 && laps>.5){Shot(name+TEXT("Slide"));Stage=2;}
    }else if(laps>1.6){
        Clean=true;
        const auto origin=KeyCircleQA?KeyCircle.centre:jd::driftPad;
        const FVector centre(origin.x*100.,origin.y*100.,0.);
        const FVector eye=centre+FVector(0.,6900.,11500.)*(KeyCircleQA?24./54.:1.);
        Lens->SetWorldLocationAndRotation(eye,(centre-eye).Rotation());
        Lens->SetFieldOfView(82.f);
        if(Stage==2 && laps>1.92){Shot(name+TEXT("Line"));Stage=3;}
    }else Clean=false;
    if(FinishedTest)return;
    if(KeyCircleQA){
        const auto& run=KeyCircle;
        if(run.steps<run.finish)return;
        const bool ok=run.passed() && run.trim.high>0. && !ImpactCount && Stage==3;
        UE_LOG(LogTemp,Display,TEXT("JD circle KeyCircle %s | TC %d ESC %d ABS %d | entry %.2f km/h at tick %d | launch trim %.2f pct | entry trim %.2f pct | handbrake %d ticks | W %d/%d | 4-30 s pedal %.1f..%.1f mean %.1f pct | %d powered release ticks | %.3f laps | speed %.2f..%.2f km/h | radius %.2f..%.2f m | beta %.2f..%.2f deg | rear slip %.2f..%.2f pct | TC trim %.2f..%.2f pct | impacts %d"),
            ok?TEXT("PASS"):TEXT("FAIL"),int(Car.tc.enabled),int(Car.escEnabled),int(Car.absEnabled),
            run.entrySpeed,run.entry,100.*run.launchTrim,100.*run.entryTrim,
            run.handTicks,run.gasTicks,run.gasPeriod,run.pedal.low,run.pedal.high,run.pedalSum/(run.finish-run.score),run.releases,
            laps,run.speed.low,run.speed.high,run.radius.low,run.radius.high,
            run.slide.low,run.slide.high,run.rear.low,run.rear.high,run.trim.low,run.trim.high,ImpactCount);
    }else{
        const auto& run=Circle;
        if(run.laps<2. && run.time<65.)return;
        const bool ok=run.passed(PowerSlideQA) && Car.tc.enabled!=PowerSlideQA && !ImpactCount && Stage==3;
        UE_LOG(LogTemp,Display,TEXT("JD circle %s %s | TC %d | %.3f laps | %.2f s | speed %.2f..%.2f km/h | beta %.2f..%.2f deg | rear slip %.1f..%.1f pct | pedal %.1f..%.1f pct | max error %.3f m | impacts %d"),
            *name,ok?TEXT("PASS"):TEXT("FAIL"),int(Car.tc.enabled),run.laps,run.time,run.minSpeed,run.maxSpeed,run.minSlide,
            run.maxSlide,100.*run.minRearSlip,100.*run.maxRearSlip,100.*run.minPedal,100.*run.maxPedal,run.maxError,ImpactCount);
    }
    FinishedTest=true;
    UKismetSystemLibrary::QuitGame(this,Pilot,EQuitPreference::Quit,false);
}

#endif // !UE_BUILD_SHIPPING
