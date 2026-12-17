#pragma once
#include "CoreMinimal.h"

class UMaterialInstanceDynamic;
class USceneComponent;
class AActor;
class UTexture;
class UPointLightComponent;
class USpotLightComponent;

// The owner's registered component tree retains all transient meshes and materials.
// Build once per owner. Changing model recreates that tree.
class FCarArt
{
public:
    void Build(AActor* Owner, USceneComponent* Parent, int Model=0, int Style=0);
    void SetStreetProbe(UTexture* Probe);
    void SetNight(float Darkness);
    void Pose(float Steer, float Pitch, float Roll, const double* Spin,const double* Travel=nullptr);
    void PatrolPose(double Time,double Yaw,double Speed,double Spin);
    void Customize(int Paint, int Rims, bool Wing);
    void Siren(bool On, bool Phase);
    void Brakes(bool On, bool Reversing=false);
    // Contacts use axle-local half-length and half-width fractions. deltaV in m/s.
    void Dent(double localX,double localY,double deltaV);
    void Repair();
    bool SupportsWing() const { return Spoiler!=nullptr; }

private:
    USceneComponent *Body=nullptr, *Spoiler=nullptr;
    struct FDamageState;
    TSharedPtr<FDamageState> DamageArt;
    USceneComponent* BodyMount=nullptr;
    int HullId=0;
    UMaterialInstanceDynamic* Stripe=nullptr;
    void UpdateBeams(float Power);
    USceneComponent *Knuckle[4]={}, *Rotor[4]={}, *RimMesh[4][3]={};
    double HubHeight=0.;
    UMaterialInstanceDynamic *Coat=nullptr, *RimFinish=nullptr, *Stop=nullptr, *Optic=nullptr, *Beacon[2]={};
    TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> ProbeMaterials;
    TWeakObjectPtr<UMaterialInstanceDynamic> Reverse, PlateLamp;
    TWeakObjectPtr<UPointLightComponent> BeaconLight;
    TWeakObjectPtr<USpotLightComponent> LowBeams[2], NearBeams[2];
    TWeakObjectPtr<UMaterialInstanceDynamic> DippedLens;
    USceneComponent* LampCarrier=nullptr;
    FVector LiftPivot=FVector::ZeroVector;
    double LiftDegrees=0.;
    float LastNight=-1.f, BeamCandela=0.f;
    bool IsProjector=false;
    void UpdateRearLights();
    double PatrolTime=-1, PatrolYaw=0, PatrolSpeed=0, PatrolSteer=0, PatrolPitch=0, PatrolRoll=0;
    double HalfTrackToBase=.293;
    int LastBrake=-1, LastSiren=-1;
};
