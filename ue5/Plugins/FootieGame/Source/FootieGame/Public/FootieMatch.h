#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FootieTypes.h"
#include "FootiePlayer.h"
#include "FootieCompetition.h"
#include "FootieMatch.generated.h"

class AFootieBall;
class ACameraActor;
class UAnimSequenceBase;
class USkeletalMesh;
class USoundBase;
class UAudioComponent;
class UInstancedStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;
class AFootiePitchFX;
class AFootieBigScreen;
class AFootieStadium;
class UAnimToTextureDataAsset;

UENUM()
enum class EFootieState : uint8 { Menu, Restart, Play, Stopped, Goal, Replay, HalfTime, FullTime, Shootout };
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
	int32 Shots = 0, OnTarget = 0, Passes = 0, PassesOk = 0, Fouls = 0, Corners = 0, Offsides = 0, Yellows = 0, Reds = 0;
	float Possession = 0.f;
	TArray<FString> Scorers;
	bool bCallPress = false;
	int32 Subs = 0;
};

// Drop one of these into a level (or let AFootieGameMode spawn it). On BeginPlay it
// finds the ground under itself (e.g. the floor of a landscape bowl), builds a pitch
// with lines and goals there, dresses the stadium, shows the match setup menu, then
// spawns both teams and runs the match.
UCLASS()
class FOOTIEGAME_API AFootieMatch : public AActor
{
	GENERATED_BODY()
public:
	AFootieMatch();

	// ---------------------------------------------------------------- settings
	// Home / Away squads. Left empty, they are filled from the club catalogue (HomeClub / AwayClub).
	UPROPERTY(EditAnywhere, Category = "Footie|Match") FFootieTeamDef Home;
	UPROPERTY(EditAnywhere, Category = "Footie|Match") FFootieTeamDef Away;
	UPROPERTY(EditAnywhere, Category = "Footie|Match", meta = (ClampMin = 0, ClampMax = 5)) int32 HomeClub = 0;
	UPROPERTY(EditAnywhere, Category = "Footie|Match", meta = (ClampMin = 0, ClampMax = 5)) int32 AwayClub = 1;
	UPROPERTY(EditAnywhere, Category = "Footie|Match", meta = (ClampMin = 2, ClampMax = 90)) float MatchMinutes = 8.f;
	UPROPERTY(EditAnywhere, Category = "Footie|Match", meta = (ClampMin = 0, ClampMax = 1)) float Difficulty = 0.6f;
	UPROPERTY(EditAnywhere, Category = "Footie|Match") bool bAutoplay = false; // CPU vs CPU
	// Show the match setup screen (clubs, difficulty, length) before kick-off. Skipped when bAutoplay is set.
	UPROPERTY(EditAnywhere, Category = "Footie|Match") bool bShowMenu = true;

