#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "GripenHUD.generated.h"

class AGripenAircraft;

/**
 * Green head-up display drawn with the canvas, in Swedish like the old game:
 * speed (km/h), Mach, G and angle of attack on the left; altitude and climb rate on
 * the right; heading on top; pitch ladder in the middle; throttle, fuel, gear and
 * airbrake at the bottom. Also shows the crash, pause and terrain-loading messages.
 */
UCLASS()
class GRIPEN_API AGripenHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gripen|HUD")
	FLinearColor HudColor = FLinearColor(FColor(125, 255, 168));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gripen|HUD")
	FLinearColor WarningColor = FLinearColor(FColor(255, 90, 70));

private:
	float UiScale = 1.0f;

	void Text(const FString& S, float X, float Y, float Size = 1.0f, bool bCentre = false, const FLinearColor* Color = nullptr);
	void DrawPitchLadder(const AGripenAircraft& A, float Cx, float Cy);
	void DrawMessages(const AGripenAircraft& A, float Cx, float Cy);
};
