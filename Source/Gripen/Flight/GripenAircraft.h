#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "Flight/GripenFlightModel.h"
#include "GripenAircraft.generated.h"

class UCameraComponent;
class USpringArmComponent;
class UStaticMeshComponent;
class UInputAction;
class UInputMappingContext;
class ACesiumGeoreference;
struct FInputActionValue;

/**
 * The player's Gripen. Runs the ported flight model, places itself on the start runway
 * using Cesium coordinates, and handles keyboard / gamepad input with the old game's keys.
 *
 * To use a real 3D model: make a Blueprint child of this class, pick the mesh in
 * "Aircraft Mesh", and set that Blueprint as Default Pawn Class in the game mode.
 * The grey placeholder shapes hide themselves when a mesh is set.
 */
UCLASS()
class GRIPEN_API AGripenAircraft : public APawn
{
	GENERATED_BODY()

public:
	AGripenAircraft();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	// --- Settings ---------------------------------------------------------------

	/** Base to start from (id from GripenBases.cpp). "escf" is Malmen. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gripen|Start")
	FName StartBaseId = TEXT("escf");

	/** Start in the air at 1500 m instead of on the runway. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gripen|Start")
	bool bStartInAir = false;

	/** Wider touchdown limits ("Landningshj\u00E4lp: Normal" in the old game). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gripen|Flight")
	bool bLandingAssist = true;

	/** Stick sensitivity (old setting "Spakk\u00E4nslighet"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gripen|Flight", meta = (ClampMin = "0.3", ClampMax = "1.5"))
	float StickSensitivity = 1.0f;

	/** Physics substeps per frame. The old game used 4. */
	UPROPERTY(EditAnywhere, Category = "Gripen|Flight", meta = (ClampMin = "1", ClampMax = "16"))
	int32 SubSteps = 4;

	// --- Components -------------------------------------------------------------

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gripen")
	TObjectPtr<USceneComponent> Root;

	/** Set this to a real Gripen model (from Fab) in a Blueprint child. X forward, origin on the centreline. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gripen")
	TObjectPtr<UStaticMeshComponent> AircraftMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gripen")
	TObjectPtr<USpringArmComponent> ChaseArm;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gripen")
	TObjectPtr<UCameraComponent> ChaseCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gripen")
	TObjectPtr<UCameraComponent> CockpitCamera;

	// --- Read by the HUD --------------------------------------------------------

	const FGripenFlightModel& GetModel() const { return Model; }
	double GetHeadingDeg() const;
	double GetPitchDeg() const;
	double GetBankDeg() const;
	double GetAltitude() const { return AltitudeMSL; }
	double GetHeightAboveGround() const;
	bool IsWaitingForTerrain() const { return bWaitingForTerrain; }
	bool IsSimPaused() const { return bSimPaused; }
	bool IsHudVisible() const { return bShowHud; }
	bool IsCockpitView() const { return bCockpitView; }
	bool IsPitchInverted() const { return bInvertPitch; }
	FString GetStartBaseName() const;

	/** Puts the aircraft back at the start of the runway (Enter after a crash). */
	UFUNCTION(BlueprintCallable, Category = "Gripen")
	void RestartAtBase();

private:
	FGripenFlightModel Model;

	// Placeholder model built from engine basic shapes
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> PlaceholderParts;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> GearParts;

	// World reference
	TWeakObjectPtr<ACesiumGeoreference> Georeference;
	FVector NorthDir = FVector(1, 0, 0);
	FVector EastDir = FVector(0, 1, 0);
	FVector RunwayStartCm = FVector::ZeroVector;  // Unreal units, before terrain height is known
	FVector RunwayDir = FVector(1, 0, 0);
	FVector StartGroundCm = FVector::ZeroVector;
	bool bHaveStartGround = false;

	bool bWaitingForTerrain = true;
	float TerrainWaitTime = 0.0f;
	double GroundZ = -1.0e9;  // metres
	bool bHaveGround = false;
	double AltitudeMSL = 0.0;

	// Input
	double RawPitch = 0.0, RawRoll = 0.0, RawYaw = 0.0, RawThrottle = 0.0;
	FGripenStickInput Stick;
	bool bShowHud = true;
	bool bCockpitView = false;
	bool bInvertPitch = false;
	bool bSimPaused = false;

	UPROPERTY()
	TObjectPtr<UInputMappingContext> InputContext;
	UPROPERTY()
	TObjectPtr<UInputAction> IA_Pitch;
	UPROPERTY()
	TObjectPtr<UInputAction> IA_Roll;
	UPROPERTY()
	TObjectPtr<UInputAction> IA_Yaw;
	UPROPERTY()
	TObjectPtr<UInputAction> IA_Throttle;
	UPROPERTY()
	TObjectPtr<UInputAction> IA_ThrottleWheel;
	UPROPERTY()
	TObjectPtr<UInputAction> IA_Gear;
	UPROPERTY()
	TObjectPtr<UInputAction> IA_Brake;
	UPROPERTY()
	TObjectPtr<UInputAction> IA_Camera;
	UPROPERTY()
	TObjectPtr<UInputAction> IA_Hud;
	UPROPERTY()
	TObjectPtr<UInputAction> IA_Invert;
	UPROPERTY()
	TObjectPtr<UInputAction> IA_Pause;
	UPROPERTY()
	TObjectPtr<UInputAction> IA_Restart;

	void BuildPlaceholder();
	void BuildInput();
	void SetupStart();
	bool TraceGround(const FVector& AtCm, FVector& OutHitCm, double UpMetres) const;
	void PlaceOnGroundOrAir(const FVector& GroundCm, bool bGroundValid);
	void ApplyStateToActor();
	void UpdateGearVisuals();
	bool IsShiftDown() const;

	void OnPitch(const FInputActionValue& Value);
	void OnRoll(const FInputActionValue& Value);
	void OnYaw(const FInputActionValue& Value);
	void OnThrottle(const FInputActionValue& Value);
	void OnThrottleWheel(const FInputActionValue& Value);
	void OnGear(const FInputActionValue& Value);
	void OnBrake(const FInputActionValue& Value);
	void OnCamera(const FInputActionValue& Value);
	void OnHud(const FInputActionValue& Value);
	void OnInvert(const FInputActionValue& Value);
	void OnPause(const FInputActionValue& Value);
	void OnRestart(const FInputActionValue& Value);
};