	// Character art: any humanoid skeletal mesh + its locomotion Anim Blueprint. Defaults try the
	// UE5 Third Person mannequins; set MetaHumans or kit meshes here for full realism.
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") TArray<TSoftObjectPtr<USkeletalMesh>> PlayerMeshes;
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") TSoftClassPtr<UAnimInstance> PlayerAnimClass;
	// Motion-matched movement from Epic's Game Animation Sample (copied into /Game/Blueprints and /Game/Characters):
	// falls back to PlayerAnimClass when its assets are missing
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") bool bMotionMatching = true;
	// Realistic look: every character Blueprint (e.g. built MetaHumans) found under these folders is used
	// as a player / goalkeeper appearance, driven by the animated mannequin. Empty folder = mannequins.
	UPROPERTY(EditAnywhere, Category = "Footie|Characters", meta = (ContentDir)) FDirectoryPath PlayerAppearanceFolder;
	UPROPERTY(EditAnywhere, Category = "Footie|Characters", meta = (ContentDir)) FDirectoryPath KeeperAppearanceFolder;
	// Retargeted mocap kicks (from ue5/Mocap). Played as dynamic montages in AnimSlot.
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") TSoftObjectPtr<UAnimSequenceBase> KickPass;
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") TSoftObjectPtr<UAnimSequenceBase> KickShot;
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") TSoftObjectPtr<UAnimSequenceBase> KickPower;
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") TSoftObjectPtr<UAnimSequenceBase> KickCross;
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") TSoftObjectPtr<UAnimSequenceBase> KickThrough;
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") TSoftObjectPtr<UAnimSequenceBase> KickClear;
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") TSoftObjectPtr<UAnimSequenceBase> HeaderAnim;
	// Goalkeeper dive (arms reaching overhead); the body roll and flight come from the code.
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") TSoftObjectPtr<UAnimSequenceBase> DiveAnim;
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") FName AnimSlot = TEXT("DefaultSlot");
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") float KickContactTime = 0.833f; // seconds into each kick clip (measured: the boot meets the ball)
	// goalkeeper clips (Tools/make_gk_anims.py): set position, high and low dives, catches
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") TSoftObjectPtr<UAnimSequenceBase> GKSetAnim;
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") TSoftObjectPtr<UAnimSequenceBase> GKDiveHighAnim;
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") TSoftObjectPtr<UAnimSequenceBase> GKDiveLowAnim;
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") TSoftObjectPtr<UAnimSequenceBase> GKCatchChestAnim;
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") TSoftObjectPtr<UAnimSequenceBase> GKCatchHighAnim;
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") TSoftObjectPtr<UAnimSequenceBase> GKScoopAnim;
	UPROPERTY(EditAnywhere, Category = "Footie|Characters") float HeaderContactTime = 1.8f;  // seconds into the header clip (jump apex)

	// Stadium sounds (generated by ue5/Tools/make_sounds.py). Any can be left empty.
	UPROPERTY(EditAnywhere, Category = "Footie|Audio") TSoftObjectPtr<USoundBase> CrowdLoop;
	UPROPERTY(EditAnywhere, Category = "Footie|Audio") TSoftObjectPtr<USoundBase> RoarSound;
	UPROPERTY(EditAnywhere, Category = "Footie|Audio") TSoftObjectPtr<USoundBase> OohSound;
	UPROPERTY(EditAnywhere, Category = "Footie|Audio") TSoftObjectPtr<USoundBase> BooSound;
	UPROPERTY(EditAnywhere, Category = "Footie|Audio") TSoftObjectPtr<USoundBase> WhistleSound;
	UPROPERTY(EditAnywhere, Category = "Footie|Audio") TSoftObjectPtr<USoundBase> WhistleLongSound;
	UPROPERTY(EditAnywhere, Category = "Footie|Audio") TSoftObjectPtr<USoundBase> WhistleEndSound;
	UPROPERTY(EditAnywhere, Category = "Footie|Audio") TSoftObjectPtr<USoundBase> KickSound;
	UPROPERTY(EditAnywhere, Category = "Footie|Audio") TSoftObjectPtr<USoundBase> KickHardSound;
	UPROPERTY(EditAnywhere, Category = "Footie|Audio") TSoftObjectPtr<USoundBase> NetSound;
	UPROPERTY(EditAnywhere, Category = "Footie|Audio") TSoftObjectPtr<USoundBase> PostSound;
	UPROPERTY(EditAnywhere, Category = "Footie|Audio", meta = (ClampMin = 0, ClampMax = 2)) float Volume = 1.f;

	UPROPERTY(EditAnywhere, Category = "Footie|Pitch") bool bBuildPitch = true;
	// see-through goal net material (masked mesh pattern); falls back to plain grey panels
	UPROPERTY(EditAnywhere, Category = "Footie|Pitch") TSoftObjectPtr<UMaterialInterface> NetMaterial;
	UPROPERTY(EditAnywhere, Category = "Footie|Pitch") bool bSnapToGround = true;   // sit on the landscape under the actor
	UPROPERTY(EditAnywhere, Category = "Footie|Pitch") float PitchLift = 8.f;      // cm above the highest ground sample
	UPROPERTY(EditAnywhere, Category = "Footie|Pitch") FLinearColor GrassA = FLinearColor(0.045f, 0.17f, 0.035f);
	UPROPERTY(EditAnywhere, Category = "Footie|Pitch") FLinearColor GrassB = FLinearColor(0.06f, 0.21f, 0.045f);

