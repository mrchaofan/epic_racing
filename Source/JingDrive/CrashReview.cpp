#include "Driver.h"

#if !UE_BUILD_SHIPPING
#include "City.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include <cmath>

// Drive through the real fixture location after the first contact.
void AJDDriver::CheckStreetProps(){
    struct Case {
        const TCHAR* Name;
        jd::Node Position;
        double Heading,Runup=9.,ProbeHeight=.65;
        jd::Node Neighbor{};
    };
    static constexpr Case cases[]={
        {TEXT("lamp"),{18.,19.},0.},
        {TEXT("tree"),{722.,-912.7},-UE_DOUBLE_HALF_PI},
        {TEXT("barrier"),{211.,339.},0.,9.,.65,{0.,2.6}},
        {TEXT("city rail"),{5.81,-92.75},UE_DOUBLE_PI,5.,.875,{0.,2.5}},
        {TEXT("mountain rail"),{500.37,-1414.-2.5*(43./7.)},0.,5.8,.66,{0.,-43./7.}},
        {TEXT("lookout rail"),{606.,-2821.},-UE_DOUBLE_HALF_PI,9.,.65,{4.,0.}},
        {TEXT("practice rail"),{156.48,jd::driftEnd},UE_DOUBLE_HALF_PI,9.,.65,{3.04,0.}}
    };
    Raw={};
    if(Clock<.95)return;
    const auto baseOf=[](const Case& fixture){return FVector(fixture.Position.x*100.,fixture.Position.y*100.,0.);};
    const auto forwardOf=[](const Case& fixture){return FVector(std::cos(fixture.Heading),std::sin(fixture.Heading),0.);};
    if(Stage==int32(UE_ARRAY_COUNT(cases))){
        Raw.brake=1.;
        if(Clock-BenchTime<1.8)return;
        bool settled=true;
        for(const auto& fixture:cases){
            FCityPropMotion motion;
            const bool down=GetCityPropMotion(GetWorld(),baseOf(fixture),motion);
            const double travel=FVector::DotProduct(motion.Displacement,forwardOf(fixture))*.01;
            const bool pass=down && motion.Settled && travel>.8 && travel<9. && motion.PeakLift>12.;
            settled&=pass;
            UE_LOG(LogTemp,Display,TEXT("JD fixture %s flight %s | forward %.2f m | lift %.2f m | settled %d"),
                fixture.Name,pass?TEXT("PASS"):TEXT("FAIL"),travel,motion.PeakLift*.01,int(motion.Settled));
        }
        UE_LOG(LogTemp,Display,TEXT("JD fixture flight %s"),settled?TEXT("PASS"):TEXT("FAIL"));
        FinishedTest=true;
        UKismetSystemLibrary::QuitGame(this,Pilot,EQuitPreference::Quit,false);
        return;
    }
    const auto& test=cases[Stage];
    const FVector direction=forwardOf(test),base=baseOf(test);
    if(!KeyFrame){
        Car.reset(test.Position.x-test.Runup*direction.X,test.Position.y-test.Runup*direction.Y,test.Heading,Look.model);
        Previous.valid=false;
        BenchTime=Clock;
        BenchMark=ImpactCount;
        BenchDistance=0.;
        KeyFrame=1;
    }
    Raw.throttle=1.;
    FCityPropMotion motion;
    const bool down=GetCityPropMotion(GetWorld(),base,motion);
    if(KeyFrame==1){
        if(down){BenchDistance=std::max(0.,BenchDistance-Car.u);KeyFrame=2;}
        else BenchDistance=std::max(BenchDistance,Car.u);
    }
    const double gap=(test.Position.x-Car.x)*direction.X+(test.Position.y-Car.y)*direction.Y;
    if(gap>-.6 && Clock-BenchTime<5.)return;
    const auto clear=[&](FVector at){
        const FVector centre=at+FVector(0.,0.,100.*(jd::height(at.X*.01,at.Y*.01)+test.ProbeHeight));
        const FVector width=direction*45.;
        return !GetWorld()->LineTraceTestByChannel(centre-width,centre+width,ECC_WorldStatic);
    };
    const auto& damage=Car.damage;
    bool intact=damage.health==100. && damage.engine==0. && damage.cooling==0. && damage.power==1.;
    for(double condition:damage.wheel)intact&=condition==0.;
    const FVector offset(test.Neighbor.x*100.,test.Neighbor.y*100.,0.);
    const bool neighbor=offset.IsZero() || !clear(base+offset);
    const bool pass=down && clear(base) && neighbor && ImpactCount==BenchMark+1 && gap<=-.6 && BenchDistance<1.5 && intact &&
        FVector::DotProduct(motion.Displacement,direction)>30. && motion.PeakLift>12. &&
        Impacts.ChipCount==0 && Impacts.SparkCount==0 && MaxOverlap<.005;
    UE_LOG(LogTemp,Display,TEXT("JD fixture %s %s | gap %.3f m | speed loss %.2f m/s | health %.2f | max overlap %.3f mm"),
        test.Name,pass?TEXT("PASS"):TEXT("FAIL"),gap,BenchDistance,damage.health,1000.*MaxOverlap);
    if(!pass){
        Raw={};
        FinishedTest=true;
        UKismetSystemLibrary::QuitGame(this,Pilot,EQuitPreference::Quit,false);
    }else{++Stage;KeyFrame=0;BenchTime=Clock;}
}

