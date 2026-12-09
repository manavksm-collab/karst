#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "FootieTypes.h"
#include "FootiePlayer.generated.h"

class AFootieMatch;
class UAnimSequenceBase;

UENUM()
enum class EFootieKick : uint8 { Pass, Through, Cross, Shot, Power, Clear, Tackle };

// A footballer: a regular Character (capsule, CharacterMovement, any humanoid
// skeletal mesh + its locomotion Anim Blueprint), driven by AFootieMatch.
UCLASS()
class FOOTIEGAME_API AFootiePlayer : public ACharacter
{
	GENERATED_BODY()
public:
	AFootiePlayer();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 Team = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FFootiePlayerData Data;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) float Stamina = 1.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bSprinting = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bKicking = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bHolding = false;   // keeper holding the ball
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bDiving = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bKickLeft = false;
	// where the striking boot meets the ball in the kick clip, in the mesh's own space (cm, +X left, +Y forward)
	FVector KickContact = FVector::ZeroVector;
	FVector2D FootPrev[2], FootVel[2]; float FootAge[2] = { 0.f, 0.f }; float TouchWait = 0.f;
	double TrickAt = -100.0;  // last feint / fake shot: defenders do not fall for the same trick twice in a row  // the current kick is struck with the left foot
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* TeamRing;           // coloured disc under the feet

	UPROPERTY() AFootieMatch* Match = nullptr;
	bool IsGK() const { return Data.Role == EFootieRole::GK; }

	// pitch-space state (meters), refreshed by the match each step
	FVector2D Pos = FVector2D::ZeroVector, Vel = FVector2D::ZeroVector;
	FVector2D Forward() const;
	float Speed() const { return Vel.Size(); }

	// steering
	FVector2D WantVel = FVector2D::ZeroVector;
	TOptional<float> WantFaceYaw;      // pitch-space yaw (radians), else face movement
	TOptional<float> KickFaceYaw;      // world yaw (deg) to turn into while a kick winds up
	int32 Yellows = 0;
	// match rating (6.0 start) and contributions
	float Rating = 6.f; int32 Goals = 0, Assists = 0;
	// long-term tiredness over the match: stamina never recovers above it
	float Fitness = 1.f, LastClock = 0.f;
	// skill moves: for SkillTimer seconds the player moves along SkillDir at SkillSpeed with the ball glued to the foot
	float SkillTimer = 0.f, SkillSpeed = 0.f, SkillCool = 0.f; FVector2D SkillDir = FVector2D::ZeroVector; bool bSkillFace = false;
	float MaxSpeed(bool bWithBall) const;
	void ApplySteering(float Dt);

	// actions
	float Cooldown = 0.f, Stun = 0.f, TouchTimer = 0.f, ThinkTimer = 0.f, HoldTime = 0.f, KickTimer = 0.f, DiveTimer = 0.f, RunTimer = 0.f;
	double GotBallAt = -1.0;
	TFunction<void()> PendingHit;
	bool CanAct() const { return !bKicking && !bDiving && Stun <= 0.f; }
	void StartKick(EFootieKick Kind, float Lead, bool bLeftFoot, TFunction<void()> OnHit);
	// Side: +1 / -1 along pitch Y; Height 0 (along the ground) .. 1 (top corner)
	UFUNCTION(BlueprintCallable, Category = "Footie") void StartDive(float Side, float Height);
	// play a one-shot clip (kick, header) in the match's anim slot, starting StartAt seconds in
	void PlayOneShot(UAnimSequenceBase* Anim, float StartAt, bool bRecord = true, float Rate = 1.f);
	void Tick(float Dt) override;
	void SetTeamLook(const FLinearColor& Shirt, const FLinearColor& Shorts, const FLinearColor& RingColor);
	void SetControlled(bool bOn);
	// Dress the player as a character Blueprint (e.g. a built MetaHuman): spawned, attached to the
	// (then hidden) animated mannequin and driven by its pose. Kit colours go to the outfit materials.
	void ApplyAppearance(UClass* AppearanceClass, const FFootieKit& Kit);
	UPROPERTY() AActor* Appearance = nullptr;
	UPROPERTY() USkeletalMeshComponent* Boots = nullptr;
	// Motion matching: the character mesh becomes the Game Animation Sample mannequin running its motion-matching
	// graph (kicks still play in its slot); a hidden Manny attached to it retargets that pose and leads the
	// MetaHuman, so the players keep their proportions.
	void EnableMotionMatching(USkeletalMesh* MotionMesh, UClass* MotionAnim, USkeletalMesh* PoseAsset, UClass* RetargetAnim, FName RetargetTag);
	UPROPERTY() USkeletalMeshComponent* PoseMesh = nullptr;
	// hair: cards from the broadcast distance (strands cost ~3 ms of render thread for 22 players), strands for close-ups
	void SetHairDetail(bool bClose);
	USkeletalMeshComponent* PoseDriver() const { return PoseMesh ? PoseMesh : GetMesh(); }
	// the gait the motion-matching graph should pick its databases for
	bool IsMotionSprint() const { return bSprinting && Vel.Size() > 5.2f; }
	bool IsMotionWalk() const { return !bSprinting && FMath::Max(Vel.Size(), WantVel.Size()) < 2.4f; }

	// GK save bookkeeping
	bool bSaveDecided = false; int32 SaveWill = -1; float ReactTimer = 0.f, SaveWindow = 0.f; FVector SaveTarget; float SaveTime = 0.f;
	TOptional<int32> SupportRole;

protected:
	void BeginPlay() override;
	void EndPlay(const EEndPlayReason::Type Reason) override;
private:
	UPROPERTY() class UMaterialInstanceDynamic* RingMat = nullptr;
	bool bControlled = false;
	float DiveRoll = 0.f, DiveRollSign = 1.f, DiveHeight = 0.f;
	// body lean: into turns, forward when driving off, back when braking
	FVector LeanVel = FVector::ZeroVector; float LeanRoll = 0.f, LeanPitch = 0.f;
	void ApplyLean(float Dt);
	void ApplyBodyRoll();
};

// Read by the motion-matching Anim Blueprint (/Game/Blueprints/SandboxCharacter_CMC_ABP, Update_PropertiesFromCharacter).
UCLASS()
class FOOTIEGAME_API UFootieAnimLib : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintPure, Category = "Footie") static UCharacterMovementComponent* FootieMovement(const AActor* Owner);
	UFUNCTION(BlueprintPure, Category = "Footie") static bool FootieSprinting(const AActor* Owner);
	UFUNCTION(BlueprintPure, Category = "Footie") static bool FootieWalking(const AActor* Owner);
	UFUNCTION(BlueprintPure, Category = "Footie") static bool FootieFacesMovement(const AActor* Owner);
};