	// Corner flags, full nets, advertising boards and floodlight towers.
	UPROPERTY(EditAnywhere, Category = "Footie|Stadium") bool bDressStadium = true;
	// Build the two-tier stadium (stands, seats, roof, LED ribbon, tunnel, dugouts) round the pitch; the crowd
	// then fills its seats instead of the landscape slopes
	UPROPERTY(EditAnywhere, Category = "Footie|Stadium") bool bBuildStadium = true;
	// Animated fans: one mesh with every crowd clip baked into textures (AnimToTexture, Tools/make_crowd_anims.py),
	// played per instance so each supporter can idle, clap, chant, cheer, despair or boo on their own
	UPROPERTY(EditAnywhere, Category = "Footie|Stadium") TSoftObjectPtr<UStaticMesh> FanMesh;
	UPROPERTY(EditAnywhere, Category = "Footie|Stadium") TSoftObjectPtr<UMaterialInterface> FanMaterial;
	UPROPERTY(EditAnywhere, Category = "Footie|Stadium") TSoftObjectPtr<UAnimToTextureDataAsset> FanAnims;
	UPROPERTY(EditAnywhere, Category = "Footie|Stadium") bool bFloodlights = true;
	// Real spotlights in the floodlight heads (for evening / night lighting). Off by day: they bleach the nearby stands.
	UPROPERTY(EditAnywhere, Category = "Footie|Stadium") bool bFloodlightLamps = false;
	// Fictional sponsors on the advertising boards, rotating like LED boards every BoardCycleSeconds.
	UPROPERTY(EditAnywhere, Category = "Footie|Stadium") bool bSponsorBoards = true;
	UPROPERTY(EditAnywhere, Category = "Footie|Stadium", meta = (ClampMin = 0)) float BoardCycleSeconds = 9.f;
	// Two big screens on the far corners at the top of the stands (live feed, score, goal takeovers).
	UPROPERTY(EditAnywhere, Category = "Footie|Stadium") bool bBigScreens = true;
	// Spectators placed on the slopes around the pitch (e.g. the sides of a landscape bowl).
	UPROPERTY(EditAnywhere, Category = "Footie|Stadium") bool bCrowd = true;
	UPROPERTY(EditAnywhere, Category = "Footie|Stadium", meta = (ClampMin = 0.8, ClampMax = 6)) float CrowdSpacing = 1.5f; // meters between seats
	UPROPERTY(EditAnywhere, Category = "Footie|Stadium", meta = (ClampMin = 0, ClampMax = 60000)) int32 MaxCrowd = 22000;
	UPROPERTY(EditAnywhere, Category = "Footie|Stadium") float CrowdMinHeight = 1.2f;  // m above the pitch
	UPROPERTY(EditAnywhere, Category = "Footie|Stadium") float CrowdMaxHeight = 26.f;
	UPROPERTY(EditAnywhere, Category = "Footie|Stadium") float CrowdRadius = 170.f;    // search radius from the centre spot, m
	// Spectator models: posed character meshes (baked from the mannequin by FootieCrowdBaker), instanced.
	// Idle variants are mixed; the cheer pose replaces them in waves when the crowd gets excited.
	// Their first material slot takes the shirt colour, the others a second colour, through
	// per-instance custom data 0-2 and 3-5. Without them the crowd falls back to blocks.
	UPROPERTY(EditAnywhere, Category = "Footie|Stadium") TArray<TSoftObjectPtr<UStaticMesh>> CrowdIdleMeshes;
	UPROPERTY(EditAnywhere, Category = "Footie|Stadium") TSoftObjectPtr<UStaticMesh> CrowdCheerMesh;
	UPROPERTY(EditAnywhere, Category = "Footie|Stadium") TSoftObjectPtr<UMaterialInterface> CrowdShirtMaterial;
	UPROPERTY(EditAnywhere, Category = "Footie|Stadium") TSoftObjectPtr<UMaterialInterface> CrowdSecondMaterial;

	// Slow-motion replay of every goal.
	UPROPERTY(EditAnywhere, Category = "Footie|Replay") bool bGoalReplays = true;
	UPROPERTY(EditAnywhere, Category = "Footie|Replay", meta = (ClampMin = 2, ClampMax = 12)) float ReplaySeconds = 6.f;
	UPROPERTY(EditAnywhere, Category = "Footie|Replay", meta = (ClampMin = 0.1, ClampMax = 1)) float ReplaySpeed = 0.45f;

