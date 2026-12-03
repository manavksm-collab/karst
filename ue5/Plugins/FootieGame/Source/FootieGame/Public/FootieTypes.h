#pragma once
#include "CoreMinimal.h"
#include "FootieTypes.generated.h"

// All match logic runs in "pitch space": meters, X along the pitch (goal to goal),
// Y across it, Z up, origin at the centre spot. AFootieMatch converts to world space.
namespace Footie
{
	constexpr float HalfL = 52.5f, HalfW = 34.f;
	constexpr float GoalHalfW = 3.66f, GoalH = 2.44f, GoalDepth = 2.0f, PostR = 0.06f;
	constexpr float BoxDepth = 16.5f, BoxHalfW = 20.16f, PenSpot = 11.f;
	constexpr float BallR = 0.11f;
	constexpr float Gravity = 9.81f, Drag = 0.0135f, Magnus = 0.0034f, Roll = 0.95f, Restitution = 0.56f;
}

UENUM(BlueprintType)
enum class EFootieRole : uint8 { GK, CB, FB, DM, CM, WM, AM, W, ST };

USTRUCT(BlueprintType)
struct FFootiePlayerData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Name = TEXT("Player");
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Number = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) EFootieRole Role = EFootieRole::CM;
	// formation anchor: X 0 = own goal line .. 1 = opponent's, Y -1 left .. +1 right (team's view)
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector2D Anchor = FVector2D(0.4f, 0.f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Pace = 75;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Shooting = 70;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Passing = 72;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Dribbling = 72;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Defending = 65;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Keeping = 20;
};

USTRUCT(BlueprintType)
struct FFootieTeamDef
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Name = TEXT("Home");
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Short = TEXT("HOM");
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FLinearColor Shirt = FLinearColor(0.6f, 0.02f, 0.03f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FLinearColor Shorts = FLinearColor(0.9f, 0.9f, 0.9f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FFootiePlayerData> Players;
};

USTRUCT()
struct FFootieInput
{
	GENERATED_BODY()
	FVector2D Move = FVector2D::ZeroVector;   // pitch-space direction, length 0..1
	bool bSprint = false, bFinesse = false, bJockey = false, bPressCall = false;
	bool bPassPressed = false, bThroughPressed = false, bSwitchPressed = false, bShootPressed = false;
	bool bShootReleased = false, bLobReleased = false;
	float ShootPower = 0.f, LobPower = 0.f, Charging = 0.f;
};
