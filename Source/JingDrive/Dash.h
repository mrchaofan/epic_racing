#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "Dash.generated.h"

// A single hit-test-invisible overlay. State remains on the driver and game session.
UCLASS()
class UJDDash : public UUserWidget
{
    GENERATED_BODY()
private:
    UPROPERTY(Transient) FSlateBrush WreckedCard;
    UPROPERTY(Transient) FSlateBrush BustedCard;
protected:
    void NativeConstruct() override;
    int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry,
        const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
        int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
};
