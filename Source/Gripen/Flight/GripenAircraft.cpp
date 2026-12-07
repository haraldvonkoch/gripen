#include "Flight/GripenAircraft.h"
#include "Gripen.h"
#include "Game/GripenBases.h"
#include "Game/GripenGameMode.h"

#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

#include "CesiumGeoreference.h"

namespace
{
	constexpr double CmPerM = 100.0;
	constexpr double RadToDeg = 180.0 / 3.14159265358979323846;
	constexpr double DegToRad = 3.14159265358979323846 / 180.0;

	/** Seconds to wait for Cesium terrain under the runway before starting in the air instead. */
	constexpr float TerrainTimeout = 20.0f;
}

AGripenAircraft::AGripenAircraft()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	AutoPossessPlayer = EAutoReceiveInput::Player0;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	AircraftMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AircraftMesh"));
	AircraftMesh->SetupAttachment(Root);
	AircraftMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	BuildPlaceholder();

	ChaseArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("ChaseArm"));
	ChaseArm->SetupAttachment(Root);
	ChaseArm->TargetArmLength = 2200.0f;
	ChaseArm->SocketOffset = FVector(0.0, 0.0, 350.0);
	ChaseArm->bDoCollisionTest = false;
	ChaseArm->bUsePawnControlRotation = false;
	ChaseArm->bEnableCameraLag = true;
	ChaseArm->CameraLagSpeed = 12.0f;
	ChaseArm->bEnableCameraRotationLag = true;
	ChaseArm->CameraRotationLagSpeed = 8.0f;

	ChaseCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ChaseCamera"));
	ChaseCamera->SetupAttachment(ChaseArm, USpringArmComponent::SocketName);
	ChaseCamera->SetFieldOfView(75.0f);

	CockpitCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("CockpitCamera"));
	CockpitCamera->SetupAttachment(Root);
	CockpitCamera->SetRelativeLocation(FVector(400.0, 0.0, 95.0));
	CockpitCamera->SetFieldOfView(80.0f);
	CockpitCamera->SetAutoActivate(false);
}

void AGripenAircraft::BuildPlaceholder()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));

	// Basic shapes are 1 m across. Sizes below are in metres, roughly a Gripen (15 m long, 8.6 m span).
	struct FPart { const TCHAR* Name; UStaticMesh* Mesh; FVector Pos; FRotator Rot; FVector Size; bool bGear; };
	const FRotator AlongX(-90.0, 0.0, 0.0);  // turns a shape's Z axis to point forward (+X)
	const FPart Parts[] = {
		{ TEXT("PH_Fuselage"), CylinderMesh.Object, FVector(0.0, 0.0, 0.0),    AlongX,    FVector(1.3, 1.3, 11.0), false },
		{ TEXT("PH_Nose"),     ConeMesh.Object,     FVector(7.25, 0.0, 0.0),   AlongX,    FVector(1.3, 1.3, 3.5),  false },
		{ TEXT("PH_Canopy"),   CubeMesh.Object,     FVector(3.4, 0.0, 0.75),   FRotator::ZeroRotator, FVector(2.2, 0.7, 0.45), false },
		{ TEXT("PH_Wing"),     CubeMesh.Object,     FVector(-2.6, 0.0, -0.25), FRotator::ZeroRotator, FVector(4.4, 8.6, 0.15), false },
		{ TEXT("PH_Canards"),  CubeMesh.Object,     FVector(3.0, 0.0, 0.35),   FRotator::ZeroRotator, FVector(1.1, 3.8, 0.08), false },
		{ TEXT("PH_Fin"),      CubeMesh.Object,     FVector(-4.2, 0.0, 1.7),   FRotator::ZeroRotator, FVector(2.6, 0.15, 2.7), false },
		{ TEXT("PH_Nozzle"),   CylinderMesh.Object, FVector(-6.0, 0.0, 0.0),   AlongX,    FVector(0.9, 0.9, 1.0),  false },
		{ TEXT("PH_NoseGear"), CylinderMesh.Object, FVector(4.2, 0.0, -1.35),  FRotator::ZeroRotator, FVector(0.18, 0.18, 1.4), true },
		{ TEXT("PH_GearL"),    CylinderMesh.Object, FVector(-1.6, -1.2, -1.35), FRotator::ZeroRotator, FVector(0.22, 0.22, 1.4), true },
		{ TEXT("PH_GearR"),    CylinderMesh.Object, FVector(-1.6, 1.2, -1.35), FRotator::ZeroRotator, FVector(0.22, 0.22, 1.4), true },
	};

	for (const FPart& P : Parts)
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(P.Name);
		C->SetupAttachment(Root);
		C->SetStaticMesh(P.Mesh);
		C->SetRelativeLocation(P.Pos * CmPerM);
		C->SetRelativeRotation(P.Rot);
		C->SetRelativeScale3D(P.Size);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		PlaceholderParts.Add(C);
		if (P.bGear)
		{
			GearParts.Add(C);
		}
	}
}