	// ---------------------------------------------------------------- runtime (read by HUD / controller)
	UPROPERTY() FFootieTeam Teams[2];
	UPROPERTY() AFootieBall* Ball = nullptr;
	UPROPERTY() ACameraActor* BroadcastCam = nullptr;
	UPROPERTY() AFootiePlayer* Controlled = nullptr;
	UPROPERTY() AFootiePitchFX* PitchFX = nullptr;          // living turf: wear map, spray, grass blades
	UPROPERTY() TArray<AFootieBigScreen*> BigScreens;
	EFootieState State = EFootieState::Restart;
	float Clock = 0.f, Added = 2.f; int32 Half = 1;
	FString Banner; float BannerTime = 0.f; FLinearColor BannerTint = FLinearColor(0.02f, 0.03f, 0.06f);
	FString Lower; float LowerTime = 0.f;   // lower-third caption (goal scorer)
	float Charging = 0.f;
	// crowd excitement 0..1 (drives crowd sound, cheering waves and bounce)
	UPROPERTY(Transient, BlueprintReadWrite, Category = "Footie|Runtime") float Excite = 0.3f;
	int32 UserTeam = 0;
	FTransform PitchToWorld;

	// menus: setup (State Menu), half time / full time panels, pause
	int32 MenuRow = 0, MenuHome = 0, MenuAway = 1, MenuDiff = 1, MenuLen = 2; bool bMenuWatch = false;
	int32 PanelRow = 0;
	// setup menu rows (which ones show depends on the mode)
	enum EMenuRow : int32 { MR_Mode, MR_Home, MR_Away, MR_Tactic, MR_Diff, MR_Len, MR_Assist, MR_Watch, MR_Squad, MR_Go, MR_Reset, MR_Quit, MR_Graphics };
	TArray<int32> MenuRows() const;
	FString MenuValue(int32 Row) const;
	int32 MenuMenuIndex(int32 Row) const;
	EFootieMode MenuMode = EFootieMode::Exhibition;
	int32 MenuTactic = -1;           // -1: the club's own tactic
	int32 PassAssist = 0;            // 0 assisted, 1 semi-assisted, 2 manual
	bool bShowSquad = false; int32 SquadSide = 0;
	// career (league season and cup), saved between sessions
	UPROPERTY() UFootieSave* Career = nullptr;
	EFootieMode Mode = EFootieMode::Exhibition;
	// a league / cup match under way and not yet recorded: walking out of it (quit, restart, closing the game) is a forfeit
	bool bResultPending = false;
	bool IsCompetitionLive() const { return bResultPending && Mode != EFootieMode::Exhibition; }
	void Forfeit();
	int32 CompFixture = INDEX_NONE;   // league fixture being played
	FString CompResult;               // what the full-time panel says about the competition
	static const TCHAR* AssistName(int32 I);
	static const TCHAR* DiffName(int32 I);
	static int32 LenMinutes(int32 I);
	bool WantsMenuInput() const { return State == EFootieState::Menu || State == EFootieState::HalfTime || State == EFootieState::FullTime || State == EFootieState::Replay; }
	bool CanPause() const { return !WantsMenuInput(); }
	void MenuInput(const FFootieMenuInput& In);
	void RestartMatch();
	void QuitToMenu();
	bool IsReplaying() const { return State == EFootieState::Replay; }
	int32 ScorerTeam() const { return LastScorerTeam; }   // team index of the latest goal
	// playstyle that just made a difference (shown over the player), commentary line, player of the match
	FString StyleText; float StyleTextTime = 0.f; UPROPERTY() AFootiePlayer* StyleBy = nullptr;
	FString Caption; float CaptionTime = 0.f;
	FString Potm;
	// penalty shootout (cup ties level after 90 minutes)
	TArray<int32> ShootRes[2]; int32 ShootWinner = -1;
	int32 UserSide() const { return UserTeam; }
	float TimeInState() const { return StateTime; }
	TArray<FString> PanelOptions() const;

