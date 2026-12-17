#pragma once
#include "CoreMinimal.h"
#include "DriveSim.h"

class AActor;
class UProceduralMeshComponent;

struct FJDTyreEffects {
    void Prepare(AActor* Host);
    void Step(const jd::Sim& Car,double Dt,bool westDeck,bool emit=true);
    void Draw(AActor* Host,FVector Eye);
    int32 SmokeCount=0,DustCount=0;
private:
    static constexpr int Capacity=224;
    struct FCloud {
        FVector Position,Velocity;
        double Age=0.,Life=1.,Radius=.1,Growth=1.,Angle=0.,Spin=0.,Alpha=.2,Aspect=1.;
        int Tile=0;
        bool WestDeck=false;
    };
    struct FSource {
        double Heat=0.,CloudBudget=0.,ChipBudget=0.;
    } Source[4];
    TWeakObjectPtr<UProceduralMeshComponent> Mesh;
    TArray<FCloud> Active;
    TArray<FVector> Positions;
    TArray<FVector2D> UV;
    TArray<FColor> Tint;
    FRandomStream Random{351091};
    double Time=0.;
    FVector Last=FVector::ZeroVector;
    int LastCar=-1;
};
