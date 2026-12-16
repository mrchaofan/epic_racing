#include "Driver.h"
#include "Camera/CameraComponent.h"
#include "Kismet/KismetSystemLibrary.h"
#include <cmath>
#include <algorithm>

// Input replays start on the actual game map, using the same substep,
// collision, tyre and drivetrain code as a player. No velocity/pose injection.
void AJDDriver::BenchInput(double dt){
    Raw={};
    if(Clock<1.5)return;
    if(BrakeQA){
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
            constexpr int turnIn=68,exit=turnIn+35;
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
        Raw.throttle=Raw.steer=1.;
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
        if(!Stage && BenchMark>=360.){Stage=1;picture=name;}
        done=Clock>14.5;
        pass=Stage==1 && BenchMark>720. && Effects.SmokeCount>30;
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
        if(DonutQA)UE_LOG(LogTemp,Display,TEXT("JD handling donut | continuous %.1f deg, service brake %.2f"),BenchMark,Car.brake);
        UE_LOG(LogTemp,Display,TEXT("JD handling %s %s | tyre m %.1f/%.1f/%.1f/%.1f | smoke %d dust %d | slide %.3fs beta %.1f deg | impacts %d"),
            name,pass && done && !ImpactCount?TEXT("PASS"):TEXT("FAIL"),Tracks.Deposited[0],Tracks.Deposited[1],Tracks.Deposited[2],Tracks.Deposited[3],
            Effects.SmokeCount,Effects.DustCount,SlideDuration,MaxBeta,ImpactCount);
        FinishedTest=true;
        UKismetSystemLibrary::QuitGame(this,Pilot,EQuitPreference::Quit,false);
    }
}
