#include "UI/GripenHUD.h"
#include "Flight/GripenAircraft.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"

namespace
{
	constexpr double DegToRad = 3.14159265358979323846 / 180.0;

	FString CrashText(EGripenCrashReason R)
	{
		switch (R)
		{
		case EGripenCrashReason::GearUp:      return TEXT("Landade utan landst\u00E4ll");
		case EGripenCrashReason::HardLanding: return TEXT("F\u00F6r h\u00E5rd landning");
		case EGripenCrashReason::TailStrike:  return TEXT("Stj\u00E4rten slog i marken");
		default:                              return TEXT("Havererade i terr\u00E4ngen");
		}
	}
}

void AGripenHUD::Text(const FString& S, float X, float Y, float Size, bool bCentre, const FLinearColor* Color)
{
	UFont* Font = GEngine->GetMediumFont();
	const float Scale = Size * UiScale;
	if (bCentre)
	{
		float W = 0.0f, H = 0.0f;
		GetTextSize(S, W, H, Font, Scale);
		X -= W * 0.5f;
	}
	DrawText(S, Color ? *Color : HudColor, X, Y, Font, Scale);
}

void AGripenHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas || !PlayerOwner)
	{
		return;
	}
	const AGripenAircraft* A = Cast<AGripenAircraft>(PlayerOwner->GetPawn());
	if (!A)
	{
		return;
	}

	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const float Cx = W * 0.5f, Cy = H * 0.5f;
	UiScale = FMath::Max(0.75f, H / 1080.0f) * 1.4f;

	DrawMessages(*A, Cx, Cy);
	if (!A->IsHudVisible() || A->IsWaitingForTerrain() || A->GetModel().State.bCrashed)
	{
		return;
	}

	const FGripenFlightState& S = A->GetModel().State;
	const float Line = 26.0f * UiScale;

	// Pitch ladder and boresight
	DrawPitchLadder(*A, Cx, Cy);
	DrawLine(Cx - 18 * UiScale, Cy, Cx - 6 * UiScale, Cy, HudColor, 2.0f);
	DrawLine(Cx + 6 * UiScale, Cy, Cx + 18 * UiScale, Cy, HudColor, 2.0f);
	DrawLine(Cx, Cy - 6 * UiScale, Cx, Cy - 14 * UiScale, HudColor, 2.0f);

	// Left: speed block
	const float Lx = Cx - W * 0.28f;
	const float Ty = Cy - 2.0f * Line;
	Text(FString::Printf(TEXT("%d km/h"), FMath::RoundToInt(S.Vel.Size() * 3.6)), Lx, Ty, 1.4f);
	Text(FString::Printf(TEXT("M %.2f"), S.Mach), Lx, Ty + 1.5f * Line);
	Text(FString::Printf(TEXT("G %.1f"), S.Nz), Lx, Ty + 2.5f * Line);
	Text(FString::Printf(TEXT("AOA %d\u00B0"), FMath::RoundToInt(S.Alpha / DegToRad)), Lx, Ty + 3.5f * Line);

	// Right: altitude block
	const float Rx = Cx + W * 0.20f;
	Text(FString::Printf(TEXT("%d m"), FMath::RoundToInt(A->GetAltitude())), Rx, Ty, 1.4f);
	Text(FString::Printf(TEXT("VS %+d m/s"), FMath::RoundToInt(S.Vel.Z)), Rx, Ty + 1.5f * Line);
	const double Agl = A->GetHeightAboveGround();
	if (Agl < 1500.0)
	{
		Text(FString::Printf(TEXT("H %d m"), FMath::RoundToInt(FMath::Max(0.0, Agl))), Rx, Ty + 2.5f * Line);
	}

	// Top: heading
	Text(FString::Printf(TEXT("%03d\u00B0"), FMath::RoundToInt(A->GetHeadingDeg()) % 360), Cx, H * 0.08f, 1.3f, true);

	// Bottom left: engine, fuel, gear, brakes
	const float By = H * 0.78f;
	FString Thr = FString::Printf(TEXT("P\u00C5DRAG %d %%"), FMath::RoundToInt(S.Throttle * 100.0));
	if (S.AbFrac > 0.0)
	{
		Thr += TEXT("  EBK");
	}
	Text(Thr, Lx, By);
	Text(FString::Printf(TEXT("BR\u00C4NSLE %d kg"), FMath::RoundToInt(S.Fuel)), Lx, By + Line);
	const TCHAR* GearTxt = S.Gear > 0.95 ? TEXT("HJUL NERE") : (S.Gear < 0.05 ? TEXT("HJUL UPPE") : TEXT("HJUL ..."));
	Text(GearTxt, Lx, By + 2.0f * Line);
	if (S.Brake > 0.5)
	{
		Text(TEXT("LUFTBROMS"), Lx, By + 3.0f * Line);
	}
	if (A->IsPitchInverted())
	{
		Text(TEXT("INVERTERAD TIPP"), Rx, By);
	}

	// Warnings
	const bool bBlink = FMath::Fmod(GetWorld()->GetTimeSeconds(), 0.8) < 0.5;
	if (S.bStallWarning && bBlink)
	{
		Text(TEXT("STALLVARNING"), Cx, Cy + 4.0f * Line, 1.3f, true, &WarningColor);
	}
	else if (!S.bLanded && Agl < 300.0 && S.Vel.Z < -25.0 && bBlink)
	{
		Text(TEXT("DRA UPP"), Cx, Cy + 4.0f * Line, 1.3f, true, &WarningColor);
	}
	if (S.Fuel <= 0.0)
	{
		Text(TEXT("BR\u00C4NSLET SLUT"), Cx, Cy + 5.2f * Line, 1.1f, true, &WarningColor);
	}
}

