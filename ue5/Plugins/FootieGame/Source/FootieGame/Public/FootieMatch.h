#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FootieTypes.h"
#include "FootiePlayer.h"
#include "FootieMatch.generated.h"

class AFootieBall;
class ACameraActor;
class UAnimSequenceBase;
class USkeletalMesh;

UENUM()
enum class EFootieState : uint8 { Restart, Play, Stopped, Goal, HalfTime, FullTime };
UENUM()
enum class EFootieRestart : uint8 { Kickoff, ThrowIn, Corner, GoalKick, FreeKick, Penalty };

USTRUCT()
struct FFootieTeam
{
	GENERATED_BODY()
	FFootieTeamDef Def;
	UPROPERTY() TArray<AFootiePlayer*> Players;
	int32 Dir = 1;          // +1 attacks +X
	int32 Score = 0;
	int32 Shots = 0, OnTarget = 0, Passes = 0, PassesOk = 0, Fouls = 0, Corners = 0, Offsides = 0;
	float Possession = 0.f;
	TArray<FString> Scorers;
	bool bCallPress = false;
};

// Drop one of these into a level (or let AFootieGameMode spawn it). On BeginPlay it
// finds the ground under itself (e.g. the floor of a landscape bowl), builds a pitch
// with lines and goals there, spawns both teams and runs the match.
UCLASS()
class FOOTIEGAME_API AFootieMatch : public AActor
{
	GENERATED_BODY()
public:
	AFootieMatch();

	// ---------------------------------------------------------------- settings
	UPROPERTY(EditAnywhere, Category = "Footie|Match") FFootieTeamDef Home;
	UPROPERTY(EditAnywhere, Category = "Footie|Match") FFootieTeamDef Away;
	UPROPERTY(EditAnywhere, Category = "Footie|Match", meta = (ClampMin = 2, ClampMax = 90)) float MatchMinutes = 8.f;
	UPROPERTY(EditAnywhere, Category = "Footie|Match", meta = (ClampMin = 0, ClampMax = 1)) float Difficulty = 0.6f;
	UPROPERTY(EditAnywhere, Category = "Footie|Match") bool bAutoplay = false; // CPU vs CPU

	// Character art: any humanoid skeletal mesh + its locomotion Anim Blueprint. Defaults try the
	// UE5 Third Person mannequins; set MetaHumans or kit meshes here for full realism.
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") TArray<TSoftObjectPtr<USkeletalMesh>> PlayerMeshes;
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") TSoftClassPtr<UAnimInstance> PlayerAnimClass;
	// Retargeted mocap kicks (from ue5/Mocap). Played as dynamic montages in AnimSlot.
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") TSoftObjectPtr<UAnimSequenceBase> KickPass;
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") TSoftObjectPtr<UAnimSequenceBase> KickShot;
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") TSoftObjectPtr<UAnimSequenceBase> KickPower;
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") TSoftObjectPtr<UAnimSequenceBase> KickCross;
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") TSoftObjectPtr<UAnimSequenceBase> KickThrough;
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") TSoftObjectPtr<UAnimSequenceBase> KickClear;
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") FName AnimSlot = TEXT("DefaultSlot");
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") float KickContactTime = 0.8f; // seconds into each kick clip

	UPROPERTY(EditAnywhere, Category = "Footie|Pitch") bool bBuildPitch = true;
	UPROPERTY(EditAnywhere, Category = "Footie|Pitch") bool bSnapToGround = true;   // sit on the landscape under the actor
	UPROPERTY(EditAnywhere, Category = "Footie|Pitch") float PitchLift = 8.f;      // cm above the highest ground sample
	UPROPERTY(EditAnywhere, Category = "Footie|Pitch") FLinearColor GrassA = FLinearColor(0.045f, 0.17f, 0.035f);
	UPROPERTY(EditAnywhere, Category = "Footie|Pitch") FLinearColor GrassB = FLinearColor(0.06f, 0.21f, 0.045f);

	// ---------------------------------------------------------------- runtime (read by HUD / controller)
	UPROPERTY() FFootieTeam Teams[2];
	UPROPERTY() AFootieBall* Ball = nullptr;
	UPROPERTY() ACameraActor* BroadcastCam = nullptr;
	UPROPERTY() AFootiePlayer* Controlled = nullptr;
	EFootieState State = EFootieState::Restart;
	float Clock = 0.f, Added = 2.f; int32 Half = 1;
	FString Banner; float BannerTime = 0.f;
	float Charging = 0.f;
	int32 UserTeam = 0;
	FTransform PitchToWorld;

	void SetInput(const FFootieInput& In) { Input = In; }
	FVector2D WorldDirToPitch(const FVector& W) const;
	FVector PitchDirToWorld(const FVector2D& P) const;
	float PitchYawToWorldYaw(float PitchYawRad) const;
	FVector PitchToWorldPos(const FVector& P) const { return PitchToWorld.TransformPosition(P * 100.f); }
	AFootiePlayer* BallHolder() const;
	UAnimSequenceBase* KickAnimFor(EFootieKick Kind) const;
	void CycleCamera() { CamMode = (CamMode + 1) % 3; }

protected:
	void BeginPlay() override;
	void Tick(float Dt) override;

private:
	// setup
	void PlacePitch();
	void BuildPitch();
	void SpawnTeams();
	static FFootieTeamDef DefaultTeam(bool bHome);
	AActor* SpawnBox(const FVector& PitchCenter, const FVector& SizeM, const FLinearColor& Color, float YawDeg = 0.f, bool bCylinder = false);
	void UpdateCamera(float Dt);