	void SetInput(const FFootieInput& In) { Input = In; }
	FVector2D WorldDirToPitch(const FVector& W) const;
	FVector PitchDirToWorld(const FVector2D& P) const;
	float PitchYawToWorldYaw(float PitchYawRad) const;
	FVector PitchToWorldPos(const FVector& P) const { return PitchToWorld.TransformPosition(P * 100.f); }
	AFootiePlayer* BallHolder() const;
	// bLeft: the mirrored "<clip>_L" baked by Tools/mirror_kicks.py (falls back to the right-footed clip)
	UAnimSequenceBase* KickAnimFor(EFootieKick Kind, bool bLeft = false) const;
	// which foot a strike towards Target is taken with: the stronger one, unless the ball goes well off to one side
	bool KickWithLeft(const AFootiePlayer* P, const FVector2D& Target) const;
	UAnimSequenceBase* DiveAnimation(float Height = 0.5f) const;
	static UAnimSequenceBase* LoadAnim(const TSoftObjectPtr<UAnimSequenceBase>& A) { return A.IsNull() ? nullptr : A.LoadSynchronous(); }
	// a point given in the character mesh's own space (cm: +X left, +Y forward), in pitch space (m)
	FVector2D MeshToPitch(const AFootiePlayer* P, const FVector& MeshCm) const;
	FVector2D FootPitch(const AFootiePlayer* P, bool bLeft) const;
	// skill move caption over the player who did it
	FString SkillText; float SkillTextTime = 0.f; UPROPERTY() AFootiePlayer* SkillBy = nullptr;
	void CycleCamera() { CamMode = (CamMode + 1) % 3; }
	// a player started a one-shot animation (kick, header): recorded for replays
	void NoteAnim(AFootiePlayer* P, UAnimSequenceBase* Anim, float StartAt, float Rate = 1.f);
	// testing / Blueprint hook: give the ball to the player the human controls
	UFUNCTION(BlueprintCallable, Category = "Footie|Debug") void DebugGiveBallToControlled();
	// testing: score for a team (0 home, 1 away), as if their striker had just put it in
	UFUNCTION(BlueprintCallable, Category = "Footie|Debug") void DebugGoal(int32 TeamIndex);
	// testing: a burst of turf and a scuff at the ball
	UFUNCTION(BlueprintCallable, Category = "Footie|Debug") void DebugSpray();
	// photo checks: a shot from 12 m into the goal at Side (+1/-1) with the keeper stepped aside; a keeper clip on demand
	UFUNCTION(BlueprintCallable, Category = "Footie|Debug") void DebugShotIntoNet(int32 Side, float AimY, float AimZ, float Speed);
	UFUNCTION(BlueprintCallable, Category = "Footie|Debug") void DebugKeeperAnim(int32 Which, float Side);
	// photo checks: put a home outfield player on (X, Y) in pitch metres with the ball at his feet
	UFUNCTION(BlueprintCallable, Category = "Footie|Debug") void DebugCarry(float X, float Y, float FaceDeg);
	// testing: menu mode (0 exhibition, 1 league, 2 cup) and the squad sheet
	UFUNCTION(BlueprintCallable, Category = "Footie|Debug") void DebugMenu(int32 InMode, bool bSquad, int32 Len = -1);
	// testing: kick off from the menu as if KICK OFF were confirmed (watching when bWatch)
	UFUNCTION(BlueprintCallable, Category = "Footie|Debug") void DebugKickOff(bool bWatch);
	// testing: jump to the final whistle (a level cup tie then goes to penalties)
	UFUNCTION(BlueprintCallable, Category = "Footie|Debug") void DebugFullTime();

protected:
	void BeginPlay() override;
	void EndPlay(const EEndPlayReason::Type Reason) override;
	void Tick(float Dt) override;
	// Benchmark (-FootieBench=<seconds>, with -FootieWatch for CPU v CPU): frame, game, render and GPU times after a
	// 10 s warm-up, written to Saved/footie_bench.txt, then the game quits
	struct FBench { bool bOn = false; float Warm = 10.f, Dur = 60.f, T = 0.f; TArray<float> Frame, Game, Render, Gpu; } Bench;
	void BenchTick();
	// graphics: 0 Performance, 1 Balanced, 2 High, 3 Ultra (the engine's scalability levels, saved in GameUserSettings)
	int32 GraphicsLevel = 2;
	void ApplyGraphics(int32 Level);
	static const TCHAR* GraphicsName(int32 Level);

private:
	// setup
	void PlacePitch();
	void BuildPitch();
	void DressStadium();
	void SpawnCrowd();
	void SpawnTeams();
	void DestroyTeams();
	void StartMatch();
	void BuildGoal(int32 S);
	TSharedPtr<class FFootieNet> Nets[2];
	void TickNets(float Dt);
	AActor* SpawnTube(const FVector& A, const FVector& B, float Radius, const FLinearColor& Color);
	AActor* SpawnBox(const FVector& PitchCenter, const FVector& SizeM, const FLinearColor& Color, float YawDeg = 0.f, bool bCylinder = false, float PitchDeg = 0.f);
	void UpdateCamera(float Dt);
	void UpdateCrowd(float Dt);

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
	void BallEvents();
	void Goal(int32 Side);
	void StopThen(TFunction<void()> Fn, float Delay = 1.1f);
	void UserControl(float Dt);
	void SwitchPlayer();
	void SetControlled(AFootiePlayer* P);