// ---------------------------------------------------------------------------------
// Start position
// ---------------------------------------------------------------------------------

void AGripenAircraft::BeginPlay()
{
	Super::BeginPlay();

	// Real model chosen? Hide the placeholder shapes (but keep gear legs until the model has its own).
	if (AircraftMesh->GetStaticMesh() != nullptr)
	{
		for (UStaticMeshComponent* C : PlaceholderParts)
		{
			if (C && !GearParts.Contains(C))
			{
				C->SetVisibility(false);
			}
		}
	}

	if (const AGripenGameMode* GM = GetWorld()->GetAuthGameMode<AGripenGameMode>())
	{
		if (!GM->StartBaseOverride.IsNone())
		{
			StartBaseId = GM->StartBaseOverride;
		}
	}

	SetupStart();
}

FString AGripenAircraft::GetStartBaseName() const
{
	return GripenBases::Find(StartBaseId).Name;
}

void AGripenAircraft::SetupStart()
{
	const FGripenBase& Base = GripenBases::Find(StartBaseId);

	// Use the level's existing georeference. Don't create one: a level without Cesium still works (flat test level).
	for (TActorIterator<ACesiumGeoreference> It(GetWorld()); It; ++It)
	{
		Georeference = *It;
		break;
	}

	if (ACesiumGeoreference* Geo = Georeference.Get())
	{
		// Put the world origin at the start base for best precision near the runway.
		Geo->SetOriginLongitudeLatitudeHeight(FVector(Base.Lon, Base.Lat, 0.0));

		const FVector Centre = Geo->TransformLongitudeLatitudeHeightPositionToUnreal(FVector(Base.Lon, Base.Lat, 0.0));
		const FVector North = Geo->TransformLongitudeLatitudeHeightPositionToUnreal(FVector(Base.Lon, Base.Lat + 0.01, 0.0));
		const FVector East = Geo->TransformLongitudeLatitudeHeightPositionToUnreal(FVector(Base.Lon + 0.01, Base.Lat, 0.0));
		NorthDir = FVector(North.X - Centre.X, North.Y - Centre.Y, 0.0).GetSafeNormal();
		EastDir = FVector(East.X - Centre.X, East.Y - Centre.Y, 0.0).GetSafeNormal();

		const double H = Base.HeadingDeg * DegToRad;
		RunwayDir = (EastDir * FMath::Sin(H) + NorthDir * FMath::Cos(H)).GetSafeNormal();
		// Line up 90 m in from the threshold, like the old game.
		RunwayStartCm = Centre - RunwayDir * ((Base.Length * 0.5 - 90.0) * CmPerM);
		UE_LOG(LogGripen, Log, TEXT("Start at %s (%.4f, %.4f), runway heading %.0f"), Base.Name, Base.Lat, Base.Lon, Base.HeadingDeg);
	}
	else
	{
		// No Cesium in this level: start where the game mode spawned us, facing the spawn direction.
		UE_LOG(LogGripen, Warning, TEXT("No CesiumGeoreference in the level. Using the spawn point and a flat-world fallback."));
		NorthDir = FVector(1, 0, 0);
		EastDir = FVector(0, 1, 0);
		RunwayStartCm = GetActorLocation();
		RunwayDir = FVector(GetActorForwardVector().X, GetActorForwardVector().Y, 0.0).GetSafeNormal();
		if (RunwayDir.IsNearlyZero())
		{
			RunwayDir = FVector(1, 0, 0);
		}
	}

	SetActorLocationAndRotation(RunwayStartCm + FVector(0, 0, 300.0), RunwayDir.Rotation());
	bWaitingForTerrain = true;
	TerrainWaitTime = 0.0f;
	bHaveStartGround = false;
}