	// simulation
	void Step(float Dt);
	void SyncPlayers();
	void Kickoff(int32 Side);
	void SetRestart(EFootieRestart Type, int32 Side, FVector2D Spot);
	void StepRestart(float Dt);
	void AiTakeRestart();
	void TeamThink(FFootieTeam& T);
	void CarrierThink(AFootiePlayer* P, float Dt);
	void KeeperThink(FFootieTeam& T, AFootiePlayer* GK, float Dt);
	void Dribble(AFootiePlayer* O, float Dt);
	void Acquire();
	void GainPossession(AFootiePlayer* P);
	void KeeperCatch(AFootiePlayer* GK);
	void KeeperHold(AFootiePlayer* GK, float Dt);
	void Saves();
	void Blocks();
	void Headers();
	void Rules();
	void Goal(int32 Side);
	void StopThen(TFunction<void()> Fn, float Delay = 1.1f);
	void UserControl(float Dt);
	void SwitchPlayer();
	void SetControlled(AFootiePlayer* P);

	// actions
	bool Pass(AFootiePlayer* P, AFootiePlayer* To, EFootieKick Kind, TOptional<FVector2D> At = {});
	bool Shoot(AFootiePlayer* P, float AimY, float AimZ, float Power, bool bFinesse);
	void ThrowBall(AFootiePlayer* P, AFootiePlayer* To, bool bFromHands);
	void StandingTackle(AFootiePlayer* D);
	void Foul(AFootiePlayer* D, AFootiePlayer* Victim);

	// helpers
	float Prog(const FFootieTeam& T, float X) const { return (X * T.Dir + Footie::HalfL) / (2 * Footie::HalfL); }
	float FromProg(const FFootieTeam& T, float P) const { return T.Dir * (-Footie::HalfL + P * 2 * Footie::HalfL); }
	FVector2D GoalOf(const FFootieTeam& T) const { return FVector2D(T.Dir * Footie::HalfL, 0); }
	FVector2D OwnGoal(const FFootieTeam& T) const { return FVector2D(-T.Dir * Footie::HalfL, 0); }
	float OffsideLine(const FFootieTeam& Att) const;
	FVector2D Anchor(const FFootieTeam& T, AFootiePlayer* P, int32 Phase) const; // 0 loose, 1 attack, 2 defend
	float Openness(const FFootieTeam& T, const FVector2D& At) const;
	float LaneSafety(const FFootieTeam& T, const FVector2D& A, const FVector2D& B) const;
	float Pressure(AFootiePlayer* P) const;
	float InterceptTime(AFootiePlayer* P, FVector2D& OutPoint, float MaxH = 1.7f) const;
	void Steer(AFootiePlayer* P, const FVector2D& Target, bool bSprint, TOptional<float> Face = {});
	AFootiePlayer* PickTarget(AFootiePlayer* P, const FVector2D& Dir, float MaxD) const;
	bool InOwnBox(const FFootieTeam& T, const FVector2D& At) const;
	void Flash(const FString& Text, float Secs = 2.f) { Banner = Text; BannerTime = Secs; }
	TArray<AFootiePlayer*> AllPlayers() const;

	FFootieInput Input;
	TArray<FVector> Path; float PathTimer = 0.f, AiTimer = 0.f, Accum = 0.f, StateTime = 0.f;
	int32 LastTouchTeam = 0;
	EFootieRestart RestartType = EFootieRestart::Kickoff; int32 RestartTeam = 0; FVector2D RestartSpot; float RestartTime = 0.f;
	UPROPERTY() AFootiePlayer* Taker = nullptr;
	TSet<AFootiePlayer*> OffsideSet; int32 OffsideTeam = -1;
	struct FPassInfo { int32 Team = -1; AFootiePlayer* To = nullptr; } PassInfo;
	TFunction<void()> Pending; float PendingAt = 0.f;
	int32 CamMode = 0; FVector CamFocus = FVector::ZeroVector; bool bCamInit = false;
	int32 LastScorerTeam = 0;
	UPROPERTY() AFootiePlayer* LastKicker = nullptr;
	double LastKickTime = -10.0;
	TMap<AFootiePlayer*, double> BlockUntil;
	TMap<AFootiePlayer*, FVector2D> ChasePoint;
	UPROPERTY() TArray<AFootiePlayer*> Celebrators;
	FVector2D CelebrateSpot = FVector2D::ZeroVector;
	float AiSpeed() const { return 0.9f + 0.13f * Difficulty; }
	int32 TeamIndex(const FFootieTeam& T) const { return &T == &Teams[0] ? 0 : 1; }
	void Teleport(AFootiePlayer* P, const FVector2D& At, float YawRad);
	void PlaceTeam(FFootieTeam& T, int32 Phase, bool bOwnHalf, bool bKicking);
	void HalfTime();
	void FullTime();
	void SecondHalf();
	double Now() const;
	void Celebrate(float Dt);
};
