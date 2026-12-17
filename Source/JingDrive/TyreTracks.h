#pragma once
#include "CoreMinimal.h"
#include "DriveSim.h"

class UProceduralMeshComponent;
class UMaterialInterface;

// Record SI wheel motion at the physics rate. Only the active buffer needs a
// render upload, irrespective of the distance already covered by the car.
struct FJDTyreTracks {
    void Prepare(AActor* Host);
    void ResetContacts();
    void Record(const jd::Sim& Car,const jd::Input& Raw,double Dt,bool westDeck);
    void Render(AActor* Host);
    int32 Segments=0;
    double Deposited[4]{};
private:
    struct FTip {
        FVector Position=FVector::ZeroVector,Half=FVector::ZeroVector;
        double Distance=0.,Strength=0.;
        bool Live=false,WestDeck=false;
    } Contact[4];
    static constexpr int Capacity=192, Count=24;
    struct FTile {
        TWeakObjectPtr<UProceduralMeshComponent> Geometry;
        TArray<FVector> XYZ;
        TArray<FVector2D> UV;
        TArray<FColor> Tint;
        bool Dirty=false;
    } Tiles[Count];
    int32 Next=0;
    TWeakObjectPtr<UMaterialInterface> Rubber;
    TArray<int32> Triangles;
    void Ribbon(const FTip& A,const FTip& B);
};