bool AGripenAircraft::TraceGround(const FVector& AtCm, FVector& OutHitCm, double UpMetres) const
{
	const FVector Start(AtCm.X, AtCm.Y, AtCm.Z + UpMetres * CmPerM);
	const FVector End(AtCm.X, AtCm.Y, AtCm.Z - 30000.0 * CmPerM);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(GripenGround), true, this);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		OutHitCm = Hit.ImpactPoint;
		return true;
	}
	return false;
}

void AGripenAircraft::PlaceOnGroundOrAir(const FVector& GroundCm, bool bGroundValid)
{
	if (bGroundValid && !bStartInAir)
	{
		Model.ResetOnGround(GroundCm / CmPerM, RunwayDir);
	}
	else
	{
		const FVector Base = bGroundValid ? GroundCm : RunwayStartCm;
		Model.ResetInAir(Base / CmPerM + FVector(0, 0, 1500.0), RunwayDir, 250.0);
	}
	Stick = FGripenStickInput();
	GroundZ = bGroundValid ? GroundCm.Z / CmPerM : -1.0e9;
	bHaveGround = bGroundValid;
	ApplyStateToActor();
}

void AGripenAircraft::RestartAtBase()
{
	if (bHaveStartGround)
	{
		PlaceOnGroundOrAir(StartGroundCm, true);
	}
	else
	{
		SetupStart();
	}
	bSimPaused = false;
}

// ---------------------------------------------------------------------------------
// Simulation
// ---------------------------------------------------------------------------------

void AGripenAircraft::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double Dt = FMath::Min<double>(DeltaSeconds, 0.05);

	if (bWaitingForTerrain)
	{
		// Cesium streams terrain in after the level starts; wait until the runway has collision.
		TerrainWaitTime += DeltaSeconds;
		FVector Hit;
		// Start the ray 3 km up: the runway may be well above the ellipsoid height used for RunwayStartCm.
		if (TraceGround(RunwayStartCm, Hit, 3000.0))
		{
			StartGroundCm = Hit;
			bHaveStartGround = true;
			bWaitingForTerrain = false;
			PlaceOnGroundOrAir(Hit, true);
		}
		else if (TerrainWaitTime > TerrainTimeout)
		{
			UE_LOG(LogGripen, Warning, TEXT("No ground found under the runway after %.0f s. Starting in the air."), TerrainTimeout);
			bWaitingForTerrain = false;
			PlaceOnGroundOrAir(RunwayStartCm, false);
		}
		return;
	}

	if (bSimPaused)
	{
		return;
	}

	// Stick smoothing, same rates as the old game (keyboard 5/s pitch and yaw, 7/s roll).
	const double Sens = StickSensitivity;
	const double TargetPitch = FMath::Clamp(RawPitch * Sens * (bInvertPitch ? -1.0 : 1.0), -1.0, 1.0);
	const double TargetRoll = FMath::Clamp(RawRoll * Sens, -1.0, 1.0);
	const double TargetYaw = FMath::Clamp(RawYaw, -1.0, 1.0);
	Stick.Pitch += (TargetPitch - Stick.Pitch) * FMath::Min(1.0, Dt * 5.0);
	Stick.Roll += (TargetRoll - Stick.Roll) * FMath::Min(1.0, Dt * 7.0);
	Stick.Yaw += (TargetYaw - Stick.Yaw) * FMath::Min(1.0, Dt * 5.0);

	// Throttle: R/F (or triggers) move it 45 % per second.
	if (FMath::Abs(RawThrottle) > 0.01)
	{
		Model.State.Throttle = FMath::Clamp(Model.State.Throttle + RawThrottle * 0.45 * Dt, 0.0, 1.0);
	}

	// Measure the world under the aircraft
	const FVector PosCm = Model.State.Pos * CmPerM;
	FVector HitCm;
	if (TraceGround(PosCm, HitCm, 100.0))
	{
		GroundZ = HitCm.Z / CmPerM;
		bHaveGround = true;
	}

	if (ACesiumGeoreference* Geo = Georeference.Get())
	{
		AltitudeMSL = Geo->TransformUnrealPositionToLongitudeLatitudeHeight(PosCm).Z;
	}
	else
	{
		AltitudeMSL = Model.State.Pos.Z - (bHaveStartGround ? StartGroundCm.Z / CmPerM : 0.0);
	}

	FGripenEnvironment Env;
	Env.GroundZ = bHaveGround ? GroundZ : -1.0e9;
	Env.AltitudeMSL = AltitudeMSL;
	Env.bLandingAssist = bLandingAssist;

	if (!Model.State.bCrashed)
	{
		const int32 N = FMath::Max(1, SubSteps);
		const double H = Dt / N;
		for (int32 i = 0; i < N && !Model.State.bCrashed; ++i)
		{
			Model.Step(H, Stick, Env);
		}
		Model.AnimateSystems(Dt);
		ApplyStateToActor();
	}
}

