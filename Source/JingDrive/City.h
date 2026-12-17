#pragma once
#include "Math/Vector.h"
class AActor;
class UPrimitiveComponent;
class UWorld;
struct FHitResult;
struct FCityPropContact {
    AActor* District=nullptr;
    int32 Index=INDEX_NONE;
    double Mass=0.;
};
struct FCityPropMotion {
    FVector Displacement=FVector::ZeroVector;
    double PeakLift=0.;
    bool Settled=false;
};
void BuildCity(AActor* Owner);
bool IsCityStreetProp(const UPrimitiveComponent* Component);
FCityPropContact CityPropContact(const FHitResult& Hit);
bool KnockDownCityProp(FCityPropContact Prop,const FVector& Impulse);
bool GetCityPropMotion(const UWorld* World,const FVector& Base,FCityPropMotion& Motion);
// Darkness in [0,1]. Viewer is the active camera position in UE centimetres.
void UpdateCityNight(AActor* District, float Darkness, const FVector& Viewer);
