#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "FootballHUD.generated.h"

class AFootballMatch;
class UFont;

// Broadcast-style overlay drawn with the Canvas: score bug, clock, radar, toasts, goal banner,
// the controlled player's name, stamina and kick gauge, plus the menu, pause and stats screens.
UCLASS()
class THROUGHBALL_API AFootballHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	TWeakObjectPtr<AFootballMatch> Match;
	float S = 1.f; // UI scale: 1 at 720p
	UFont* Font = nullptr;

	void Slab(float X, float Y, float W, float H, float A = .88f);
	void Box(float X, float Y, float W, float H, const FLinearColor& C);
	float TextW(const FString& T, float Size);
	void Text(const FString& T, float X, float Y, float Size, const FLinearColor& C, int Align = -1); // Align: -1 left, 0 centre, 1 right; Y = middle

	void DrawScoreBug();
	void DrawToasts();
	void DrawRadar();
	void DrawBanner();
	void DrawControlled();
	void DrawMenu();
	void DrawStats(const FString& Title, const FString& Prompt);
	void DrawCentreCard(const FString& Eyebrow, const FString& Big, const FString& Small);
};
