#include "Driver.h"
#include "Camera/CameraComponent.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include <cmath>

// Use the real colliders on a Sanlitun car-park lamp and a tree beside 798.
void AJDDriver::CheckStreetProps(){
    struct Case { const TCHAR* Name; jd::Node Position; double Heading; };
    static constexpr Case cases[]={
        {TEXT("lamp"),{18.,19.},0.},
        {TEXT("tree"),{722.,-912.7},-UE_DOUBLE_HALF_PI}
    };
    Raw={};
    if(Clock<.95)return;
    const auto& test=cases[Stage/2];
    const jd::Node direction{std::cos(test.Heading),std::sin(test.Heading)};
    if(Stage%2==0){
        Car.reset(test.Position.x-9.*direction.x,test.Position.y-9.*direction.y,test.Heading,Look.model);
        Previous.valid=false;
        BenchTime=Clock;
        BenchMark=ImpactCount;
        BenchDistance=0.;
        ++Stage;
    }
    Raw.throttle=1.;
    BenchDistance=std::max(BenchDistance,Car.u);
    const bool collided=ImpactCount>BenchMark;
    if(!collided && Clock-BenchTime<4.)return;
    const double gap=(test.Position.x-Car.x)*direction.x+(test.Position.y-Car.y)*direction.y;
    const double speedLoss=BenchDistance-Car.u;
    const auto& damage=Car.damage;
    bool intact=damage.health==100. && damage.engine==0. && damage.cooling==0. && damage.power==1.;
    for(double condition:damage.wheel)intact&=condition==0.;
    const bool pass=collided && gap>2. && gap<2.7 && speedLoss>3. && intact &&
        Impacts.ChipCount==0 && Impacts.SparkCount==0 && MaxOverlap<.005;
    UE_LOG(LogTemp,Display,TEXT("JD fixture %s %s | gap %.3f m | speed loss %.2f m/s | health %.2f | max overlap %.3f mm"),
        test.Name,pass?TEXT("PASS"):TEXT("FAIL"),gap,speedLoss,damage.health,1000.*MaxOverlap);
    if(!pass || Stage/2+1==int32(UE_ARRAY_COUNT(cases))){
        Raw={};
        FinishedTest=true;
        UKismetSystemLibrary::QuitGame(this,Pilot,EQuitPreference::Quit,false);
    }else ++Stage;
}

// Park a marked unit at an angle on the practice apron. The player starts
// stationary and accelerates on the same tyres / inputs as in free drive.
void AJDDriver::CollisionCheck(){
    if(FinishedTest)return;
    static const bool propTest=FParse::Param(FCommandLine::Get(),TEXT("JDPropTest"));
    if(propTest){CheckStreetProps();return;}
    auto& unit=Street.cars[1];
    Raw={};
    if(Stage==0){
        unit.p={178.,418.51};unit.yaw=UE_DOUBLE_HALF_PI;
        unit.skid=12.;unit.speed=0.;unit.coast={};
        Street.heat=jd::Heat::Pursuit;Street.heatTime=1.;
        Stage=1;
    }
    if(Clock>1.65){
        if(Timings.IsEmpty())CrashChecksPassed=CheckCameraClearance();
        Timings.Add(Elapsed);
    }
    if(Stage==1){
        if(Clock>1.85)Raw.throttle=1.;
        if(Car.x>151.)ViewOverride=8;
        if(Car.x>161. && !KeyFrame){Shot(TEXT("Approach"));KeyFrame=1;}
        if(Car.damage.health<99.99){
            BenchMark=Clock;BenchDistance=Car.damage.health;
            Stage=2;
        }
    }
    if(Stage>=2){
        Raw.brake=1.;
        const double age=Clock-BenchMark;
        if(Stage==2 && age>.087){
            Shot(TEXT("Collision"));Stage=3;
        }
        if(Stage==3 && age>.32)ViewOverride=-1;
        if(Stage==3 && age>.71){Shot(TEXT("DamageHUD"));Stage=4;}
        if(Stage==4 && age>1.3){ViewOverride=9;Clean=true;}
        if(Stage==4 && age>2.7){
            Shot(TEXT("Dent"));Stage=5;
            UE_LOG(LogTemp,Display,TEXT("JD crash audit | player %.2f | patrol %.2f | power %.3f | cooling %.3f | spin %.2f | chips %d | sparks %d | steam %d"),
                Car.damage.health,unit.damage.health,Car.damage.power,Car.damage.cooling,unit.yaw-UE_DOUBLE_HALF_PI,
                Impacts.ChipCount,Impacts.SparkCount,Impacts.SteamCount);
            CrashChecksPassed=CrashChecksPassed && unit.damage.health<99. && Car.damage.power<.99 && Impacts.ChipCount>0 &&
                BenchDistance<99. && std::abs(unit.yaw-UE_DOUBLE_HALF_PI)>.05;
        }
        if(Stage==5 && age>3.2){Repair();Stage=6;}
        if(Stage==6 && age>4.1){Shot(TEXT("Repaired"));Stage=7;}
        if(Stage==7 && age>4.55){
            // Separate stationary-start impact on an actual Chaos scene collider.
            Street.heat=jd::Heat::Free;Street.heatTime=0.;
            Car.reset(158.,449.,UE_DOUBLE_HALF_PI,0);
            Previous.valid=false;ViewOverride=-1;Clean=false;
            BenchTime=Clock;Stage=8;
            CrashChecksPassed=CrashChecksPassed && Car.damage.health==100. && Car.damage.power==1.;
        }
        if(Stage==8){
            Raw.brake=0.;Raw.throttle=1.;
            if(Car.damage.health<99.){
                Stage=9;BenchTime=Clock;
                CrashChecksPassed=CrashChecksPassed && Car.y<jd::driftEnd && Car.y>497.;
            }
        }
        if(Stage==9 && Clock-BenchTime>.65){Shot(TEXT("Barrier"));Stage=10;}
    }
    if((Stage==10 && Clock-BenchTime>1.4)||Clock>23.){
        UE_LOG(LogTemp,Display,TEXT("JD post-solve max %.3f mm | >2mm longest %d ticks"),MaxOverlap*1000.,LongestCompression);
        CrashChecksPassed=CrashChecksPassed && MaxOverlap<.005 && LongestCompression<2;
        UE_LOG(LogTemp,Display,TEXT("JD crash %s | stage %d | wall Y %.3f | health %.2f | impacts %d"),
            CrashChecksPassed && Stage==10?TEXT("PASS"):TEXT("FAIL"),Stage,Car.y,Car.damage.health,ImpactCount);
        WriteReport();FinishedTest=true;
        UKismetSystemLibrary::QuitGame(this,Pilot,EQuitPreference::Quit,false);
    }
}
