#include "Driver.h"

#if !UE_BUILD_SHIPPING
#include "ServiceZones.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "InputKeyEventArgs.h"
#include "Kismet/KismetSystemLibrary.h"
#include <algorithm>
#include <cmath>

// Drive through two different kinds of service zone, then start a separate
// low-health wall-impact case. Only this QA mode seeds existing damage.
void AJDDriver::CheckService(){
    Raw={};
    if(FinishedTest)return;
    auto confirm=[&](bool down){
        Pilot->InputKey(FInputKeyEventArgs(GetWorld()->GetGameViewport()->Viewport,
            FInputDeviceId::CreateFromInternalId(0),EKeys::F,down?IE_Pressed:IE_Released,
            down?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    auto damage=[&]{
        Car.damage.impact(1.,0.,18.,Car.setup.mass,0.,jd::Damage::Owner::Player);
        MyArt.Art.Dent(1.,0.,18.);
        CrashChecksPassed&=Car.damage.health<95. && Car.damage.engine>0.;
    };
    const bool repaired=Car.damage.health==100. && Car.damage.engine==0. &&
        Car.damage.cooling==0. && Car.damage.power==1.;
    if(Stage==0){
        if(Clock<.8)return;
        Street.credits=750;Street.best[0]=123.;
        CrashChecksPassed=true;damage();
        MapTarget=jd::destinationCount;
        Street.chooseService(0);Map=true;Stage=1;
    }else if(Stage==1 && Clock>1.35){
        Shot(TEXT("ServiceMap"));Stage=2;
    }else if(Stage==2 && Clock>2.){
        Map=false;Stage=3;
    }
    if(Stage>=3 && Stage<=6)Raw.throttle=1.;
    if(Stage==3 && repaired){
        const bool ok=Car.u>10. && Car.y>8. && Car.y<=20. && RepairNotice>0. && Street.serviceTarget==0;
        UE_LOG(LogTemp,Display,TEXT("JD service meet %s | %.1f km/h | y %.2f"),ok?TEXT("PASS"):TEXT("FAIL"),Car.u*3.6,Car.y);
        CrashChecksPassed&=ok;
        Shot(TEXT("MeetRepair"));Stage=4;
    }else if(Stage==4 && Car.y< -55.){
        damage();Stage=5;
    }else if(Stage==5 && Car.y< -567.){
        Shot(TEXT("ServiceGate"));Stage=6;
    }else if(Stage==6 && repaired){
        const bool ok=Car.u>30. && Car.y< -600. && Car.y> -626. && RepairNotice>0. &&
            Street.serviceTarget==-1 && Street.credits==750 && !ImpactCount;
        UE_LOG(LogTemp,Display,TEXT("JD service roadside %s | %.1f km/h | y %.2f"),ok?TEXT("PASS"):TEXT("FAIL"),Car.u*3.6,Car.y);
        CrashChecksPassed&=ok;
        Shot(TEXT("RoadsideRepair"));Stage=7;BenchTime=Clock;
    }else if(Stage==7 && Clock-BenchTime>.6){
        Car.reset(126.,385.,-UE_DOUBLE_HALF_PI,Look.model);
        ApplyAssists();
        Car.damage.health=5.;
        Street.chooseService(2);
        Previous.valid=false;Stage=8;
    }else if(Stage==8){
        if(Wrecked()){
            CrashChecksPassed&=Car.damage.health==0. && ImpactCount==1;
            BenchTime=Clock;Stage=9;KeyFrame=0;
        }else Raw.throttle=1.;
    }else if(Stage==9 && Wrecked()){
        if(!KeyFrame && RespawnProgress()>=.1f){Shot(TEXT("WreckedEarly"));++KeyFrame;}
        else if(KeyFrame==1 && RespawnProgress()>=.5f){Shot(TEXT("Wrecked"));confirm(true);++KeyFrame;}
    }else if(Stage==9){
        const double delay=BenchMark;
        const bool held=Pilot->Held(EJDCommand::Confirm) && !Pilot->Pressed(EJDCommand::Confirm);
        confirm(false);
        UE_LOG(LogTemp,Display,TEXT("JD respawn held confirm %s"),held?TEXT("PASS"):TEXT("FAIL"));
        const bool ok=held && KeyFrame==2 && Clock==BenchTime && delay>=5. && delay<5.3 && Street.nearby==0 && !Street.racing &&
            Street.heat==jd::Heat::Free && Street.serviceTarget<0 && Street.nav.empty() &&
            Street.credits==750 && Street.best[0]==123. && repaired && std::hypot(Car.u,Car.v)<.1;
        UE_LOG(LogTemp,Display,TEXT("JD wreck respawn %s | %.2f s | %.1f HP | %d CR"),
            ok?TEXT("PASS"):TEXT("FAIL"),delay,Car.damage.health,Street.credits);
        CrashChecksPassed&=ok;
        Stage=10;BenchTime=Clock;
    }
    if((Stage==10 && Clock-BenchTime>.45) || Clock>46.){
        UE_LOG(LogTemp,Display,TEXT("JD service check %s | stage %d | y %.2f"),
            Stage==10 && CrashChecksPassed?TEXT("PASS"):TEXT("FAIL"),Stage,Car.y);
        FinishedTest=true;
        UKismetSystemLibrary::QuitGame(this,Pilot,EQuitPreference::Quit,false);
    }
}

// The steering and pedals of this replay run at the same fixed rate as
// the native road test. No pose or velocity writes after grid placement.
void AJDDriver::CheckLoop(){
    Raw={};
    if(FinishedTest)return;
    const bool north=LoopQA==jd::northLoopMeet;
    const FString name=north?TEXT("North"):TEXT("South");
    if(!Stage){
        Map=true;MapTarget=north?jd::northLoopDestination:jd::southLoopDestination;
        if(Clock>.85){Shot(name+TEXT("Map"));Stage=1;}
    }else if(Stage==1 && Clock>1.6){
        Map=false;Shot(name+TEXT("Entry"));Stage=2;
    }else if(Stage==2 && Clock>2.5){
        const bool entered=Street.enter({Car.x,Car.y});
        const bool ok=entered && Street.event==LoopQA && Street.currentLap()==1 &&
            Street.lapCount()==2 && Street.cars[0].visible && Street.best[LoopQA]==0.;
        UE_LOG(LogTemp,Display,TEXT("JD loop entry %s | %s | %d gates per lap"),
            ok?TEXT("PASS"):TEXT("FAIL"),*name,Street.gatesPerLap());
        Stage=3;
    }
    if(!Street.racing && Street.result==jd::Result::Finished){
        Raw.brake=1.;
        if(Stage<7 && Street.report<4.5){
            const bool ok=Stage==6 && Street.checkpoint==int(Street.course.size()) &&
                Street.credits==Street.winnings && Street.winnings>0 &&
                Street.best[LoopQA]==Street.timer && BridgePeak>14.5 && ImpactCount==0;
            UE_LOG(LogTemp,Display,TEXT("JD loop finish %s | %s | %d gates | peak %.1f m | %.2f s | %d impacts | %d CR"),
                ok?TEXT("PASS"):TEXT("FAIL"),*name,Street.checkpoint-1,BridgePeak,Street.timer,ImpactCount,Street.credits);
            Shot(name+TEXT("Finish"));Stage=7;
        }
        return;
    }
    if(!Street.racing || Street.countdown>0.)return;
    BridgePeak=std::max(BridgePeak,jd::height(Car.x,Car.y,Street.westDeck));
    if(Stage==3 && Street.timer>5.){Shot(name+TEXT("Bend"));Stage=4;}
    else if(Stage==4 && Street.timer>13. && BridgePeak>14.5){Shot(name+TEXT("Deck"));Stage=5;}
    if(Stage==5 && Street.currentLap()==2){
        const bool valid=Street.winnings==0 && Street.credits==0 && Street.best[LoopQA]==0.;
        UE_LOG(LogTemp,Display,TEXT("JD loop lap %s | %s | %.2f s | %d gates"),
            valid?TEXT("PASS"):TEXT("FAIL"),*name,Street.timer,Street.checkpoint-1);
        Shot(name+TEXT("Lap"));Stage=6;
    }
}

// A stopped car sits on the north timing straight. Drive below its footprint
// in a damaged car, then exercise a complete up-ramp and down-ramp in isolation.
void AJDDriver::CheckWest(){
    Raw={};
    if(FinishedTest)return;
    const jd::Node p{Car.x,Car.y};
    auto& upper=Street.cars[jd::Street::firstCivilian];
    if(Clock>165. || ImpactCount>0){
        UE_LOG(LogTemp,Display,TEXT("JD west FAIL | stage %d | %.2f %.2f | impacts %d"),Stage,p.x,p.y,ImpactCount);
        FinishedTest=true;
        UKismetSystemLibrary::QuitGame(this,Pilot,EQuitPreference::Quit,false);
        return;
    }
    if(Stage==0){
        upper={};
        upper.p={jd::northLoopStart.x,p.y};
        upper.yaw=UE_DOUBLE_HALF_PI;
        upper.westDeck=upper.outOfService=true;
        Car.damage.health=80.;
        Street.choose(jd::northLoopDestination);
        Stage=1;
    }
    auto beginRamp=[&](bool ascend){
        const auto junction=ascend?jd::northLoopTurn:jd::southLoopTurn;
        Tour=jd::route(jd::nearest(junction.x,junction.y,false),jd::meet(ascend?jd::northLoopMeet:jd::southLoopMeet));
        if(!ascend)std::reverse(Tour.begin(),Tour.end());
        const auto a=jd::place(Tour[0]),b=jd::place(Tour[1]);
        Car.reset(a.x,a.y,jd::bearing(a,b),Look.model);
        ApplyAssists();
        Previous.valid=false;
        Street.westDeck=!ascend;
        Street.choose(ascend?jd::northLoopDestination:0);
        KeyFrame=1;
        Stage=ascend?3:5;
    };
    if(Stage<=2){
        if(Clock<1.)return;
        Raw.throttle=.66;
        if(Stage==1 && p.x>upper.p.x-20.){Shot(TEXT("Underpass"));Stage=2;}
        if(p.x>upper.p.x+21.){
            const double dz=(Fleet[jd::Street::firstCivilian].Owner->GetActorLocation().Z-GetActorLocation().Z)*.01;
            const bool pass=upper.visible && upper.westDeck && !Street.westDeck && dz>15. &&
                Street.nearby<0 && Street.destination==jd::northLoopDestination && Car.damage.health==80. &&
                upper.damage.health==100. && ImpactCount==0;
            UE_LOG(LogTemp,Display,TEXT("JD west underpass %s | %.2f m separation | %.1f HP | %d impacts"),
                pass?TEXT("PASS"):TEXT("FAIL"),dz,Car.damage.health,ImpactCount);
            upper.visible=false;
            beginRamp(true);
        }
        return;
    }
    const double height=jd::height(p.x,p.y,Street.westDeck);
    if(Stage==3 && height>5.){Shot(TEXT("WestAscent"));Stage=4;}
    if(Stage==5 && height<14.){Shot(TEXT("WestDescent"));Stage=6;}
    if(jd::dist(p,jd::place(Tour.back()))<5.){
        const bool ascend=Stage<=4;
        const bool pass=Car.damage.health==100. && Street.westDeck==ascend &&
            (ascend?height>15. && Street.nearby==jd::northLoopMeet:height<.01 && Street.nearby<0);
        UE_LOG(LogTemp,Display,TEXT("JD west %s %s | %.2f m | %.1f HP | %d impacts"),
            ascend?TEXT("ascent"):TEXT("descent"),pass?TEXT("PASS"):TEXT("FAIL"),height,Car.damage.health,ImpactCount);
        if(ascend)beginRamp(false);
        else{
            FinishedTest=true;
            UKismetSystemLibrary::QuitGame(this,Pilot,EQuitPreference::Quit,false);
        }
        return;
    }
    // Follow the route's centre at low speed. Look through the T junction
    // to turn within the opening, without touching the car's pose.
    while(KeyFrame+1<int(Tour.size()) && jd::dist(p,jd::place(Tour[KeyFrame]))<4.)++KeyFrame;
    jd::Node target=jd::place(Tour.back());
    double look=8.;
    for(int i=KeyFrame;i<int(Tour.size());++i){
        const auto a=jd::place(Tour[i-1]),b=jd::place(Tour[i]);
        const double length=jd::dist(a,b);
        if(i==KeyFrame)look+=((p.x-a.x)*(b.x-a.x)+(p.y-a.y)*(b.y-a.y))/length;
        if(look<=length){
            target={std::lerp(a.x,b.x,look/length),std::lerp(a.y,b.y,look/length)};
            break;
        }
        look-=length;
    }
    const double error=jd::wrap(jd::bearing(p,target)-Car.yaw);
    const double angle=std::atan2(2.35*Car.setup.wheelbase*std::sin(error),jd::dist(p,target));
    const double lateral=Car.v+Car.r*Car.setup.wheelbase*(1.-Car.setup.frontWeight);
    double lo=0.,hi=1.;
    for(int k=0;k<14;++k){
        const auto response=jd::SteeringInput::sample(Car.u,Car.v,lateral,std::copysign((lo+hi)*.5,angle),true);
        if(std::abs(response.rack)<std::abs(angle))lo=(lo+hi)*.5;else hi=(lo+hi)*.5;
    }
    Raw.gamepad=true;
    Raw.steer=std::copysign((lo+hi)*.5,angle);
    const auto join=Stage<=4?jd::northLoopJoin:jd::southLoopJoin;
    const double speed=std::min(14.,std::sqrt(24.+8.*std::max(0.,jd::dist(p,join)-11.)));
    Raw.throttle=std::clamp((speed-Car.u)*.48,0.,1.);
    Raw.brake=std::clamp((Car.u-speed)*.28,0.,.75);
}

#endif // !UE_BUILD_SHIPPING
