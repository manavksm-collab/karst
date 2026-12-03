#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "FootieHUD.generated.h"

class AFootieMatch;

// Canvas HUD: scorebug + clock, banner, controlled player, power bar, radar, stats screens.
UCLASS()
class FOOTIEGAME_API AFootieHUD : public AHUD
{
	GENERATED_BODY()
public:
	void DrawHUD() override;
private:
	UPROPERTY() AFootieMatch* Match = nullptr;
	void Text(const FString& S, float X, float Y, const FLinearColor& C, float Scale = 1.f, bool bCenter = false);
	void Stats(float CX, float Y);
	void Menu();
	void Options(const TArray<FString>& Items, int32 Selected, float CX, float Y);
	void Controls(float CX, float Y, float U);
};
