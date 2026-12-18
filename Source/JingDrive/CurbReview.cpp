#include "Driver.h"

#if !UE_BUILD_SHIPPING
#include "Kismet/KismetSystemLibrary.h"

void AJDDriver::CheckCurb(){
    Raw={};
    if(Clock<.95)return;
    if(Stage==0){
        Car.reset(0.,-35.5,0.,0);
        Previous.valid=false;
        BenchTime=Clock;
        Stage=1;
    }
    bool done=false,pass=false;
    if(Stage==1){
        if(Car.x<8.6)Raw.throttle=FMath::Clamp((2.1-Car.u)*.55,0.,.6);
        else Raw.brake=1.;
        if(Car.x>=8.6 && std::abs(Car.u)<.06 && StepSuspension.body.heave>.07){
            CrashChecksPassed=Car.damage.health==100. && ImpactCount==0;
            UE_LOG(LogTemp,Display,TEXT("JD curb crawl %s | parked %.3f m above road | health %.2f"),
                CrashChecksPassed?TEXT("PASS"):TEXT("FAIL"),StepSuspension.body.heave,Car.damage.health);
            Stage=2;
        }
    }else if(Stage==2){
        if(Car.x>3.1){
            Raw.reverse=true;
            Raw.throttle=FMath::Clamp((2.1+Car.u)*.55,0.,.6);
        }else Raw.brake=1.;
        if(Car.x<=3.1 && std::abs(Car.u)<.06 && std::abs(StepSuspension.body.heave)<.015){
            const bool settled=Car.damage.health==100. && ImpactCount==0;
            CrashChecksPassed&=settled;
            UE_LOG(LogTemp,Display,TEXT("JD curb descent %s | settled %.3f m above road"),
                settled?TEXT("PASS"):TEXT("FAIL"),StepSuspension.body.heave);
            Car.reset(-4.55,-35.5,0.,0);
            Previous.valid=false;
            BenchDistance=0.;
            Stage=3;
        }
    }else if(Stage==3){
        Raw.throttle=1.;
        if(Car.x<4.)BenchDistance=std::max(BenchDistance,Car.u);
        if(Car.x>8.65){
            const double damaged=*std::max_element(Car.damage.wheel,Car.damage.wheel+4);
            pass=CrashChecksPassed && BenchDistance>6. && Car.u>3. && damaged>0. &&
                 Car.damage.health>97. && Car.damage.engine==0. && ImpactCount==0;
            UE_LOG(LogTemp,Display,TEXT("JD curb speed %.2f m/s | exit %.2f m/s | upright %.4f | health %.3f"),
                BenchDistance,Car.u,damaged,Car.damage.health);
            done=true;
        }
    }
    if(done || Clock-BenchTime>25.){
        UE_LOG(LogTemp,Display,TEXT("JD curb %s | stage %d | x %.3f m | rigid impacts %d"),
            pass?TEXT("PASS"):TEXT("FAIL"),Stage,Car.x,ImpactCount);
        FinishedTest=true;
        UKismetSystemLibrary::QuitGame(this,Pilot,EQuitPreference::Quit,false);
    }
}

#endif // !UE_BUILD_SHIPPING
