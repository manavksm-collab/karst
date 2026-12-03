#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FootballGameMode.generated.h"

class AFootballMatch;

// Spawns the match. No pawn: the player drives whichever footballer the match hands them.
UCLASS()
class THROUGHBALL_API AFootballGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AFootballGameMode();
	virtual void StartPlay() override;

	// Point this at a Blueprint subclass of AFootballMatch to add sounds or tweak settings.
	UPROPERTY(EditAnywhere, Category = "Through Ball") TSubclassOf<AFootballMatch> MatchClass;
};
