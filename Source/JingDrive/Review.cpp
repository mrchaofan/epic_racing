#include "Driver.h"

#if !UE_BUILD_SHIPPING
#include "Camera/CameraComponent.h"
#include "SteeringInput.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMemory.h"
#include "UnrealClient.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Kismet/KismetSystemLibrary.h"
#include <cmath>
#include <algorithm>

namespace {
FString CaptureRoot(){return FPaths::ConvertRelativePathToFull((FPlatformProperties::RequiresCookedData()?FPaths::ProjectSavedDir():FPaths::ProjectDir())/TEXT("Captures"));}

double ReviewSteer(const jd::Sim& car,double error){
    // Generate stick input for the requested road-wheel angle in replays.
    const double angle=std::clamp(.62*error-.16*car.r,-.44,.44);
    const double frontLateral=car.v+car.r*car.setup.wheelbase*(1.-car.setup.frontWeight);
    const double sign=std::copysign(1.,angle);
    double low=0.,high=1.;
    for(int i=0;i<16;++i){
        const double stick=.5*(low+high);
        const auto input=jd::SteeringInput::sample(car.u,car.v,frontLateral,sign*stick,true);
        if(std::abs(input.rack)<std::abs(angle))low=stick;
        else high=stick;
    }
    return sign*.5*(low+high);
}
}

