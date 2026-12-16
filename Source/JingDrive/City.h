#pragma once
#include "Math/Vector.h"
class AActor;
class UPrimitiveComponent;
void BuildCity(AActor* Owner);
bool IsCityStreetProp(const UPrimitiveComponent* Component);
// Darkness in [0,1]. Viewer is the active camera position in UE centimetres.
void UpdateCityNight(AActor* District, float Darkness, const FVector& Viewer);
