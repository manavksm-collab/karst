#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "FootieHUD.generated.h"

class AFootieMatch;

// Canvas HUD in a TV-broadcast style: an animated scorebug (crests, kit-colour bars, a score that pops and
// flashes on goals, the clock with a sliding added-time tab, live possession strip), goal stings with the
// scorer and confetti, kinetic banners for match events, the controlled player and power bar, a radar,
// and animated half-time / full-time stats.
UCLASS()
class FOOTIEGAME_API AFootieHUD : public AHUD
{
	GENERATED_BODY()
public:
	void DrawHUD() override;
private:
	UPROPERTY() AFootieMatch* Match = nullptr;
	// animation state
	float Now = 0.f, LastDraw = -1.f;
	int32 PrevScore[2] = { 0, 0 }; float ScoreAt[2] = { -100.f, -100.f };
	float BugIn = 0.f, PossShown = 0.5f, AddedIn = 0.f;
	FString PrevBanner; float BannerAt = -100.f;
	int32 PrevState = -1; float StateAt = 0.f;
	struct FConfetti { FVector2D P, V; float Rot, Spin, Life; FLinearColor C; };
	TArray<FConfetti> Confetti;

	void Text(const FString& S, float X, float Y, const FLinearColor& C, float Scale = 1.f, bool bCenter = false);
	void Scorebug(float U, float Dt);
	void Banner(float U);
	void GoalSting(float U);
	void Stats(float CX, float Y);
	void Menu();
	void Options(const TArray<FString>& Items, int32 Selected, float CX, float Y);
	void Controls(float CX, float Y, float U, float MaxBottom = 0.f);
	float MenuBottomY = 0.f;
	void StepConfetti(float Dt, float U);
};
