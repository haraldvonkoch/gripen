#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GripenGameMode.generated.h"

/**
 * Spawns the Gripen and the HUD. The start base can be picked on the command line or in
 * the "Open Level" URL with ?base=<id>, for example ?base=essv for Visby.
 */
UCLASS()
class GRIPEN_API AGripenGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AGripenGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void RestartPlayer(AController* NewPlayer) override;

	/** Base id from the URL (?base=...), or None to use the aircraft's own setting. */
	UPROPERTY(BlueprintReadOnly, Category = "Gripen")
	FName StartBaseOverride;
};
