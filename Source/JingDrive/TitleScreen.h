#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "TitleScreen.generated.h"

class UMediaPlayer;
class UMediaTexture;

// Exists only before entering the city. Input is handled by the local pilot.
UCLASS()
class UJDTitleScreen : public UUserWidget
{
    GENERATED_BODY()
public:
    bool IsPlayingVideo() const;
    double VideoSeconds() const;
protected:
    void NativeConstruct() override;
    void NativeDestruct() override;
    int32 NativePaint(const FPaintArgs& Args,const FGeometry& Area,const FSlateRect& Clip,
        FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle& Style,bool Enabled) const override;
private:
    UPROPERTY(Transient) TObjectPtr<UMediaPlayer> Movie;
    UPROPERTY(Transient) TObjectPtr<UMediaTexture> Frames;
    UPROPERTY(Transient) FSlateBrush Video;
    UPROPERTY(Transient) FSlateBrush Poster;
    UPROPERTY(Transient) FSlateBrush Logo;
    UPROPERTY(Transient) FSlateBrush Prompt;
    double StartTime=0.;
};