void AGripenAircraft::ApplyStateToActor()
{
	const FGripenFlightState& S = Model.State;
	const FQuat Q = FRotationMatrix::MakeFromXZ(S.Fwd, S.Up).ToQuat();
	SetActorLocationAndRotation(S.Pos * CmPerM, Q);
	UpdateGearVisuals();
	SetActorHiddenInGame(S.bCrashed);
}

void AGripenAircraft::UpdateGearVisuals()
{
	const bool bDown = Model.State.Gear > 0.5;
	for (UStaticMeshComponent* C : GearParts)
	{
		if (C)
		{
			C->SetVisibility(bDown);
		}
	}
}

double AGripenAircraft::GetHeadingDeg() const
{
	const FVector& F = Model.State.Fwd;
	double Deg = FMath::Atan2(FVector::DotProduct(F, EastDir), FVector::DotProduct(F, NorthDir)) * RadToDeg;
	return Deg < 0.0 ? Deg + 360.0 : Deg;
}

double AGripenAircraft::GetPitchDeg() const
{
	return FMath::Asin(FMath::Clamp(Model.State.Fwd.Z, -1.0, 1.0)) * RadToDeg;
}

double AGripenAircraft::GetBankDeg() const
{
	// Positive = right wing down
	return FMath::Atan2(-Model.State.Right.Z, Model.State.Up.Z) * RadToDeg;
}

double AGripenAircraft::GetHeightAboveGround() const
{
	return bHaveGround ? Model.State.Pos.Z - GroundZ - Model.Params.GearHeight : AltitudeMSL;
}

// ---------------------------------------------------------------------------------
// Input. Actions are created in code so the project needs no input assets.
// Keys follow the old game: S/W pull/push, A/D roll, Q/E rudder, R/F throttle,
// G gear, B airbrake, C camera, H HUD, I invert, P pause, Enter restart.
// ---------------------------------------------------------------------------------

namespace
{
	UInputAction* MakeAction(UObject* Outer, const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* A = NewObject<UInputAction>(Outer, Name);
		A->ValueType = Type;
		return A;
	}

	void Map(UInputMappingContext* Ctx, UInputAction* A, const FKey& Key, bool bNegate = false, bool bDeadZone = false)
	{
		FEnhancedActionKeyMapping& M = Ctx->MapKey(A, Key);
		if (bDeadZone)
		{
			UInputModifierDeadZone* DZ = NewObject<UInputModifierDeadZone>(Ctx);
			DZ->LowerThreshold = 0.12f;
			M.Modifiers.Add(DZ);
		}
		if (bNegate)
		{
			M.Modifiers.Add(NewObject<UInputModifierNegate>(Ctx));
		}
	}
}

