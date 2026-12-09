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

// Playing role: how a player moves when he is not on the ball (positioning, runs, how far he pushes on).
UENUM(BlueprintType)
enum class EFootiePlayRole : uint8
{
	None, Poacher, TargetForward, FalseNine, InsideForward, WideRunner, Playmaker, BoxToBox, Anchor,
	Stopper, BallPlayingDefender, OverlappingBack, HoldingBack, SweeperKeeper, LineKeeper, Count
};

// Playstyles: signature abilities that change how a player's actions come off. A player has two to four;
// an elite (+) playstyle is stronger. Effects are applied where the action happens (shot, pass, touch...).
UENUM(BlueprintType)
enum class EFootieStyle : uint8
{
	Curler, Rocket, Poacher, Trickster, Burst, Velvet, PressProof, Maestro, Pinger, Whip,
	Anticipate, Slider, Interceptor, Bruiser, Engine, Aerial, Reflexes, Claimer, Count
};

// Team tactic: shapes the AI's choices on and off the ball.
UENUM(BlueprintType)
enum class EFootieTactic : uint8 { Balanced, Possession, Counter, Direct, WingPlay, HighPress, Count };

namespace Footie
{
	FOOTIEGAME_API const TCHAR* StyleName(EFootieStyle S);
	FOOTIEGAME_API const TCHAR* StyleShort(EFootieStyle S);
	FOOTIEGAME_API const TCHAR* StyleDesc(EFootieStyle S);
	FOOTIEGAME_API const TCHAR* RoleName(EFootiePlayRole R);
	FOOTIEGAME_API const TCHAR* TacticName(EFootieTactic T);
	FOOTIEGAME_API const TCHAR* PosName(EFootieRole R);
}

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
	// physical duels and balance, and how sharply the player turns and gets up to speed
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Physical = 70;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Agility = 70;
	// weaker foot, 1..5 stars, and which foot is the strong one
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 WeakFoot = 3;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bLeftFooted = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) EFootiePlayRole PlayRole = EFootiePlayRole::None;
	// playstyles: bit (1 << EFootieStyle) set when the player has it, and in Elite when it is the + version
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Styles = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Elite = 0;
	int32 Overall() const
	{
		float V;
		switch (Role)
		{
		case EFootieRole::GK: V = Keeping * 0.8f + Physical * 0.1f + Passing * 0.1f; break;
		case EFootieRole::CB: V = Defending * 0.55f + Physical * 0.25f + Pace * 0.1f + Passing * 0.1f; break;
		case EFootieRole::FB: V = Defending * 0.35f + Pace * 0.3f + Passing * 0.2f + Dribbling * 0.15f; break;
		case EFootieRole::DM: V = Defending * 0.4f + Passing * 0.35f + Physical * 0.25f; break;
		case EFootieRole::CM: V = Passing * 0.4f + Dribbling * 0.25f + Defending * 0.15f + Shooting * 0.1f + Physical * 0.1f; break;
		case EFootieRole::AM: V = Passing * 0.35f + Dribbling * 0.35f + Shooting * 0.3f; break;
		case EFootieRole::ST: V = Shooting * 0.45f + Pace * 0.2f + Dribbling * 0.15f + Physical * 0.2f; break;
		default: V = Pace * 0.3f + Dribbling * 0.35f + Passing * 0.2f + Shooting * 0.15f; break;
		}
		return FMath::Clamp(FMath::RoundToInt(V), 40, 99);
	}
	// 0 without the playstyle, 1 with it, 1.6 for the + version
	float Style(EFootieStyle S) const { const int32 B = 1 << (int32)S; return (Styles & B) ? ((Elite & B) ? 1.6f : 1.f) : 0.f; }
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
	UPROPERTY(EditAnywhere, BlueprintReadWrite) EFootieTactic Tactic = EFootieTactic::Balanced;
	// substitutes (generated with the squad); used ones are moved out of the list
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FFootiePlayerData> Bench;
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
	bool bPassHeld = false;       // defending: hold to match up with the carrier (close him down goal-side)
	bool bOneTwoHeld = false;     // with the ball: hold with pass / through for a one-two; a tap calls a run
	bool bChip = false;           // shoot released while the lob button is held
	// skill moves (one-shot): drag-back, body feint (side from the move input), knock-on, fake shot
	bool bDragBack = false, bFeint = false, bKnockOn = false, bFakeShot = false;
	float FeintSide = 0.f;        // +1 left, -1 right (right-stick flick); 0 = take it from the move input
	float ShootPower = 0.f, LobPower = 0.f, PassPower = 0.f, Charging = 0.f;
};
