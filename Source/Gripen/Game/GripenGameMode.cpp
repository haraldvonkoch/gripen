#include "Game/GripenGameMode.h"
#include "Flight/GripenAircraft.h"
#include "UI/GripenHUD.h"
#include "Kismet/GameplayStatics.h"

AGripenGameMode::AGripenGameMode()
{
	DefaultPawnClass = AGripenAircraft::StaticClass();
	HUDClass = AGripenHUD::StaticClass();
}

void AGripenGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	const FString Base = UGameplayStatics::ParseOption(Options, TEXT("base"));
	if (!Base.IsEmpty())
	{
		StartBaseOverride = FName(*Base.ToLower());
	}
}

void AGripenGameMode::RestartPlayer(AController* NewPlayer)
{
	// The aircraft places itself on the runway, so a PlayerStart is optional.
	if (FindPlayerStart(NewPlayer) != nullptr)
	{
		Super::RestartPlayer(NewPlayer);
	}
	else
	{
		RestartPlayerAtTransform(NewPlayer, FTransform(FVector(0.0, 0.0, 1000.0)));
	}
}
