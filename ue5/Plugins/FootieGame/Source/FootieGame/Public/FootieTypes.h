#pragma once
#include "CoreMinimal.h"
#include "FootieTypes.generated.h"

// All match logic runs in "pitch space": meters, X along the pitch (goal to goal),
// Y across it, Z up, origin at the centre spot. AFootieMatch converts to world space.
namespace Footie
{
	constexpr float HalfL = 52.5f, HalfW = 34.f;
	constexpr float GoalHalfW = 3.66f, GoalH = 2.44f, GoalDepth = 2.0f, PostR = 0.06f;
	// net profile: a flat roof RoofDepth deep, then the back net slopes to the ground GoalDepth behind the line
	constexpr float RoofDepth = 1.0f;
	inline float NetBackAt(float Z) { return GoalDepth - FMath::Clamp(Z / GoalH, 0.f, 1.f) * (GoalDepth - RoofDepth); }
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
	// change kit, used when the shirts clash
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FLinearColor AwayShirt = FLinearColor(0.02f, 0.02f, 0.02f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FLinearColor AwayShorts = FLinearColor(0.02f, 0.02f, 0.02f);
	// trim / pattern colour and shirt pattern: 0 plain, 1 stripes, 2 hoops, 3 halves, 4 sash
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FLinearColor Alt = FLinearColor(0.9f, 0.9f, 0.9f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FLinearColor AwayAlt = FLinearColor(0.9f, 0.9f, 0.9f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Pattern = 0;
	// catalogue club (picks the crest and shirt sponsor); -1 for a custom team: plain shirt front
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Club = -1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Formation = TEXT("4-3-3");
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Ovr = 80;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FFootiePlayerData> Players;
};

// What a player wears (used to dress character appearances such as MetaHumans).
struct FFootieKit
{
	FLinearColor Shirt = FLinearColor::White, Alt = FLinearColor::White, Shorts = FLinearColor::White;
	FLinearColor Socks = FLinearColor::White, SockStripe = FLinearColor::Black, Boots = FLinearColor(0.02f, 0.02f, 0.02f), Gloves = FLinearColor(0.9f, 0.9f, 0.9f);
	int32 Pattern = 0; bool bGloves = false;
	// shirt printing: number (0 = none), surname slot in the name atlas and club crest / sponsor (-1 = none)
	int32 Number = 0, NameSlot = -1, Club = -1;
};

// Menu navigation from the controller: one-shot presses.
struct FFootieMenuInput
{
	int32 Up = 0;      // -1 up, +1 down
	int32 Side = 0;    // -1 left, +1 right
	bool bConfirm = false, bBack = false;
	bool Any() const { return Up != 0 || Side != 0 || bConfirm || bBack; }
};

USTRUCT()
struct FFootieInput
{
	GENERATED_BODY()
	FVector2D Move = FVector2D::ZeroVector;   // pitch-space direction, length 0..1
	bool bSprint = false, bFinesse = false, bJockey = false, bPressCall = false;
	bool bPassPressed = false, bThroughPressed = false, bSwitchPressed = false, bShootPressed = false;
	bool bShootReleased = false, bLobReleased = false;
	bool bPassReleased = false;   // pass fires on release: tap = assisted, hold = more power / longer
	bool bChip = false;           // shoot released while the lob button is held
	// skill moves (one-shot): drag-back, body feint (side from the move input), knock-on, fake shot
	bool bDragBack = false, bFeint = false, bKnockOn = false, bFakeShot = false;
	float FeintSide = 0.f;        // +1 left, -1 right (right-stick flick); 0 = take it from the move input
	float ShootPower = 0.f, LobPower = 0.f, PassPower = 0.f, Charging = 0.f;
};