void AGripenHUD::DrawPitchLadder(const AGripenAircraft& A, float Cx, float Cy)
{
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	float HFov = 75.0f;
	if (PlayerOwner->PlayerCameraManager)
	{
		HFov = PlayerOwner->PlayerCameraManager->GetFOVAngle();
	}
	const double VFov = 2.0 * FMath::Atan(FMath::Tan(HFov * 0.5 * DegToRad) * H / W);
	const double PxPerDeg = H / (VFov / DegToRad);

	const double Pitch = A.GetPitchDeg();
	const double Bank = A.GetBankDeg() * DegToRad;
	const double Cb = FMath::Cos(Bank), Sb = FMath::Sin(Bank);
	auto ToScreen = [&](double X, double Y, float& OutX, float& OutY)
	{
		// Rotate the ladder with the bank angle (right bank lifts the right side of the horizon)
		OutX = Cx + float(X * Cb + Y * Sb);
		OutY = Cy + float(-X * Sb + Y * Cb);
	};

	const int32 First = FMath::FloorToInt((Pitch - 25.0) / 10.0) * 10;
	for (int32 Deg = First; Deg <= Pitch + 25.0; Deg += 10)
	{
		if (Deg < -90 || Deg > 90)
		{
			continue;
		}
		const double Y = (Pitch - Deg) * PxPerDeg;
		const double Half = (Deg == 0 ? 260.0 : 110.0) * UiScale;
		const double Gap = 40.0 * UiScale;
		float X1, Y1, X2, Y2;
		if (Deg >= 0)
		{
			ToScreen(-Half, Y, X1, Y1); ToScreen(-Gap, Y, X2, Y2); DrawLine(X1, Y1, X2, Y2, HudColor, 1.5f);
			ToScreen(Gap, Y, X1, Y1); ToScreen(Half, Y, X2, Y2); DrawLine(X1, Y1, X2, Y2, HudColor, 1.5f);
		}
		else
		{
			// Negative pitch lines are dashed
			for (int32 Side = -1; Side <= 1; Side += 2)
			{
				for (double D = Gap; D < Half; D += 24.0 * UiScale)
				{
					ToScreen(Side * D, Y, X1, Y1);
					ToScreen(Side * FMath::Min(D + 12.0 * UiScale, Half), Y, X2, Y2);
					DrawLine(X1, Y1, X2, Y2, HudColor, 1.5f);
				}
			}
		}
		if (Deg != 0)
		{
			ToScreen(Half + 30.0 * UiScale, Y - 10.0 * UiScale, X1, Y1);
			Text(FString::Printf(TEXT("%d"), FMath::Abs(Deg)), X1, Y1, 0.8f, true);
		}
	}
}

void AGripenHUD::DrawMessages(const AGripenAircraft& A, float Cx, float Cy)
{
	const FLinearColor White = FLinearColor::White;
	if (A.IsWaitingForTerrain())
	{
		Text(FString::Printf(TEXT("Laddar terr\u00E4ng vid %s ..."), *A.GetStartBaseName()), Cx, Cy, 1.2f, true, &White);
		return;
	}
	if (A.GetModel().State.bCrashed)
	{
		Text(TEXT("HAVERI"), Cx, Cy - 40.0f * UiScale, 2.0f, true, &WarningColor);
		Text(CrashText(A.GetModel().CrashReason), Cx, Cy + 20.0f * UiScale, 1.1f, true, &White);
		Text(TEXT("Tryck Enter f\u00F6r att starta om"), Cx, Cy + 55.0f * UiScale, 1.0f, true, &White);
		return;
	}
	if (A.IsSimPaused())
	{
		Text(TEXT("PAUS"), Cx, Cy - 40.0f * UiScale, 2.0f, true, &White);
		Text(TEXT("P forts\u00E4tter \u00B7 Enter startar om p\u00E5 banan"), Cx, Cy + 20.0f * UiScale, 1.0f, true, &White);
	}
	else if (A.GetModel().State.bLanded && A.GetModel().State.Vel.Size() < 1.0 && A.GetModel().State.Throttle < 0.05)
	{
		Text(TEXT("R ger gas \u00B7 Shift+R full EBK \u00B7 dra S vid 300 km/h \u00B7 G f\u00E4ller in hjulen"), Cx, Canvas->ClipY * 0.9f, 0.9f, true, &White);
	}
}