void AJDDriver::Shot(const FString& Label){
    if(Clip||NoShots)return;
    IFileManager::Get().MakeDirectory(*CaptureRoot(),true);
    FScreenshotRequest::RequestScreenshot(CaptureRoot()/(Label+TEXT(".png")),!Clean,false,false,FIntRect(),true);
    UE_LOG(LogTemp,Display,TEXT("JD capture %s at %.2f %.2f kmh %.1f"),*Label,Car.x,Car.y,Car.u*3.6);
}
void AJDDriver::RunTest(){
    Raw={};
    if(FinishedTest)return;
    if(RouteTest||PatrolTest){TestRoads();return;}
    if(BridgeTrafficQA){
        // Watch one naturally spawned vehicle approach and pass on the deck.
        Raw.brake=1.;
        if(!Stage){
            for(int i=jd::Street::firstCivilian;i<Street.fleetSize();++i){
                const auto& car=Street.cars[i];
                if(!car.visible || car.p.x<Car.x-13. || car.p.x>Car.x-10. ||
                   std::abs(car.p.y-jd::bridgeFinish.y)>jd::bridgeHalfWidth ||
                   car.speed*std::cos(car.yaw)<2.)continue;
                Stage=i;
                Shot(TEXT("BridgeTraffic"));
                break;
            }
        }else{
            const auto& car=Street.cars[Stage];
            if(car.visible && car.p.x>Car.x+2. && std::abs(car.p.y-Car.y)<jd::bridgeHalfWidth &&
               jd::height(car.p.x,car.p.y)>7.5){
                UE_LOG(LogTemp,Display,TEXT("JD bridge traffic PASS | oncoming slot %d passed on deck"),Stage);
                FinishedTest=true;
                UKismetSystemLibrary::QuitGame(this,Pilot,EQuitPreference::Quit,false);
            }
        }
        return;
    }
    if(RaceTest){
        if(BridgeRaceQA && Stage==0){
            if(!KeyFrame){
                Map=true;MapTarget=jd::bridgeDestination;Street.choose(MapTarget);
                if(Clock>.85){Shot(TEXT("BridgeMap"));KeyFrame=1;}
                return;
            }
            if(Map){Map=false;return;}
            if(KeyFrame==1){
                const double left=jd::bridgeStart.x-Car.x;
                const double speed=std::min(12.,std::sqrt(7.*std::max(0.,left-7.)));
                Raw.gamepad=true;
                Raw.throttle=std::clamp((speed-Car.u)*.36,0.,1.);
                Raw.brake=left<7. ? 1.:std::clamp((Car.u-speed)*.16,0.,.52);
                if(left<24. && !BenchTime){Shot(TEXT("BridgeApproach"));BenchTime=Clock;}
                if(Street.nearby==jd::bridgeMeet && std::abs(Car.u)<.1){
                    Shot(TEXT("BridgeEntry"));KeyFrame=2;BenchTime=Clock;
                }
                return;
            }
            if(Clock-BenchTime<.7)return;
        }
        if(Stage==0 && Clock>2){
            const bool entered=Street.enter({Car.x,Car.y});
            if(BridgeRaceQA){
                const bool pass=entered && Street.event==jd::bridgeMeet && Street.course==jd::bridgeCourse()
                    && std::abs(Car.u)<2. && ImpactCount==0;
                UE_LOG(LogTemp,Display,TEXT("JD bridge entry %s | %d gates"),pass?TEXT("PASS"):TEXT("FAIL"),int(Street.course.size())-1);
            }
            ++Stage;
        }
        if(Stage==1 && Street.countdown<=2.){Shot(BridgeRaceQA?TEXT("BridgeCountdown"):TEXT("Countdown"));++Stage;}
        if(BridgeRaceQA)BridgePeak=FMath::Max(BridgePeak,jd::height(Car.x,Car.y));
        if(!Street.racing||Street.countdown>0){
            if(Street.result==jd::Result::Finished && Stage<7){
                if(BridgeRaceQA){
                    // Drive through the first junction to test the entire exit.
                    const double laneY=jd::bridgeExit.y-1.8;
                    const double junction=Car.x-jd::bridgeExit.x;
                    constexpr double speed=9.;
                    Raw.gamepad=true;
                    Raw.throttle=std::clamp((speed-Car.u)*.36,0.,1.);
                    Raw.brake=std::clamp((Car.u-speed)*.25,0.,.75);
                    Raw.steer=ReviewSteer(Car,jd::wrap(std::atan2(laneY-Car.y,-10.)-Car.yaw));
                    if(junction< -12.){
                        const bool clear=std::abs(Car.y-laneY)<.5 && ImpactCount==0;
                        UE_LOG(LogTemp,Display,TEXT("JD bridge exit %s | %.2f %.2f"),clear?TEXT("PASS"):TEXT("FAIL"),Car.x,Car.y);
                        Stage=7;
                    }
                }else Raw.brake=1;
                if(Street.report<4.35 && Stage<6){
                    Shot(BridgeRaceQA?TEXT("BridgeFinish"):TEXT("Finish"));Stage=6;
                    if(BridgeRaceQA){
                        const bool pass=Street.checkpoint==int(Street.course.size()) && BridgePeak>7.5 &&
                            Street.winnings>0 && Street.best[jd::bridgeMeet]==Street.timer && ImpactCount==0;
                        UE_LOG(LogTemp,Display,TEXT("JD bridge race %s | %d gates | deck %.2f m | %.2f s | %d impacts"),
                            pass?TEXT("PASS"):TEXT("FAIL"),Street.checkpoint-1,BridgePeak,Street.timer,ImpactCount);
                    }
                }
                if(Street.heat==jd::Heat::Busted){Shot(TEXT("RaceBusted"));Stage=7;}
            }
            return;
        }
        if(BridgeRaceQA){
            if(Stage==2 && BridgePeak>7.5){Shot(TEXT("BridgeSprint"));++Stage;}
            if(Stage==3 && Car.y< -856.){Shot(TEXT("BridgeBend"));++Stage;}
        }else{
            if(Stage==2 && Street.timer>5){Shot(TEXT("Sprint"));++Stage;}
            if(Stage==3 && Street.timer>9){if(Street.wanted())Shot(TEXT("RacePursuit"));++Stage;}
            if(Stage==4 && Street.timer>28){Shot(TEXT("WangjingRoad"));++Stage;}
        }
        jd::Node P{Car.x,Car.y};
        auto N=jd::place(Street.course[Street.checkpoint]);
        double D=jd::dist(P,N);
        double Change=Street.checkpoint+1<int(Street.course.size())?
            std::abs(jd::wrap(jd::bearing(N,jd::place(Street.course[Street.checkpoint+1]))-jd::bearing(P,N))):2.;
        const double Err=jd::wrap(jd::bearing(P,N)-Car.yaw);
        // The dedicated patrol replay covers speeding and arrest. Keep the
        // sprint below the speed limit and brake earlier for each turn.
        constexpr double topSpeed=26.7;
        double Speed=Change<.28?topSpeed:std::min(topSpeed,std::sqrt(58.+8.*std::max(0.,D-17.)));
        if(BridgeRaceQA)Speed=std::min(Speed,jd::bridgeDrivingLimit(Car.x));
        if(std::abs(Err)>.50)Speed=std::min(Speed,7.6);
        Raw.gamepad=true;
        Raw.throttle=std::clamp((Speed-Car.u)*.36,0.,1.);
        Raw.brake=std::clamp((Car.u-Speed)*.16,0.,.52);
        Raw.steer=ReviewSteer(Car,Err);
        return;
    }
    // The QA-only sequence manipulates the same inputs as the human driver.
    // It neither sets world positions nor changes the player's save.
    const double T=Clock;
    if(Stage==0 && T>3){Shot(TEXT("Arrival"));++Stage;}
    if(Stage==1 && T>3.6){ViewOverride=3;Clean=true;++Stage;}
    if(Stage==2 && T>4.25){Shot(TEXT("E46"));++Stage;}
    if(Stage==3 && T>4.8){ViewOverride=5;++Stage;}
    if(Stage==4 && T>5.4){Shot(TEXT("Nose"));++Stage;}
    if(Stage==5 && T>6){ViewOverride=4;++Stage;}
    if(Stage==6 && T>6.8){Shot(TEXT("District"));++Stage;}
    if(Stage==7 && T>7.3){ViewOverride=-1;Clean=false;Garage=true;LookTime=0;MenuRow=2;++Stage;}
    if(Stage==8 && T>8.1){Shot(TEXT("GarageBefore"));++Stage;}
    if(Stage==9 && T>8.6){Look.paint=1;Look.rim=2;Look.wing=false;LookTime=0;Body(false);++Stage;}
    if(Stage==10 && T>9.4){Shot(TEXT("GarageAfter"));++Stage;}
    if(Stage==11 && T>10){Garage=false;Look={};Body(false);Street.choose(1);Map=true;++Stage;}
    if(Stage==12 && T>10.65){Shot(TEXT("Map"));++Stage;}
    if(Stage==13 && T>11.2){Map=false;++Stage;}
    if(T>11.3 && T<16.85)Raw.throttle=1;
    if(Stage==14 && T>15.4){Shot(TEXT("Drive"));++Stage;}
    if(Stage==15 && T>15.97)Telemetry=true;
    if(Stage==15 && T>16.35){Shot(TEXT("Telemetry"));++Stage;}
    if(T>=16.85 && T<20.8)Raw.brake=1;
    if(T>=20.8 && T<23.5){Raw.reverse=true;Raw.throttle=.62;}
    if(T>=23.5)Raw.brake=1;
    if(Stage==16 && T>22.8){Shot(TEXT("Reverse"));++Stage;}
}
void AJDDriver::CheckDrive(){
    if(FinishedTest)return;
    if(Clip && RaceTest){
        if(Clock>=2.1 && KeyFrame<450){
            const auto Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("QA/Frames"));
            FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("JD%04d.png"),KeyFrame++),true,false,false,FIntRect(),true);
        }else if(KeyFrame>=450){
            FinishedTest=true;
            UKismetSystemLibrary::QuitGame(this,Pilot,EQuitPreference::Quit,false);
        }
        return;
    }
    if(Clock-LastLog>.095){
        LastLog=Clock;
        Trace+=FString::Printf(TEXT("%.3f,%.3f,%.3f,%.2f,%d,%.0f,%.2f,%.2f,%.2f,%.4f,%.4f,%.4f,%.4f,%.4f,%.0f,%.0f,%.0f,%.0f,%d,%d,%d,%d\n"),
            Clock,Car.x,Car.y,Car.u*3.6,Car.gear,Car.rpm,Raw.throttle,Raw.brake,Raw.steer,Car.steer,Car.beta,Car.r,
            Car.frontSlip,Car.rearSlip,Car.load[0],Car.load[1],Car.load[2],Car.load[3],int(Street.heat),Street.checkpoint,Street.rank,ImpactCount);
    }
    if((RaceTest && Clock>5)||(!RaceTest && Clock>11.4)){
        Timings.Add(Elapsed);
    }
    const bool raceDone=!Street.racing && Stage>=2 && Street.report<=0 &&
        (Stage==7 || (LoopQA<0 && !BridgeRaceQA && !Street.wanted()));
    if((DriveTest && Clock>(RouteTest?166.:26.)) || (RaceTest && (Clock>(LoopQA>=0?205.:135.) || raceDone))){
        WriteReport();FinishedTest=true;
        UKismetSystemLibrary::QuitGame(this,Pilot,EQuitPreference::Quit,false);
    }
}
void AJDDriver::WriteReport(){
    IFileManager::Get().MakeDirectory(*CaptureRoot(),true);
    FString Base=CaptureRoot()/(LoopQA==jd::northLoopMeet?TEXT("NorthLoop"):LoopQA==jd::southLoopMeet?TEXT("SouthLoop"):BridgeRaceQA?TEXT("BridgeRace"):CrashTest?TEXT("Crash"):NoShots?TEXT("Smooth"):
        RaceTest?TEXT("Sprint"):RouteTest?TEXT("ArtTour"):PatrolTest?TEXT("PatrolTest"):TEXT("Drive"));
    FFileHelper::SaveStringToFile(Trace,*(Base+TEXT(".csv")));
    if(Timings.Num()<2)return;
    const double Total=Timings.Last()-Timings[0];
    int Hitches=0,OverBudget=0;
    for(int i=Timings.Num()-1;i>0;--i){
        const double at=Timings[i];
        Timings[i]=(at-Timings[i-1])*1000.;
        if(Timings[i]>100.)UE_LOG(LogTemp,Display,TEXT("JD slow frame %.1f ms index %d | elapsed %.3f s"),Timings[i],i,at);
        if(Timings[i]>50.)++Hitches;
        if(Timings[i]>1000./30.)++OverBudget;
    }
    Timings.RemoveAt(0);Timings.Sort();
    const auto Mem=FPlatformMemory::GetStats();
    auto* VP=GetWorld()->GetGameViewport();
    FIntPoint Size=VP && VP->Viewport?VP->Viewport->GetSizeXY():FIntPoint(0,0);
    FString Summary=FString::Printf(TEXT("UE 5.9 -game | %d x %d | %.2f real s | %d frames | avg %.2f FPS | p99 %.2f ms | worst %.2f ms | >50ms %d | process physical %.1f MiB | peak %.1f MiB\nQA generated inputs | sim %.2f s | x %.2f y %.2f | impacts %d | heat %d | passed %d/%d | result %d | reward %d\n"),
        Size.X,Size.Y,Total,Timings.Num(),Timings.Num()/Total,Timings[int(.99*(Timings.Num()-1))],Timings.Last(),Hitches,
        Mem.UsedPhysical/1048576.,Mem.PeakUsedPhysical/1048576.,Clock,Car.x,Car.y,ImpactCount,int(Street.heat),
        FMath::Max(0,Street.checkpoint-1),FMath::Max(0,int(Street.course.size())-1),int(Street.result),Street.winnings);
    Summary+=FString::Printf(TEXT("JD frame budget | >33.33ms %d (%.3f%%) | P95 %.2f ms | P99.9 %.2f ms | vehicle %.1f HP\n"),
        OverBudget,100.*OverBudget/Timings.Num(),Timings[int(.95*(Timings.Num()-1))],Timings[int(.999*(Timings.Num()-1))],Car.damage.health);
    Summary+=FString::Printf(TEXT("JD post-solve max %.3f mm | >2mm longest %d ticks\n"),MaxOverlap*1000.,LongestCompression);
    FFileHelper::SaveStringToFile(Summary,*(Base+TEXT(".txt")));
    UE_LOG(LogTemp,Display,TEXT("JD report %s"),*Summary);
}

