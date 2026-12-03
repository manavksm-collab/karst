#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "FootballPlayerController.generated.h"

class AFootballMatch;

// Reads keyboard and gamepad every frame and hands the match a TB::Input.
//   Move WASD / arrows / left stick      Sprint Shift / RB
//   Pass J / A        Shoot K / X         Through ball L / Y     Lob (defending: slide) I / B
//   Switch Space or Q / LB                Shield E / RT or LT    Pause P or Esc / Start
//   Camera C / View   Menu: Enter / A to kick off, Left-Right difficulty, Up-Down match length
UCLASS()
class THROUGHBALL_API AFootballPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AFootballPlayerController();
	virtual void BeginPlay() override;
	virtual void PlayerTick(float DeltaTime) override;

private:
	TWeakObjectPtr<AFootballMatch> Match;
	bool Down(const FKey& K) const { return IsInputKeyDown(K); }
	bool Tap(const FKey& K) const { return WasInputKeyJustPressed(K); }
};