	// actions
	bool Pass(AFootiePlayer* P, AFootiePlayer* To, EFootieKick Kind, TOptional<FVector2D> At = {}, float Power = -1.f);
	bool Shoot(AFootiePlayer* P, float AimY, float AimZ, float Power, bool bFinesse);
	void ThrowBall(AFootiePlayer* P, AFootiePlayer* To, bool bFromHands);
	void StandingTackle(AFootiePlayer* D);
	void SlideTackle(AFootiePlayer* D);
	bool Chip(AFootiePlayer* P, float AimY, float Power);
	// Severity: 1 clumsy, 2 reckless (likely yellow), 3 dangerous (may be red)
	void Foul(AFootiePlayer* D, AFootiePlayer* Victim, int32 Severity = 1);
	void SendOff(AFootiePlayer* P);
	// skill moves
	bool DragBack(AFootiePlayer* P);
	bool Feint(AFootiePlayer* P, float Side);
	bool KnockOn(AFootiePlayer* P);
	bool FakeShot(AFootiePlayer* P);
	void Skill(AFootiePlayer* P, const TCHAR* Name, const FVector2D& Dir, float Speed, float Secs, bool bFace);
	void StepSkills(float Dt);
	// sponsor boards
	struct FBoard { TWeakObjectPtr<class UMaterialInstanceDynamic> Mat; TWeakObjectPtr<class UTextRenderComponent> Text; int32 Slot = 0; };
	TArray<FBoard> Boards; float BoardTime = 0.f; int32 BoardShift = 0;
	void SetBoard(FBoard& B, int32 Sponsor);
	void UpdateBoards(float Dt);
	// advantage: play on after a foul while the fouled side keeps the ball
	int32 AdvantageTeam = -1; double AdvantageUntil = 0; FVector2D AdvantageSpot = FVector2D::ZeroVector;
	// restarts: players run to their spots instead of teleporting
	TMap<AFootiePlayer*, FVector2D> RestartTarget;
	TMap<AFootiePlayer*, float> RestartFace;
	void MoveTo(AFootiePlayer* P, const FVector2D& At, float YawRad) { RestartTarget.Add(P, At); RestartFace.Add(P, YawRad); }
	bool TakerReady() const;

	// audio
	void Sfx(const TSoftObjectPtr<USoundBase>& S, float Vol = 1.f, float Pitch = 1.f);
	void KickSfx(float Power) { Sfx(Power > 0.7f ? KickHardSound : KickSound, 0.45f + 0.55f * FMath::Clamp(Power, 0.f, 1.f), FMath::FRandRange(0.94f, 1.06f)); }
	UPROPERTY() UAudioComponent* CrowdAudio = nullptr;
	double LastNetSfx = -10.0, LastPostSfx = -10.0;