// A QA-only camera dolly. It never moves the car or changes any mission state.
void AJDDriver::SurveyStreet(){
    struct Stop {const TCHAR* name; FVector eye, target; double fov;};
    const Stop stops[]={
        {TEXT("Street"),{3.6,-18,1.45},{9.1,-45,3.7},59},
        {TEXT("Headlight"),{1.12,-3.13,.83},{.53,-1.95,.648},34},
        {TEXT("TailLight"),{1.25,3.84,1.04},{.437,2.22,.806},40},
        {TEXT("Registration"),{.40,4.45,.94},{.0,2.28,.77},48},
        {TEXT("Rim"),{3.96,-2.83,.74},{.77,-1.19,.54},39},
        {TEXT("Patrol"),{5.,5.,1.15},{0.,0.,.81},46},
        {TEXT("Wangjing"),{340,-905,2.1},{317,-1180,78},82},
        {TEXT("Campus"),{340,-994,1.8},{420,-1176,22},55},
        {TEXT("Soho"),{340,-967,2.1},{239,-1175,86},91},
        {TEXT("North"),{690,-2784,102.1},{555,-3430,206},76},
        {TEXT("South"),{685,-2664,103.},{325,1100,63},58},
        {TEXT("CityEdge"),{492,254,1.9},{500,900,19},58},
        {TEXT("ArtPark"),{694,-905,2.7},{727,-905,5.4},66},
        {TEXT("Cafe"),{832,-898,2.1},{850,-917,3.9},68},
        {TEXT("Factory"),{771,-904,2.7},{792,-923,7.4},64},
        {TEXT("Train"),{827,-901,2.4},{809,-887,3.2},65},
        {TEXT("PatrolSide"),{-5.5,-5.3,1.4},{-.15,0.,.82},44},
        {TEXT("Arts"),{695,-799,137},{878,-910,0},67},
        {TEXT("Wall"),{493.,318.,1.4},{496.24,327.47,1.4},82},
        {TEXT("Foothills"),{495,-1487,8.9},{442,-3250,159},52},
        {TEXT("Ridge"),{540,-2785,102.2},{503,-3200,149},51},
        {TEXT("MountainBend"),{913,-1631,72.},{782,-1640,19.},50},
        {TEXT("RetailCourt"),{-73,-453,15.8},{-54,-435,1.1},66},
        {TEXT("BridgePanorama"),{1400,-1070,112},{1108,-812,4},60},
        {TEXT("WestInterchange"),{-936.,-91.,175.},{-601.,-215.,-14.},71},
        {TEXT("HutongDeck"),{-876.,-432.,56.},{-740.,-326.,3.},61},
        {TEXT("HutongGate"),{-782.,-310.,24.},{-813.,-357.,16.},69},
        {TEXT("HutongTurn"),{-854.,-127.,43.},{-754.,-210.,9.},63},
        {TEXT("HutongCrossing"),{-757.,-374.,11.},{-813.,-351.,10.},63},
        {TEXT("HutongLane"),{-849.,-360.,2.2},{-787.,-361.,12.},77},
        {TEXT("HutongRoofs"),{-740.,-133.,74.},{-610.,-321.,-11.},64},
    };
    Clean=true;
    if(Stage>=int(UE_ARRAY_COUNT(stops))){
        if(Clock-LastLog>.27){FinishedTest=true;UKismetSystemLibrary::QuitGame(this,Pilot,EQuitPreference::Quit,false);}
        return;
    }
    auto& view=stops[Stage];
    FVector Eye=view.eye*100.,Target=view.target*100.;
    if(FCString::Strncmp(view.name,TEXT("Patrol"),6)==0){
        FTransform T=Fleet[1].Owner->GetActorTransform();
        Eye=T.TransformPosition(Eye);Target=T.TransformPosition(Target);
    }
    Lens->SetWorldLocationAndRotation(Eye,(Target-Eye).Rotation());
    Lens->SetFieldOfView(view.fov);
    if(Clock-LastLog>(Stage==0?3.:.84)){
        Shot(view.name);++Stage;LastLog=Clock;
    }
}

