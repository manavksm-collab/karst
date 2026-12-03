#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FootieGameMode.generated.h"

// Set this as the level's GameMode Override. Uses the Footie controller + HUD, no default
// pawn, and spawns an AFootieMatch at the first PlayerStart (or the origin) if the level has none.
UCLASS()
class FOOTIEGAME_API AFootieGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AFootieGameMode();
	void BeginPlay() override;
};
