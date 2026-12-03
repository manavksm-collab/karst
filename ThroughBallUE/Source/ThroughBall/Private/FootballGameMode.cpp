#include "FootballGameMode.h"

#include "Engine/World.h"
#include "FootballHUD.h"
#include "FootballMatch.h"
#include "FootballPlayerController.h"

AFootballGameMode::AFootballGameMode()
{
	PlayerControllerClass = AFootballPlayerController::StaticClass();
	HUDClass = AFootballHUD::StaticClass();
	DefaultPawnClass = nullptr;
	MatchClass = AFootballMatch::StaticClass();
}

void AFootballGameMode::StartPlay()
{
	Super::StartPlay();
	GetWorld()->SpawnActor<AFootballMatch>(MatchClass ? MatchClass.Get() : AFootballMatch::StaticClass());
}
