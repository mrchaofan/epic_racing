#pragma once
#include "CoreMinimal.h"
#include "DriveSim.h"

class AActor;
class UProceduralMeshComponent;

// Contact effects are presentation only. Hit takes a UE world point (cm),
// a world impulse normal and SI speeds. Advance the pool at the physics rate.
struct FJDImpactFX {
    void Prepare(AActor* Host);
    void Hit(FVector worldPointCm,FVector direction,double dv,double tangentialSpeed,bool westDeck);
    void Step(const jd::Sim& car,double dt,bool westDeck);
    void Draw(AActor* Host,FVector Eye);
    int32 SparkCount=0,ChipCount=0,SteamCount=0;
private:
    enum EKind : uint8 { Spark,Chip,Steam,KindCount };
    struct FParticle {
        FVector P=FVector::ZeroVector,V=FVector::ZeroVector;
        double Age=0.,Life=1.,Width=1.,Angle=0.,Spin=0.,Opacity=1.;
        int32 Bounces=0,Tile=0;
        bool WestDeck=false;
    };
    struct FBatch {
        TArray<FParticle> Live;
        TArray<FVector> Points,Normals;
        TArray<FVector2D> UV;
        TArray<FColor> Colors;
        bool Visible=false;
    } Batch[KindCount];
    TWeakObjectPtr<UProceduralMeshComponent> Mesh;
    FRandomStream Random{461904};
    FVector CarVelocity=FVector::ZeroVector,LastHit=FVector::ZeroVector;
    FVector Previous=FVector::ZeroVector;
    double SteamBudget=0.,LastAge=1.,LastStrength=0.,Clock=0.;
    int32 PreviousModel=-1;
    double Range(double A,double B){return A+(B-A)*Random.FRand();}
};