	// replay
	struct FReplayFrame { double T = 0; TArray<FVector> Loc; TArray<float> Yaw; TArray<FVector> Vel; FVector BallLoc; FQuat BallRot; };
	struct FReplayAnim { double T = 0; TWeakObjectPtr<AFootiePlayer> P; TWeakObjectPtr<UAnimSequenceBase> Anim; float Start = 0, Rate = 1.f; };
	TArray<FReplayFrame> Frames;
	TArray<FReplayAnim> AnimEvents;
	double RecordAcc = 0, GoalAt = 0, ReplayT = 0, ReplayFrom = 0, ReplayTo = 0;
	int32 ReplayAnimIdx = 0;
	bool bReplayDone = false;
	void RecordFrame(float Dt);
	bool StartReplay();
	void ReplayTick(float Dt);
	void EndReplay();
	const FReplayFrame* FrameAt(double T, const FReplayFrame*& Next, float& Alpha) const;

	// crowd
	UPROPERTY() TArray<UInstancedStaticMeshComponent*> CrowdParts;
	TArray<float> CrowdPhase;
	TArray<int32> CrowdSector;   // per part: stand sector (character crowd), -1 for blocks
	TArray<bool> CrowdIsCheer;   // per part: cheer pose set (hidden below ground until excited)
	bool bCharacterCrowd = false;
	UPROPERTY() AFootieStadium* Stadium = nullptr;
	// animated crowd
	enum EFanAct : uint8 { FanIdle, FanIdle2, FanClap, FanCheer, FanDespair, FanChant, FanBoo, FanNumActs };
	struct FFan { int32 Part = 0; int32 Index = 0; uint8 Side = 2; uint8 Kit = 0; uint8 Act = FanIdle; float Until = 0.f; float Seed = 0.f; };
	TArray<FFan> Fans;
	UPROPERTY() TArray<UInstancedStaticMeshComponent*> FanParts;
	TArray<FVector2f> FanClips;     // start/end frame of each EFanAct clip in the baked textures
	float FanSampleRate = 30.f; int32 FanCursor = 0; bool bAnimatedCrowd = false;
	TSet<int32> FanDirty;
	bool SpawnAnimatedFans(const TArray<FVector>& At, const TArray<float>& Yaw, const TArray<uint8>& Stand);
	void SetFanAct(FFan& F, uint8 Act, float Seconds, bool bFromStart);
	// crowd reactions: 0 goal by Team, 1 chance missed/saved for Team, 2 foul against Team (their fans boo)
	void CrowdReact(int32 Kind, int32 Team);
	float CrowdTime = 0.f;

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
	AFootiePlayer* PickTarget(AFootiePlayer* P, const FVector2D& Dir, float MaxD, float PrefDist = -1.f) const;
	bool InOwnBox(const FFootieTeam& T, const FVector2D& At) const;
	void Flash(const FString& Text, float Secs = 2.f, FLinearColor Tint = FLinearColor(0.02f, 0.03f, 0.06f)) { Banner = Text; BannerTime = Secs; BannerTint = Tint; }
	void Say(const FString& Line, float Secs = 4.f) { Caption = Line; CaptionTime = Secs; UE_LOG(LogTemp, Log, TEXT("Footie say: %s"), *Line); }
	// game feel: controller rumble (the human player's moments only) and a camera jolt on big moments
	void Rumble(float Intensity, float Secs);
	void Shake(float Amount) { CamShake = FMath::Max(CamShake, Amount); }
	float CamShake = 0.f;
	void Proc(AFootiePlayer* P, EFootieStyle S);
	static float Sty(const AFootiePlayer* P, EFootieStyle S) { return P ? P->Data.Style(S) : 0.f; }
	void Rate(AFootiePlayer* P, float Delta) { if (P) P->Rating = FMath::Clamp(P->Rating + Delta, 3.f, 10.f); }
	// physical duels between the carrier and a challenger
	void Duels(float Dt);
	TMap<AFootiePlayer*, float> DuelTimer;
	// substitutions
	UPROPERTY() TArray<UClass*> OutfieldLooks;
	UPROPERTY() TArray<UClass*> KeeperLooks;
	int32 LookCursor = 0;
	void Dress(AFootiePlayer* P, int32 Side, bool bNewLook);
	void AutoSubs(int32 Side, bool bHalfTime);
	void Substitute(AFootiePlayer* Out, int32 BenchIndex);
	// competitions
	void StartCompetitionMatch();
	void RecordResult();
	// penalty shootout
	void StartShootout();
	void ShootoutStep(float Dt);
	void ShootoutNext();
	int32 ShootTurn = 0, ShootPhase = 0, ShootGuess = 0, ShootIdx[2] = { 0, 0 }; float ShootT = 0.f; bool bShootSave = false, bShootDived = false;
	UPROPERTY() AFootiePlayer* ShootTaker = nullptr;
	UPROPERTY() AFootiePlayer* ShootKeeper = nullptr;
	int32 SavedDir[2] = { 1, -1 };
	struct FStatSnap { int32 Shots = 0, OnTarget = 0; };
	FStatSnap ShotSnap[2];
	TArray<AFootiePlayer*> AllPlayers() const;