// Park a marked unit at an angle on the practice apron. The player starts
// stationary and accelerates on the same tyres / inputs as in free drive.
void AJDDriver::CollisionCheck(){
    if(FinishedTest)return;
    static const bool propTest=FParse::Param(FCommandLine::Get(),TEXT("JDPropTest"));
    if(propTest){CheckStreetProps();return;}
    static const bool curbTest=FParse::Param(FCommandLine::Get(),TEXT("JDCurbTest"));
    if(curbTest){CheckCurb();return;}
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
        if(Car.x>161. && !KeyFrame){
            CrashChecksPassed&=unit.healthOpacity()==0.f;
            Shot(TEXT("Approach"));KeyFrame=1;
        }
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
        if(Stage==3 && age>.71){
            HealthMarkers markers;
            VisibleHealth(markers);
            CrashChecksPassed&=markers.ContainsByPredicate([](const HealthMarker& m){return m.Police && m.Opacity==1.f;});
            Shot(TEXT("DamageHUD"));Stage=4;
        }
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
        if(Stage==7 && age>4.3 && Clean){
            const bool expired=unit.healthOpacity()==0.f && unit.damage.health<99.;
            UE_LOG(LogTemp,Display,TEXT("JD crash patrol health notice %s | age %.2f s | patrol %.2f HP"),
                expired?TEXT("PASS"):TEXT("FAIL"),age,unit.damage.health);
            CrashChecksPassed&=expired;
            ViewOverride=-1;Clean=false;Shot(TEXT("DamageHUDExpired"));
        }
        if(Stage==7 && age>4.55){
            // Separate stationary-start impact on an actual Chaos scene collider.
            Street.heat=jd::Heat::Free;Street.heatTime=0.;
            Car.reset(126.,385.,-UE_DOUBLE_HALF_PI,0);
            Previous.valid=false;ViewOverride=-1;Clean=false;
            BenchTime=Clock;Stage=8;
            CrashChecksPassed=CrashChecksPassed && Car.damage.health==100. && Car.damage.power==1.;
        }
        if(Stage==8){
            Raw.brake=0.;Raw.throttle=1.;
            if(Car.damage.health<99.){
                Stage=9;BenchTime=Clock;
                CrashChecksPassed=CrashChecksPassed && Car.y>jd::driftGate.y && Car.y<jd::driftGate.y+9.;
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

#endif // !UE_BUILD_SHIPPING
