#pragma once
#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "FootieTypes.h"
#include "FootiePlayerController.generated.h"

class AFootieMatch;

// Reads keyboard / gamepad directly (no Input Action assets needed) and feeds the match.
UCLASS()
class FOOTIEGAME_API AFootiePlayerController : public APlayerController
{
	GENERATED_BODY()
public:
	AFootiePlayerController();
	void PlayerTick(float Dt) override;
	AFootieMatch* GetMatch();
	bool bPaused = false;
protected:
	void BeginPlay() override;
private:
	UPROPERTY() AFootieMatch* Match = nullptr;
	float ShootHold = 0.f, LobHold = 0.f;
	bool bShootHeld = false, bLobHeld = false;
	bool Down(std::initializer_list<FKey> Keys) const;
	bool Pressed(std::initializer_list<FKey> Keys) const;
};