	FFootieInput Input;
	TArray<FVector> Path; float PathTimer = 0.f, AiTimer = 0.f, Accum = 0.f, StateTime = 0.f;
	int32 LastTouchTeam = 0;
	EFootieRestart RestartType = EFootieRestart::Kickoff; int32 RestartTeam = 0; FVector2D RestartSpot; float RestartTime = 0.f;
	UPROPERTY() AFootiePlayer* Taker = nullptr;
	TSet<AFootiePlayer*> OffsideSet; int32 OffsideTeam = -1;
	struct FPassInfo { int32 Team = -1; AFootiePlayer* To = nullptr; AFootiePlayer* From = nullptr; FVector2D Target = FVector2D::ZeroVector; double At = 0.0; float Speed = 0.f; int32 Kind = 0; } PassInfo;
	AFootiePlayer* ThrowInBy = nullptr; // a throw-in nobody else has touched yet: it cannot score directly
	void SnapshotOffside(int32 Team, AFootiePlayer* Kicker);
	bool CallOffside(AFootiePlayer* P);   // P plays the ball from an offside position: whistle, free kick
	void ApplyTeamColors();             // stadium seats, LED ribbon and fans in the colours of the clubs actually playing
	TWeakObjectPtr<AFootiePlayer> LastPasser; double LastPassAt = -10.0;
	// give-and-go: the passer bursts into space and the next pass from whoever he found goes back into his path
	TWeakObjectPtr<AFootiePlayer> OneTwoRunner; double OneTwoUntil = 0.0;
	// a run called by the man on the ball: that teammate attacks the space behind for a few seconds
	TWeakObjectPtr<AFootiePlayer> CalledRunner; double CalledRunUntil = 0.0;
	bool OneTwoLive(int32 Team) const;
	void BodyContact();
	bool ReturnOneTwo(AFootiePlayer* P, bool bThrough);  // P plays it back into the runner's path
	void CallRun(AFootiePlayer* P, const FVector2D& Dir);
	TFunction<void()> Pending; float PendingAt = 0.f;
	int32 CamMode = 0; FVector CamFocus = FVector::ZeroVector; bool bCamInit = false;
	int32 LastScorerTeam = 0;
	UPROPERTY() AFootiePlayer* LastKicker = nullptr;
	double LastKickTime = -10.0;
	struct FShotInfo { int32 Team = -1; double At = -10.0; } LastShot;
	TMap<AFootiePlayer*, double> BlockUntil;
	TMap<AFootiePlayer*, FVector2D> ChasePoint;
	UPROPERTY() TArray<AFootiePlayer*> Celebrators;
	FVector2D CelebrateSpot = FVector2D::ZeroVector;
	float AiSpeed() const { return 0.9f + 0.13f * Difficulty; }
	int32 TeamIndex(const FFootieTeam& T) const { return &T == &Teams[0] ? 0 : 1; }
	void Teleport(AFootiePlayer* P, const FVector2D& At, float YawRad);
	void PlaceTeam(FFootieTeam& T, int32 Phase, bool bOwnHalf, bool bKicking, bool bTeleport = true);
	void HalfTime();
	void FullTime();
	void SecondHalf();
	double Now() const;
	void Celebrate(float Dt);
};