// An independent free-drive route, unaffected by sprint results, race gates or
// player saves. Both test cases drive with steering and pedals only.
void AJDDriver::TestRoads(){
    const jd::Node P{Car.x,Car.y};
    if(PatrolTest){
        if(Clock<1.35){Street.credits=600;return;}
        Raw.gamepad=true;
        if(Car.y> -166 && Stage<3)Raw.throttle=std::clamp((33.-Car.u)*.52,0.,1.);
        else Raw.brake=1;
        if(Stage==0 && Street.heat==jd::Heat::Pursuit){Shot(TEXT("Pursuit"));Stage=1;}
        if(Stage==1 && Street.heat==jd::Heat::Pursuit && Street.heatTime>1.9){Stage=2;Clean=true;}
        if(Stage==2 && Street.heatTime>2.57){Shot(TEXT("Siren"));Stage=3;}
        if(Stage==3 && Street.heatTime>3.08){Stage=4;Clean=false;}
        if(Stage==4 && Street.heat==jd::Heat::Busted){
            Stage=5;BenchTime=Clock;KeyFrame=0;
            UE_LOG(LogTemp,Display,TEXT("JD speeding pursuit and stop PASS at %.2f"),Clock);
        }
        if(Stage==5 && Street.heat==jd::Heat::Busted){
            if(!KeyFrame && RespawnProgress()>=.1f){Shot(TEXT("BustedEarly"));++KeyFrame;}
            else if(KeyFrame==1 && RespawnProgress()>=.5f){Shot(TEXT("Busted"));++KeyFrame;}
        }
        if(Stage==5 && Street.heat==jd::Heat::Free){
            const double Delay=BenchMark;
            const bool Returned=KeyFrame==2 && Clock==BenchTime && Delay>=5. && Delay<5.3 && Street.nearby==0 && Street.credits==300 &&
                !Street.racing && Street.destination<0 && Car.damage.health>=99.99 &&
                jd::dist(P,jd::place(jd::meet(0)))<16. && std::hypot(Car.u,Car.v)<.1;
            UE_LOG(LogTemp,Display,TEXT("JD busted respawn %s | %.2f s | %.2f %.2f | %d CR"),
                Returned?TEXT("PASS"):TEXT("FAIL"),Delay,P.x,P.y,Street.credits);
            Stage=6;BenchTime=Clock;
        }
        if(Stage==6 && Clock-BenchTime>.35){
            WriteReport();FinishedTest=true;
            UKismetSystemLibrary::QuitGame(this,Pilot,EQuitPreference::Quit,false);
        }
        return;
    }
    if(!Stage){
        Street.choose(3);MapTarget=3;Map=true;
        Tour=jd::route(jd::meet(0),jd::navigationNode(3));
        Stage=1;
    }
    if(Clock<2.5)return;
    if(Map && !KeyFrame){Shot(TEXT("ArtMap"));KeyFrame=1;}
    if(Clock<3.25)return;
    Map=false;
    if(Stage>=int(Tour.size())){
        Raw.brake=1.;
        if(std::abs(Car.u)<.15 && Street.destination<0 && KeyFrame==1){
            Shot(TEXT("CafeArrival"));KeyFrame=2;LookTime=Clock;
            UE_LOG(LogTemp,Display,TEXT("JD free drive to 798 PASS at %.2f %.2f after %.2fs, heat %d, impacts %d"),P.x,P.y,Clock,int(Street.heat),ImpactCount);
        }
        if(KeyFrame==2 && Clock-LookTime>1.){
            WriteReport();FinishedTest=true;
            UKismetSystemLibrary::QuitGame(this,Pilot,EQuitPreference::Quit,false);
        }
        return;
    }
    auto N=jd::place(Tour[Stage]);
    double d=jd::dist(P,N);
    const bool last=(Stage+1==int(Tour.size()));
    const double turn=last?2.:std::abs(jd::wrap(jd::bearing(N,jd::place(Tour[Stage+1]))-jd::bearing(P,N)));
    double speed=std::min(21.,std::sqrt((last?7.:42.)+10.*std::max(0.,d-(last?6.:14.))));
    if(turn<.28)speed=21.;
    double error=jd::wrap(jd::bearing(P,N)-Car.yaw);
    if(std::abs(error)>.45)speed=6.2;
    Raw.gamepad=true;
    Raw.throttle=std::clamp((speed-Car.u)*.35,0.,1.);
    Raw.brake=std::clamp((Car.u-speed)*.16,0.,.52);
    Raw.steer=ReviewSteer(Car,error);
    if(d<(last?5.:11.5)){
        UE_LOG(LogTemp,Display,TEXT("JD free drive point %d/%d at %.1f %.1f"),Stage,int(Tour.size()-1),Car.x,Car.y);
        ++Stage;
    }
}

#endif // !UE_BUILD_SHIPPING
