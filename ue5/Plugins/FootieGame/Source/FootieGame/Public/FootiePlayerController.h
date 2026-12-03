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
	int32 PauseRow = 0;   // Resume, Restart match, Quit to menu
	static constexpr int32 NumPauseRows = 3;
protected:
	void BeginPlay() override;
private:
	UPROPERTY() AFootieMatch* Match = nullptr;
	float ShootHold = 0.f, LobHold = 0.f, PassHold = 0.f;
	bool bShootHeld = false, bLobHeld = false, bPassHeld = false, bSkipLobRelease = false;
	bool Down(std::initializer_list<FKey> Keys) const;
	bool Pressed(std::initializer_list<FKey> Keys) const;
	FFootieMenuInput ReadMenu(float Dt);
	void SetPaused(bool bOn);
	float NavCool = 0.f;
	double LastSprintTap = -10.0; bool bStickFlickArmed = true;
};