void AGripenAircraft::BuildInput()
{
	if (InputContext)
	{
		return;
	}
	InputContext = NewObject<UInputMappingContext>(this, TEXT("GripenControls"));

	IA_Pitch = MakeAction(this, TEXT("IA_Pitch"), EInputActionValueType::Axis1D);
	IA_Roll = MakeAction(this, TEXT("IA_Roll"), EInputActionValueType::Axis1D);
	IA_Yaw = MakeAction(this, TEXT("IA_Yaw"), EInputActionValueType::Axis1D);
	IA_Throttle = MakeAction(this, TEXT("IA_Throttle"), EInputActionValueType::Axis1D);
	IA_ThrottleWheel = MakeAction(this, TEXT("IA_ThrottleWheel"), EInputActionValueType::Axis1D);
	IA_Gear = MakeAction(this, TEXT("IA_Gear"), EInputActionValueType::Boolean);
	IA_Brake = MakeAction(this, TEXT("IA_Brake"), EInputActionValueType::Boolean);
	IA_Camera = MakeAction(this, TEXT("IA_Camera"), EInputActionValueType::Boolean);
	IA_Hud = MakeAction(this, TEXT("IA_Hud"), EInputActionValueType::Boolean);
	IA_Invert = MakeAction(this, TEXT("IA_Invert"), EInputActionValueType::Boolean);
	IA_Pause = MakeAction(this, TEXT("IA_Pause"), EInputActionValueType::Boolean);
	IA_Restart = MakeAction(this, TEXT("IA_Restart"), EInputActionValueType::Boolean);

	UInputMappingContext* C = InputContext;
	// Pitch: + is pull (nose up). S and arrow down pull, W and arrow up push. Stick forward pushes.
	Map(C, IA_Pitch, EKeys::S);
	Map(C, IA_Pitch, EKeys::Down);
	Map(C, IA_Pitch, EKeys::W, true);
	Map(C, IA_Pitch, EKeys::Up, true);
	Map(C, IA_Pitch, EKeys::Gamepad_LeftY, true, true);
	// Roll: + is right
	Map(C, IA_Roll, EKeys::D);
	Map(C, IA_Roll, EKeys::Right);
	Map(C, IA_Roll, EKeys::A, true);
	Map(C, IA_Roll, EKeys::Left, true);
	Map(C, IA_Roll, EKeys::Gamepad_LeftX, false, true);
	// Rudder: + is right
	Map(C, IA_Yaw, EKeys::E);
	Map(C, IA_Yaw, EKeys::Q, true);
	Map(C, IA_Yaw, EKeys::Gamepad_RightX, false, true);
	// Throttle rate
	Map(C, IA_Throttle, EKeys::R);
	Map(C, IA_Throttle, EKeys::F, true);
	Map(C, IA_Throttle, EKeys::Gamepad_RightTriggerAxis, false, true);
	Map(C, IA_Throttle, EKeys::Gamepad_LeftTriggerAxis, true, true);
	Map(C, IA_ThrottleWheel, EKeys::MouseWheelAxis);
	// Buttons
	Map(C, IA_Gear, EKeys::G);
	Map(C, IA_Gear, EKeys::Gamepad_FaceButton_Bottom);
	Map(C, IA_Brake, EKeys::B);
	Map(C, IA_Brake, EKeys::Gamepad_FaceButton_Right);
	Map(C, IA_Camera, EKeys::C);
	Map(C, IA_Camera, EKeys::Gamepad_FaceButton_Top);
	Map(C, IA_Hud, EKeys::H);
	Map(C, IA_Invert, EKeys::I);
	Map(C, IA_Pause, EKeys::P);
	Map(C, IA_Pause, EKeys::Gamepad_Special_Right);
	Map(C, IA_Restart, EKeys::Enter);
	Map(C, IA_Restart, EKeys::Gamepad_Special_Left);
}

void AGripenAircraft::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	BuildInput();

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (ULocalPlayer* LP = PC->GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Sub = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				Sub->AddMappingContext(InputContext, 0);
			}
		}
	}

	UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EIC)
	{
		UE_LOG(LogGripen, Error, TEXT("Enhanced Input is not the default input component. Check Config/DefaultInput.ini."));
		return;
	}

	// Axes: Triggered while held, Completed resets to zero.
	EIC->BindAction(IA_Pitch, ETriggerEvent::Triggered, this, &AGripenAircraft::OnPitch);
	EIC->BindAction(IA_Pitch, ETriggerEvent::Completed, this, &AGripenAircraft::OnPitch);
	EIC->BindAction(IA_Roll, ETriggerEvent::Triggered, this, &AGripenAircraft::OnRoll);
	EIC->BindAction(IA_Roll, ETriggerEvent::Completed, this, &AGripenAircraft::OnRoll);
	EIC->BindAction(IA_Yaw, ETriggerEvent::Triggered, this, &AGripenAircraft::OnYaw);
	EIC->BindAction(IA_Yaw, ETriggerEvent::Completed, this, &AGripenAircraft::OnYaw);
	EIC->BindAction(IA_Throttle, ETriggerEvent::Triggered, this, &AGripenAircraft::OnThrottle);
	EIC->BindAction(IA_Throttle, ETriggerEvent::Completed, this, &AGripenAircraft::OnThrottle);
	EIC->BindAction(IA_ThrottleWheel, ETriggerEvent::Triggered, this, &AGripenAircraft::OnThrottleWheel);

	EIC->BindAction(IA_Gear, ETriggerEvent::Started, this, &AGripenAircraft::OnGear);
	EIC->BindAction(IA_Brake, ETriggerEvent::Started, this, &AGripenAircraft::OnBrake);
	EIC->BindAction(IA_Camera, ETriggerEvent::Started, this, &AGripenAircraft::OnCamera);
	EIC->BindAction(IA_Hud, ETriggerEvent::Started, this, &AGripenAircraft::OnHud);
	EIC->BindAction(IA_Invert, ETriggerEvent::Started, this, &AGripenAircraft::OnInvert);
	EIC->BindAction(IA_Pause, ETriggerEvent::Started, this, &AGripenAircraft::OnPause);
	EIC->BindAction(IA_Restart, ETriggerEvent::Started, this, &AGripenAircraft::OnRestart);
}

bool AGripenAircraft::IsShiftDown() const
{
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		return PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
	}
	return false;
}

void AGripenAircraft::OnPitch(const FInputActionValue& Value) { RawPitch = Value.Get<float>(); }
void AGripenAircraft::OnRoll(const FInputActionValue& Value) { RawRoll = Value.Get<float>(); }
void AGripenAircraft::OnYaw(const FInputActionValue& Value) { RawYaw = Value.Get<float>(); }

void AGripenAircraft::OnThrottle(const FInputActionValue& Value)
{
	const float V = Value.Get<float>();
	// Shift+R = full afterburner, Shift+F = 85 % (full dry power), as in the old game.
	if (IsShiftDown() && FMath::Abs(V) > 0.5f)
	{
		Model.State.Throttle = V > 0.0f ? 1.0 : 0.85;
		RawThrottle = 0.0;
		return;
	}
	RawThrottle = V;
}

void AGripenAircraft::OnThrottleWheel(const FInputActionValue& Value)
{
	const float V = Value.Get<float>();
	if (V != 0.0f)
	{
		Model.State.Throttle = FMath::Clamp(Model.State.Throttle + (V > 0.0f ? 0.04 : -0.04), 0.0, 1.0);
	}
}

void AGripenAircraft::OnGear(const FInputActionValue&)
{
	if (!Model.State.bLanded)
	{
		Model.State.GearTarget = Model.State.GearTarget > 0.5 ? 0.0 : 1.0;
	}
}

void AGripenAircraft::OnBrake(const FInputActionValue&)
{
	Model.State.BrakeTarget = Model.State.BrakeTarget > 0.5 ? 0.0 : 1.0;
}

void AGripenAircraft::OnCamera(const FInputActionValue&)
{
	bCockpitView = !bCockpitView;
	CockpitCamera->SetActive(bCockpitView);
	ChaseCamera->SetActive(!bCockpitView);
}

void AGripenAircraft::OnHud(const FInputActionValue&) { bShowHud = !bShowHud; }
void AGripenAircraft::OnInvert(const FInputActionValue&) { bInvertPitch = !bInvertPitch; }
void AGripenAircraft::OnPause(const FInputActionValue&) { bSimPaused = !bSimPaused; }

void AGripenAircraft::OnRestart(const FInputActionValue&)
{
	if (Model.State.bCrashed || bSimPaused)
	{
		RestartAtBase();
	}
}
