#include "FootieMatch.h"
#include "FootieBall.h"
#include "FootiePlayer.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/SpotLight.h"
#include "Sound/SoundBase.h"
#include "FootieTeams.h"
#include "Components/TextRenderComponent.h"
#include "ProceduralMeshComponent.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Blueprint.h"
#include "FootiePitchFX.h"
#include "FootieBigScreen.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "GameFramework/GameUserSettings.h"
#include "Misc/CommandLine.h"
#include "RenderTimer.h"
#include "DynamicRHI.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#include "FootieStadium.h"
#include "AnimToTextureDataAsset.h"
#include "FootieNet.h"

using namespace Footie;

static constexpr float SimDt = 1.f / 120.f;
static float Rnd(float A, float B) { return FMath::FRandRange(A, B); }
static float Gauss() { return (FMath::FRand() + FMath::FRand() + FMath::FRand() - 1.5f) / 0.5f; }
static FVector2D Dir2(float Yaw) { return FVector2D(FMath::Cos(Yaw), FMath::Sin(Yaw)); }
static float YawOf(const FVector2D& V) { return FMath::Atan2(V.Y, V.X); }
static FVector2D XY(const FVector& V) { return FVector2D(V.X, V.Y); }

AFootieMatch::AFootieMatch()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	// defaults: the retargeted mocap and generated sounds, where the setup scripts put them
	auto Anim = [](const TCHAR* N) { return TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(FString::Printf(TEXT("/Game/Mocap/Mannequin/%s.%s"), N, N))); };
	KickPass = Anim(TEXT("A_Kick_Pass")); KickShot = Anim(TEXT("A_Kick_Shot")); KickPower = Anim(TEXT("A_Kick_Power"));
	KickCross = Anim(TEXT("A_Kick_Cross")); KickThrough = Anim(TEXT("A_Kick_Through")); KickClear = Anim(TEXT("A_Kick_Clear"));
	HeaderAnim = Anim(TEXT("A_Jump_Header"));
	DiveAnim = Anim(TEXT("A_GK_Dive"));
	GKSetAnim = Anim(TEXT("A_GK_Set")); GKDiveHighAnim = Anim(TEXT("A_GK_DiveHigh")); GKDiveLowAnim = Anim(TEXT("A_GK_DiveLow"));
	GKCatchChestAnim = Anim(TEXT("A_GK_CatchChest")); GKCatchHighAnim = Anim(TEXT("A_GK_CatchHigh")); GKScoopAnim = Anim(TEXT("A_GK_Scoop"));
	NetMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Footie/Stadium/M_Net.M_Net")));
	PlayerAppearanceFolder.Path = TEXT("/Game/Footie/MetaHumans/Players");
	KeeperAppearanceFolder.Path = TEXT("/Game/Footie/MetaHumans/Keepers");
	auto Snd = [](const TCHAR* N) { return TSoftObjectPtr<USoundBase>(FSoftObjectPath(FString::Printf(TEXT("/Game/Footie/Audio/%s.%s"), N, N))); };
	CrowdLoop = Snd(TEXT("S_Crowd")); RoarSound = Snd(TEXT("S_Roar")); OohSound = Snd(TEXT("S_Ooh")); BooSound = Snd(TEXT("S_Boo"));
	WhistleSound = Snd(TEXT("S_Whistle")); WhistleLongSound = Snd(TEXT("S_WhistleLong")); WhistleEndSound = Snd(TEXT("S_WhistleEnd"));
	KickSound = Snd(TEXT("S_Kick")); KickHardSound = Snd(TEXT("S_KickHard")); NetSound = Snd(TEXT("S_Net")); PostSound = Snd(TEXT("S_Post"));
	auto Crowd = [](const TCHAR* N) { return FSoftObjectPath(FString::Printf(TEXT("/Game/Footie/Crowd/%s.%s"), N, N)); };
	for (const TCHAR* N : { TEXT("SM_Fan_Idle0"), TEXT("SM_Fan_Idle1"), TEXT("SM_Fan_Idle2"), TEXT("SM_Fan_Idle3") }) CrowdIdleMeshes.Add(TSoftObjectPtr<UStaticMesh>(Crowd(N)));
	CrowdCheerMesh = TSoftObjectPtr<UStaticMesh>(Crowd(TEXT("SM_Fan_Cheer")));
	CrowdShirtMaterial = TSoftObjectPtr<UMaterialInterface>(Crowd(TEXT("M_CrowdShirt")));
	CrowdSecondMaterial = TSoftObjectPtr<UMaterialInterface>(Crowd(TEXT("M_CrowdSecond")));
	FanMesh = TSoftObjectPtr<UStaticMesh>(Crowd(TEXT("SM_FanAnim")));
	FanMaterial = TSoftObjectPtr<UMaterialInterface>(Crowd(TEXT("MI_FanAnim")));
	FanAnims = TSoftObjectPtr<UAnimToTextureDataAsset>(Crowd(TEXT("DA_FanAnim")));
}

const TCHAR* AFootieMatch::DiffName(int32 I) { static const TCHAR* N[] = { TEXT("Amateur"), TEXT("Pro"), TEXT("World Class") }; return N[FMath::Clamp(I, 0, 2)]; }
int32 AFootieMatch::LenMinutes(int32 I) { static const int32 M[] = { 4, 6, 8, 10, 12 }; return M[FMath::Clamp(I, 0, 4)]; }

void AFootieMatch::Sfx(const TSoftObjectPtr<USoundBase>& S, float Vol, float Pitch)
{
	if (S.IsNull() || Volume <= 0.f) return;
	if (USoundBase* Snd = S.LoadSynchronous()) UGameplayStatics::PlaySound2D(this, Snd, Vol * Volume, Pitch);
}

double AFootieMatch::Now() const { return GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0; }

// ====================================================================== coordinates
FVector2D AFootieMatch::WorldDirToPitch(const FVector& W) const
{
	const FVector L = PitchToWorld.InverseTransformVectorNoScale(W);
	return FVector2D(L.X, L.Y).GetSafeNormal();
}
FVector AFootieMatch::PitchDirToWorld(const FVector2D& P) const { return PitchToWorld.TransformVectorNoScale(FVector(P.X, P.Y, 0)); }
float AFootieMatch::PitchYawToWorldYaw(float R) const { return FMath::RadiansToDegrees(R) + PitchToWorld.Rotator().Yaw; }
AFootiePlayer* AFootieMatch::BallHolder() const { return Ball ? Ball->Holder : nullptr; }

UAnimSequenceBase* AFootieMatch::KickAnimFor(EFootieKick K, bool bLeft) const
{
	const TSoftObjectPtr<UAnimSequenceBase>* S = &KickPass;
	switch (K)
	{
	case EFootieKick::Shot: S = &KickShot; break;
	case EFootieKick::Power: S = &KickPower; break;
	case EFootieKick::Cross: S = &KickCross; break;
	case EFootieKick::Through: S = &KickThrough; break;
	case EFootieKick::Clear: case EFootieKick::Tackle: S = &KickClear; break;
	default: break;
	}
	UAnimSequenceBase* A = S->IsNull() ? nullptr : S->LoadSynchronous();
	if (!A) A = KickPass.IsNull() ? nullptr : KickPass.LoadSynchronous();
	if (A && bLeft)
	{
		const FString Pkg = FPaths::GetPath(A->GetPathName()), N = A->GetName() + TEXT("_L");
		if (UAnimSequenceBase* L = LoadObject<UAnimSequenceBase>(nullptr, *FString::Printf(TEXT("%s/%s.%s"), *Pkg, *N, *N), nullptr, LOAD_NoWarn | LOAD_Quiet)) return L;
	}
	return A;
}

UAnimSequenceBase* AFootieMatch::DiveAnimation(float Height) const
{
	if (UAnimSequenceBase* A = LoadAnim(Height > 0.45f ? GKDiveHighAnim : GKDiveLowAnim)) return A;
	return LoadAnim(DiveAnim);
}

FVector2D AFootieMatch::MeshToPitch(const AFootiePlayer* P, const FVector& MeshCm) const
{
	const FVector W = P->GetMesh()->GetComponentTransform().TransformPositionNoScale(MeshCm);
	return XY(PitchToWorld.InverseTransformPosition(W) / 100.f);
}

FVector2D AFootieMatch::FootPitch(const AFootiePlayer* P, bool bLeft) const
{
	return XY(PitchToWorld.InverseTransformPosition(P->GetMesh()->GetSocketLocation(bLeft ? FName("ball_l") : FName("ball_r"))) / 100.f);
}

bool AFootieMatch::KickWithLeft(const AFootiePlayer* P, const FVector2D& Target) const
{
	if (!P) return false;
	const FVector2D Fw = P->Forward(), Dir = (Target - P->Pos).GetSafeNormal();
	const float Side = Fw.X * Dir.Y - Fw.Y * Dir.X; // > 0: to the player's left (same rule as the weak-foot penalty)
	return FMath::Abs(Side) > 0.35f ? Side > 0.f : P->Data.bLeftFooted;
}

TArray<AFootiePlayer*> AFootieMatch::AllPlayers() const
{
	TArray<AFootiePlayer*> Out; Out.Append(Teams[0].Players); Out.Append(Teams[1].Players); return Out;
}

// ====================================================================== setup
void AFootieMatch::BeginPlay()
{
	Super::BeginPlay();
	// command line: -FootieWatch starts a CPU v CPU match straight away, -FootieBench=<s> measures it
	if (FParse::Param(FCommandLine::Get(), TEXT("FootieWatch"))) { bAutoplay = true; bShowMenu = false; }
	if (FParse::Value(FCommandLine::Get(), TEXT("FootieBench="), Bench.Dur)) { Bench.bOn = true; bAutoplay = true; bShowMenu = false; }
	{
		// the player's choice, else High: it holds 60 fps where Ultra does not on every machine
		int32 Q = 2;
		GConfig->GetInt(TEXT("Footie"), TEXT("GraphicsLevel"), Q, GGameUserSettingsIni);
		FParse::Value(FCommandLine::Get(), TEXT("FootieQuality="), Q);
		ApplyGraphics(FMath::Clamp(Q, 0, 3));
	}
	MenuHome = FMath::Clamp(HomeClub, 0, FootieTeams::Num() - 1);
	MenuAway = FMath::Clamp(AwayClub, 0, FootieTeams::Num() - 1);
	if (MenuAway == MenuHome) MenuAway = (MenuHome + 1) % FootieTeams::Num();
	MenuDiff = Difficulty < 0.45f ? 0 : Difficulty < 0.75f ? 1 : 2;
	MenuLen = MatchMinutes <= 5 ? 0 : MatchMinutes <= 7 ? 1 : MatchMinutes <= 9 ? 2 : MatchMinutes <= 11 ? 3 : 4;
	bMenuWatch = bAutoplay;
	if (Home.Players.Num() == 0) Home = FootieTeams::Get(MenuHome);
	if (Away.Players.Num() == 0) { Away = FootieTeams::Get(MenuAway); FootieTeams::ResolveKitClash(Home, Away); }
	PlacePitch();
	if (bBuildPitch) BuildPitch();
	if (bBuildStadium)
	{
		FActorSpawnParameters SSP; SSP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Stadium = GetWorld()->SpawnActor<AFootieStadium>(AFootieStadium::StaticClass(), PitchToWorld.GetLocation(), FRotator::ZeroRotator, SSP);
		if (Stadium) Stadium->Build(PitchToWorld, HalfL, HalfW, Home.Shirt, Away.Shirt);
	}
	if (bDressStadium) DressStadium();
	if (bCrowd) SpawnCrowd();

	FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Ball = GetWorld()->SpawnActor<AFootieBall>(AFootieBall::StaticClass(), PitchToWorldPos(FVector(0, 0, BallR)), FRotator::ZeroRotator, SP);

	BroadcastCam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), PitchToWorldPos(FVector(0, -60, 20)), FRotator::ZeroRotator, SP);
	if (BroadcastCam) BroadcastCam->GetCameraComponent()->SetConstraintAspectRatio(false);
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0)) PC->SetViewTarget(BroadcastCam);

	if (!CrowdLoop.IsNull())
		if (USoundBase* S = CrowdLoop.LoadSynchronous())
			CrowdAudio = UGameplayStatics::SpawnSound2D(this, S, 0.35f * Volume, 1.f, 0.f, nullptr, false, false);

	Path.Reset();
	Career = FootieComp::Load();
	if (bShowMenu && !bAutoplay) { State = EFootieState::Menu; StateTime = 0; MenuRow = MenuMenuIndex(MR_Go); }
	else StartMatch();
}

void AFootieMatch::EndPlay(const EEndPlayReason::Type Reason)
{
	if (State == EFootieState::Replay) UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
	if (IsCompetitionLive()) Forfeit(); // closing the game mid-match is no escape either
	if (CrowdAudio) CrowdAudio->Stop();
	Super::EndPlay(Reason);
}

void AFootieMatch::DestroyTeams()
{
	for (AFootiePlayer* P : AllPlayers()) if (P) P->Destroy();
	Teams[0].Players.Reset(); Teams[1].Players.Reset();
	Controlled = nullptr; Taker = nullptr; LastKicker = nullptr; Celebrators.Reset();
	BlockUntil.Reset(); ChasePoint.Reset(); OffsideSet.Reset(); OffsideTeam = -1; PassInfo = FPassInfo(); Pending = nullptr; ThrowInBy = nullptr;
	if (Ball) { Ball->Holder = nullptr; Ball->LastTouch = nullptr; }
}

void AFootieMatch::StartMatch()
{
	if (State == EFootieState::Replay) UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
	bResultPending = false;
	DestroyTeams();
	SpawnTeams();
	ApplyTeamColors();
	Clock = 0.f; Half = 1; Added = FMath::FRandRange(1.f, 3.f);
	Frames.Reset(); AnimEvents.Reset(); RecordAcc = 0; LastShot = FShotInfo();
	Lower.Reset(); LowerTime = 0; Banner.Reset(); BannerTime = 0; PanelRow = 0; Excite = 0.4f;
	ShootRes[0].Reset(); ShootRes[1].Reset(); ShootWinner = -1; Potm.Reset(); CompResult.Reset(); LastPasser = nullptr; DuelTimer.Reset();
	Kickoff(0);
	Say(FString::Printf(TEXT("%s (%s) against %s (%s). We're under way!"), *Teams[0].Def.Name, Footie::TacticName(Teams[0].Def.Tactic),
		*Teams[1].Def.Name, Footie::TacticName(Teams[1].Def.Tactic)), 5.f);
	Flash(FString::Printf(TEXT("%s  v  %s"), *Teams[0].Def.Name, *Teams[1].Def.Name), 2.5f);
}

void AFootieMatch::RestartMatch()
{
	if (Mode == EFootieMode::Exhibition) { Home = FootieTeams::Get(MenuHome); Away = FootieTeams::Get(MenuAway); FootieTeams::ResolveKitClash(Home, Away); if (MenuTactic >= 0) Home.Tactic = (EFootieTactic)MenuTactic; StartMatch(); }
	else { Forfeit(); StartCompetitionMatch(); } // no replaying a league or cup game until it goes your way
}

const TCHAR* AFootieMatch::AssistName(int32 I) { static const TCHAR* N[] = { TEXT("Assisted"), TEXT("Semi-assisted"), TEXT("Manual") }; return N[FMath::Clamp(I, 0, 2)]; }

void AFootieMatch::StartCompetitionMatch()
{
	if (!Career) Career = FootieComp::Load();
	if (Mode == EFootieMode::League)
	{
		if (!Career->bLeagueActive || FootieComp::NextUserFixture(Career) == INDEX_NONE) { if (Career->Fixtures.Num()) Career->Season++; FootieComp::NewLeague(Career, MenuHome); }
		CompFixture = FootieComp::NextUserFixture(Career);
		const FFootieFixture& F = Career->Fixtures[CompFixture];
		Home = FootieTeams::Get(F.Home); Away = FootieTeams::Get(F.Away);
		UserTeam = F.Home == Career->UserClub ? 0 : 1;
	}
	else
	{
		if (!Career->bCupActive || FootieComp::CupOpponent(Career) == INDEX_NONE) FootieComp::NewCup(Career, MenuHome);
		Home = FootieTeams::Get(Career->UserClub); Away = FootieTeams::Get(FootieComp::CupOpponent(Career));
		UserTeam = 0;
	}
	FootieTeams::ResolveKitClash(Home, Away);
	if (MenuTactic >= 0) (UserTeam == 0 ? Home : Away).Tactic = (EFootieTactic)MenuTactic;
	FootieComp::Save(Career);
	StartMatch();
	bResultPending = true;
}

void AFootieMatch::Forfeit()
{
	if (!IsCompetitionLive()) return;
	// abandoned: a 3-0 defeat, or the real scoreline if that was already worse
	const int32 U = UserTeam, O = 1 - UserTeam;
	if (Teams[O].Score - Teams[U].Score < 3) { Teams[U].Score = 0; Teams[O].Score = 3; }
	ShootWinner = -1;
	RecordResult();
	CompResult = TEXT("Match abandoned: recorded as a defeat. ") + CompResult;
	UE_LOG(LogTemp, Log, TEXT("Footie: competition match abandoned, recorded as a defeat"));
}

void AFootieMatch::RecordResult()
{
	bResultPending = false;
	if (!Career || Mode == EFootieMode::Exhibition) return;
	const int32 U = UserTeam, O = 1 - UserTeam;
	if (Mode == EFootieMode::League && CompFixture != INDEX_NONE)
	{
		FootieComp::RecordLeague(Career, CompFixture, Teams[0].Score, Teams[1].Score);
		CompFixture = INDEX_NONE;
		const TArray<FFootieTableRow> Tb = FootieComp::Table(Career);
		int32 Pos = 0; for (int32 i = 0; i < Tb.Num(); ++i) if (Tb[i].Club == Career->UserClub) Pos = i;
		static const TCHAR* Ord[] = { TEXT("1st"), TEXT("2nd"), TEXT("3rd"), TEXT("4th"), TEXT("5th"), TEXT("6th") };
		const bool bDone = FootieComp::NextUserFixture(Career) == INDEX_NONE;
		CompResult = bDone ? (Pos == 0 ? FString(TEXT("CHAMPIONS! The league title is yours.")) : FString::Printf(TEXT("Season over: finished %s."), Ord[FMath::Min(Pos, 5)]))
			: FString::Printf(TEXT("League: %s with %d points"), Ord[FMath::Min(Pos, 5)], Tb[Pos].Pts());
	}
	else if (Mode == EFootieMode::Cup)
	{
		const bool bWon = Teams[U].Score > Teams[O].Score || (Teams[U].Score == Teams[O].Score && ShootWinner == U);
		const int32 Stage = Career->CupStage;
		FootieComp::RecordCup(Career, bWon, FString::Printf(TEXT("%s %d - %d %s%s"), *Teams[0].Def.Short, Teams[0].Score, Teams[1].Score, *Teams[1].Def.Short,
			ShootWinner >= 0 ? *FString::Printf(TEXT(" (%s on pens)"), *Teams[ShootWinner].Def.Short) : TEXT("")));
		CompResult = !bWon ? FString(TEXT("Knocked out of the cup.")) : Stage == 0 ? FString(TEXT("Through to the cup final!")) : FString(TEXT("CUP WINNERS!"));
	}
	FootieComp::Save(Career);
}

void AFootieMatch::QuitToMenu()
{
	if (State == EFootieState::Replay) UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
	Forfeit();
	DestroyTeams();
	if (Ball) Ball->Place(0, 0);
	State = EFootieState::Menu; StateTime = 0; MenuRow = FMath::Max(0, MenuRows().IndexOfByKey((int32)MR_Go)); Banner.Reset(); Lower.Reset();
}

TArray<FString> AFootieMatch::PanelOptions() const
{
	if (State == EFootieState::HalfTime) return { TEXT("Second half"), IsCompetitionLive() ? TEXT("Forfeit and quit (counts as a defeat)") : TEXT("Quit to menu") };
	if (State == EFootieState::FullTime && Mode != EFootieMode::Exhibition) return { TEXT("Continue"), TEXT("Quit game") };
	if (State == EFootieState::FullTime) return { TEXT("Rematch"), TEXT("New match"), TEXT("Quit game") };
	return {};
}

void AFootieMatch::MenuInput(const FFootieMenuInput& In)
{
	if (State == EFootieState::Replay) { if (In.bConfirm || In.bBack) EndReplay(); return; }
	if (State == EFootieState::HalfTime || State == EFootieState::FullTime)
	{
		if (StateTime < 1.5f) return; // let the whistle and banner land first
		const int32 N = PanelOptions().Num();
		PanelRow = (PanelRow + In.Up + N) % N;
		if (!In.bConfirm) return;
		APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
		if (State == EFootieState::HalfTime) { if (PanelRow == 0) SecondHalf(); else QuitToMenu(); }
		else if (Mode != EFootieMode::Exhibition) { if (PanelRow == 0) QuitToMenu(); else UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, false); }
		else if (PanelRow == 0) RestartMatch();
		else if (PanelRow == 1) QuitToMenu();
		else UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, false);
		PanelRow = 0;
		return;
	}
	if (State != EFootieState::Menu) return;
	if (bShowSquad)
	{
		// the squad sheet: left / right flips between the two clubs, anything else closes it
		if (In.Side) SquadSide = 1 - SquadSide;
		if (In.bConfirm || In.bBack || In.Up) bShowSquad = false;
		return;
	}
	const TArray<int32> Rows = MenuRows();
	MenuRow = (FMath::Clamp(MenuRow, 0, Rows.Num() - 1) + In.Up + Rows.Num()) % Rows.Num();
	const int32 Row = Rows[MenuRow];
	const int32 NC = FootieTeams::Num();
	const bool bExh = MenuMode == EFootieMode::Exhibition;
	if (In.Side)
	{
		switch (Row)
		{
		case MR_Mode: MenuMode = (EFootieMode)(((int32)MenuMode + In.Side + (int32)EFootieMode::Count) % (int32)EFootieMode::Count); MenuRow = MenuMenuIndex(MR_Mode); break;
		case MR_Home: do MenuHome = (MenuHome + In.Side + NC) % NC; while (bExh && MenuHome == MenuAway); break;
		case MR_Away: do MenuAway = (MenuAway + In.Side + NC) % NC; while (MenuAway == MenuHome); break;
		case MR_Tactic: MenuTactic = (MenuTactic + 1 + In.Side + (int32)EFootieTactic::Count + 1) % ((int32)EFootieTactic::Count + 1) - 1; break;
		case MR_Diff: MenuDiff = (MenuDiff + In.Side + 3) % 3; break;
		case MR_Len: MenuLen = (MenuLen + In.Side + 5) % 5; break;
		case MR_Assist: PassAssist = (PassAssist + In.Side + 3) % 3; break;
		case MR_Watch: bMenuWatch = !bMenuWatch; break;
		case MR_Graphics: ApplyGraphics((GraphicsLevel + In.Side + 4) % 4); break;
		default: break;
		}
	}
	if (!In.bConfirm) return;
	static const float Diffs[] = { 0.35f, 0.6f, 0.88f };
	switch (Row)
	{
	case MR_Quit: UKismetSystemLibrary::QuitGame(this, UGameplayStatics::GetPlayerController(this, 0), EQuitPreference::Quit, false); return;
	case MR_Squad: bShowSquad = true; SquadSide = 0; return;
	case MR_Reset:
		if (!Career) Career = FootieComp::Load();
		if (MenuMode == EFootieMode::League) { if (Career->Fixtures.Num()) Career->Season++; FootieComp::NewLeague(Career, MenuHome); } else FootieComp::NewCup(Career, MenuHome);
		FootieComp::Save(Career); return;
	case MR_Go:
		Difficulty = Diffs[MenuDiff]; MatchMinutes = LenMinutes(MenuLen); bAutoplay = bMenuWatch; Mode = MenuMode;
		if (Mode == EFootieMode::Exhibition) { UserTeam = 0; CompFixture = INDEX_NONE; Home = FootieTeams::Get(MenuHome); Away = FootieTeams::Get(MenuAway); FootieTeams::ResolveKitClash(Home, Away);
			if (MenuTactic >= 0) Home.Tactic = (EFootieTactic)MenuTactic; StartMatch(); }
		else StartCompetitionMatch();
		return;
	default: MenuRow = MenuMenuIndex(MR_Go); return;
	}
}

TArray<int32> AFootieMatch::MenuRows() const
{
	if (MenuMode == EFootieMode::Exhibition) return { MR_Mode, MR_Home, MR_Away, MR_Tactic, MR_Diff, MR_Len, MR_Assist, MR_Watch, MR_Graphics, MR_Squad, MR_Go, MR_Quit };
	return { MR_Mode, MR_Home, MR_Tactic, MR_Diff, MR_Len, MR_Assist, MR_Watch, MR_Graphics, MR_Squad, MR_Go, MR_Reset, MR_Quit };
}

FString AFootieMatch::MenuValue(int32 Row) const
{
	static const TCHAR* ModeN[] = { TEXT("Exhibition"), TEXT("League season"), TEXT("Cup") };
	const FFootieTeamDef H = FootieTeams::Get(MenuHome), A = FootieTeams::Get(MenuAway);
	switch (Row)
	{
	case MR_Mode: return ModeN[(int32)MenuMode];
	case MR_Home:
	{
		FString V = FString::Printf(TEXT("%s   (%s, OVR %d)"), *H.Name, *H.Formation, H.Ovr);
		const bool bActive = Career && ((MenuMode == EFootieMode::League && Career->bLeagueActive) || (MenuMode == EFootieMode::Cup && Career->bCupActive));
		if (MenuMode != EFootieMode::Exhibition && bActive && Career->UserClub != MenuHome) V += TEXT("   (new season / cup to switch)");
		return V;
	}
	case MR_Away: return FString::Printf(TEXT("%s   (%s, OVR %d)"), *A.Name, *A.Formation, A.Ovr);
	case MR_Tactic: return MenuTactic < 0 ? FString::Printf(TEXT("Club default (%s)"), Footie::TacticName(H.Tactic)) : FString(Footie::TacticName((EFootieTactic)MenuTactic));
	case MR_Diff: return DiffName(MenuDiff);
	case MR_Len: return FString::Printf(TEXT("%d min"), LenMinutes(MenuLen));
	case MR_Assist: return AssistName(PassAssist);
	case MR_Watch: return bMenuWatch ? TEXT("Watch: CPU vs CPU") : TEXT("Play");
	case MR_Squad: return TEXT("View squads, roles and playstyles");
	case MR_Graphics: return GraphicsName(GraphicsLevel);
	default: return TEXT("");
	}
}

int32 AFootieMatch::MenuMenuIndex(int32 Row) const { return FMath::Max(0, MenuRows().IndexOfByKey(Row)); }

void AFootieMatch::PlacePitch()
{
	FVector O = GetActorLocation();
	const float Yaw = GetActorRotation().Yaw;
	if (bSnapToGround)
	{
		// highest ground point under the pitch + run-off, so the surface never pokes through
		const FTransform Probe(FRotator(0, Yaw, 0), O);
		float Best = -1e9f; bool bAny = false;
		FCollisionQueryParams Q(TEXT("FootiePitch"), false, this);
		for (int32 ix = -4; ix <= 4; ++ix) for (int32 iy = -3; iy <= 3; ++iy)
		{
			const FVector P = Probe.TransformPosition(FVector(ix * 1450.f, iy * 1250.f, 0));
			FHitResult H;
			if (GetWorld()->LineTraceSingleByChannel(H, P + FVector(0, 0, 200000), P - FVector(0, 0, 200000), ECC_Visibility, Q))
			{ Best = FMath::Max(Best, H.ImpactPoint.Z); bAny = true; }
		}
		if (bAny) O.Z = Best + PitchLift;
	}
	PitchToWorld = FTransform(FRotator(0, Yaw, 0), O);
}

AActor* AFootieMatch::SpawnBox(const FVector& C, const FVector& SizeM, const FLinearColor& Color, float YawDeg, bool bCylinder, float PitchDeg)
{
	static UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	static UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FRotator R(PitchDeg, PitchToWorld.Rotator().Yaw + YawDeg, 0);
	AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), PitchToWorldPos(C), R, SP);
	if (!A) return nullptr;
	UStaticMeshComponent* M = A->GetStaticMeshComponent();
	M->SetMobility(EComponentMobility::Movable);
	M->SetStaticMesh(bCylinder ? Cyl : Cube);
	A->SetActorScale3D(SizeM); // engine shapes are 1 m across
	M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (Base) { UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, A); MID->SetVectorParameterValue(TEXT("Color"), Color); M->SetMaterial(0, MID); }
	return A;
}

void AFootieMatch::BuildPitch()
{
	const FLinearColor White(0.85f, 0.85f, 0.85f);
	// playable slab (with collision) incl. run-off, then mowing stripes and lines on top
	bool bLiving = false;
	if (AActor* Slab = SpawnBox(FVector(0, 0, -0.25f), FVector(2 * HalfL + 16, 2 * HalfW + 14, 0.5f), GrassA * 0.85f))
	{
		UStaticMeshComponent* M = Cast<AStaticMeshActor>(Slab)->GetStaticMeshComponent();
		M->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		M->SetCollisionProfileName(TEXT("BlockAll"));
		// the living turf paints stripes, lines and wear itself; without its assets, fall back to coloured boxes
		FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		PitchFX = GetWorld()->SpawnActor<AFootiePitchFX>(AFootiePitchFX::StaticClass(), PitchToWorld, SP);
		bLiving = PitchFX && PitchFX->Init(this, M);
		if (!bLiving && PitchFX) { PitchFX->Destroy(); PitchFX = nullptr; }
	}
	if (bLiving) { for (int32 S = -1; S <= 1; S += 2) BuildGoal(S); return; }
	for (int32 i = 0; i < 20; ++i)
		SpawnBox(FVector(-HalfL + 5.25f * (i + 0.5f), 0, 0.002f), FVector(5.25f, 2 * HalfW, 0.004f), (i % 2) ? GrassA : GrassB);
	auto Line = [&](float X0, float Y0, float X1, float Y1)
	{
		const FVector2D A(X0, Y0), B(X1, Y1), D = B - A; const float Len = D.Size();
		SpawnBox(FVector((X0 + X1) / 2, (Y0 + Y1) / 2, 0.006f), FVector(Len + 0.12f, 0.12f, 0.004f), White, FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)));
	};
	auto Arc = [&](float CX, float CY, float R, float A0, float A1, int32 N)
	{
		for (int32 k = 0; k < N; ++k)
		{
			const float a = FMath::Lerp(A0, A1, float(k) / N), b = FMath::Lerp(A0, A1, float(k + 1) / N);
			Line(CX + R * FMath::Cos(a), CY + R * FMath::Sin(a), CX + R * FMath::Cos(b), CY + R * FMath::Sin(b));
		}
	};
	Line(-HalfL, -HalfW, HalfL, -HalfW); Line(-HalfL, HalfW, HalfL, HalfW); Line(-HalfL, -HalfW, -HalfL, HalfW); Line(HalfL, -HalfW, HalfL, HalfW);
	Line(0, -HalfW, 0, HalfW); Arc(0, 0, 9.15f, 0, 2 * PI, 48);
	SpawnBox(FVector(0, 0, 0.006f), FVector(0.3f, 0.3f, 0.004f), White, 0, true);
	for (int32 S = -1; S <= 1; S += 2)
	{
		const float G = S * HalfL, Bx = G - S * BoxDepth, Sx = G - S * 5.5f, Px = G - S * PenSpot;
		Line(G, -BoxHalfW, Bx, -BoxHalfW); Line(G, BoxHalfW, Bx, BoxHalfW); Line(Bx, -BoxHalfW, Bx, BoxHalfW);
		Line(G, -9.16f, Sx, -9.16f); Line(G, 9.16f, Sx, 9.16f); Line(Sx, -9.16f, Sx, 9.16f);
		SpawnBox(FVector(Px, 0, 0.006f), FVector(0.3f, 0.3f, 0.004f), White, 0, true);
		const float A = FMath::Acos((BoxDepth - PenSpot) / 9.15f);
		if (S > 0) Arc(Px, 0, 9.15f, PI - A, PI + A, 12); else Arc(Px, 0, 9.15f, -A, A, 12);
		BuildGoal(S);
	}
}

AActor* AFootieMatch::SpawnTube(const FVector& A, const FVector& B, float Radius, const FLinearColor& Color)
{
	// a round tube between two pitch-space points (engine cylinder is 1 m tall, 1 m across)
	const FVector Mid = (A + B) * 0.5f, D = B - A;
	AActor* T = SpawnBox(Mid, FVector(Radius * 2, Radius * 2, D.Size()), Color, 0, true);
	if (T) T->SetActorRotation(FRotationMatrix::MakeFromZ(PitchToWorld.TransformVectorNoScale(D.GetSafeNormal())).Rotator());
	return T;
}

void AFootieMatch::BuildGoal(int32 S)
{
	const float G = S * HalfL, GX = G + S * PostR, W = GoalHalfW + PostR;
	const FLinearColor Frame(0.95f, 0.95f, 0.95f), Stanchion(0.82f, 0.83f, 0.85f);
	// posts and crossbar: round, 12 cm, white
	for (float Y : { -W, W }) SpawnTube(FVector(GX, Y, 0), FVector(GX, Y, GoalH + PostR), PostR, Frame);
	SpawnTube(FVector(GX, -W - PostR, GoalH + PostR), FVector(GX, W + PostR, GoalH + PostR), PostR, Frame);
	// thin stanchions holding the net: roof rails, sloping back rails, ground frame
	const float R = 0.022f, XR = G + S * RoofDepth, XB = G + S * GoalDepth, H = GoalH + PostR;
	for (float Y : { -W, W })
	{
		SpawnTube(FVector(GX, Y, H), FVector(XR, Y, H), R, Stanchion);
		SpawnTube(FVector(XR, Y, H), FVector(XB, Y, 0.02f), R, Stanchion);
		SpawnTube(FVector(GX, Y, 0.02f), FVector(XB, Y, 0.02f), R, Stanchion);
	}
	SpawnTube(FVector(XR, -W, H), FVector(XR, W, H), R, Stanchion);
	SpawnTube(FVector(XB, -W, 0.02f), FVector(XB, W, 0.02f), R, Stanchion);

	// the net itself: roof, sloping back and two side panels as one see-through mesh
	UProceduralMeshComponent* Net = NewObject<UProceduralMeshComponent>(this);
	Net->SetupAttachment(RootComponent);
	Net->RegisterComponent();
	Net->SetWorldTransform(FTransform(PitchToWorld.GetRotation(), PitchToWorld.GetLocation()));
	Net->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Net->SetCastShadow(true);
	// a fine grid so the mesh can give and ripple when the ball hits it
	const float Z0 = 0.01f, NetW = GoalHalfW + 0.04f;
	TSharedPtr<FFootieNet> Sim = MakeShared<FFootieNet>();
	Sim->AddPanel(FVector(GX, -NetW, H - 0.03f), FVector(GX, NetW, H - 0.03f), FVector(XR, NetW, H - 0.03f), FVector(XR, -NetW, H - 0.03f), FVector(0, 0, 1)); // roof
	Sim->AddPanel(FVector(XR, -NetW, H - 0.03f), FVector(XR, NetW, H - 0.03f), FVector(XB, NetW, Z0), FVector(XB, -NetW, Z0), FVector(S * H, 0, FMath::Abs(XB - XR))); // back
	for (float Y : { -NetW, NetW })
		Sim->AddPanel(FVector(GX, Y, Z0), FVector(GX, Y, H - 0.03f), FVector(XR, Y, H - 0.03f), FVector(XB, Y, Z0), FVector(0, FMath::Sign(Y), 0));       // sides
	Sim->Build(Net);
	Nets[S > 0 ? 1 : 0] = Sim;
	UMaterialInterface* M = NetMaterial.IsNull() ? nullptr : NetMaterial.LoadSynchronous();
	if (!M)
	{
		static UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, this); MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.75f, 0.75f, 0.75f)); M = MID;
	}
	Net->SetMaterial(0, M);
}

void AFootieMatch::DressStadium()
{
	const FLinearColor Net(0.82f, 0.82f, 0.84f), Pole(0.9f, 0.9f, 0.9f);
	for (int32 S = -1; S <= 1; S += 2)
	{
		const float G = S * HalfL;
		// corner flags
		for (int32 T = -1; T <= 1; T += 2)
		{
			SpawnBox(FVector(G, T * HalfW, 0.75f), FVector(0.04f, 0.04f, 1.5f), Pole, 0, true);
			SpawnBox(FVector(G - S * 0.2f, T * HalfW, 1.36f), FVector(0.38f, 0.02f, 0.26f), FLinearColor(1.f, 0.75f, 0.02f));
		}
	}
	// advertising boards: touchlines and behind the goals (gap at the goal mouth), with sponsors facing the pitch
	auto AddBoard = [&](const FVector& C, const FVector& Size, const FVector2D& Facing)
	{
		AActor* A = SpawnBox(C, Size, FLinearColor::Black);
		if (!A) return;
		FBoard B; B.Slot = Boards.Num();
		B.Mat = Cast<UMaterialInstanceDynamic>(Cast<AStaticMeshActor>(A)->GetStaticMeshComponent()->GetMaterial(0));
		if (bSponsorBoards)
		{
			UTextRenderComponent* T = NewObject<UTextRenderComponent>(this);
			T->SetupAttachment(RootComponent);
			T->RegisterComponent();
			const FVector Face = PitchDirToWorld(Facing);
			T->SetWorldLocationAndRotation(PitchToWorldPos(C) + Face * (Size.GetMin() * 50.f + 1.5f), Face.Rotation());
			T->SetHorizontalAlignment(EHTA_Center); T->SetVerticalAlignment(EVRTA_TextCenter);
			T->SetWorldSize(46.f);
			T->SetCastShadow(false);
			B.Text = T;
		}
		Boards.Add(B);
		SetBoard(Boards.Last(), B.Slot);
	};
	for (int32 T = -1; T <= 1; T += 2)
		for (float X = -HalfL + 3; X < HalfL - 2; X += 6.f)
			AddBoard(FVector(X, T * (HalfW + 4.5f), 0.45f), FVector(5.9f, 0.08f, 0.9f), FVector2D(0, -T));
	for (int32 S = -1; S <= 1; S += 2)
		for (float Y = -HalfW + 3; Y < HalfW - 2; Y += 6.f)
			if (FMath::Abs(Y) > GoalHalfW + 3) AddBoard(FVector(S * (HalfL + 5.5f), Y, 0.45f), FVector(0.08f, 5.9f, 0.9f), FVector2D(-S, 0));
	// big screens on the far corners, at the top of the stands, turned to the centre spot
	if (bBigScreens && Stadium && Stadium->ScreenSpots.Num() >= 2 && LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Footie/Stadium/SM_BigScreen.SM_BigScreen")))
		for (int32 k = 0; k < 2; ++k)
		{
			const FTransform& X = Stadium->ScreenSpots[k];
			FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AFootieBigScreen* BS = GetWorld()->SpawnActor<AFootieBigScreen>(AFootieBigScreen::StaticClass(), X.GetLocation(), FRotator(0, X.Rotator().Yaw + 90.f, 0), SP))
			{
				BS->SetActorScale3D(FVector(0.9f)); // clears the roof trusses
				BS->Init(this, k == 1);
				BigScreens.Add(BS);
			}
		}
	else if (bBigScreens && LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Footie/Stadium/SM_BigScreen.SM_BigScreen")))
		for (int32 k = 0; k < 2; ++k)
		{
			const FVector2D Corner(k == 0 ? -HalfL : HalfL, HalfW), Dir = Corner.GetSafeNormal();
			const float PitchZ = PitchToWorld.GetLocation().Z;
			FVector2D Best = Corner + Dir * 25.f; float BestH = 0.f;
			FCollisionQueryParams Q(TEXT("FootieScreen"), false, this);
			for (float D = 10.f; D < CrowdRadius; D += 4.f)
			{
				const FVector2D P = Corner + Dir * D;
				const FVector W = PitchToWorldPos(FVector(P.X, P.Y, 0));
				FHitResult Hit;
				if (!GetWorld()->LineTraceSingleByObjectType(Hit, W + FVector(0, 0, 20000), W - FVector(0, 0, 20000), FCollisionObjectQueryParams(ECC_WorldStatic), Q)) continue;
				const float Hm = (Hit.ImpactPoint.Z - PitchZ) / 100.f;
				if (Hm > BestH) { BestH = Hm; Best = P; }
				if (Hm >= CrowdMaxHeight - 1.f) break; // the rim of the bowl
			}
			const FVector At = PitchToWorldPos(FVector(Best.X, Best.Y, BestH - 0.5f));
			const float Yaw = (PitchToWorldPos(FVector::ZeroVector) - At).GetSafeNormal2D().Rotation().Yaw + 90.f; // the face looks down local -Y
			FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AFootieBigScreen* BS = GetWorld()->SpawnActor<AFootieBigScreen>(AFootieBigScreen::StaticClass(), At, FRotator(0, Yaw, 0), SP))
			{
				BS->Init(this, k == 0);
				BigScreens.Add(BS);
			}
		}
	// floodlight towers at the corners, heads angled at the centre spot
	if (bFloodlights && !Stadium) // the stadium's roofs carry their own light strips
		for (int32 SX = -1; SX <= 1; SX += 2) for (int32 SY = -1; SY <= 1; SY += 2)
		{
			const FVector Base(SX * (HalfL + 20.f), SY * (HalfW + 22.f), 0.f);
			const float H = 38.f;
			SpawnBox(Base + FVector(0, 0, H / 2), FVector(0.9f, 0.9f, H), FLinearColor(0.35f, 0.36f, 0.38f), 0, true);
			const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(-Base.Y, -Base.X));
			SpawnBox(Base + FVector(0, 0, H + 1.6f), FVector(1.2f, 7.f, 3.6f), FLinearColor(0.92f, 0.92f, 0.86f), Yaw, false, -25.f);
			FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			const FVector WP = PitchToWorldPos(Base + FVector(0, 0, H + 1.f));
			if (ASpotLight* L = bFloodlightLamps ? GetWorld()->SpawnActor<ASpotLight>(ASpotLight::StaticClass(), WP, (PitchToWorldPos(FVector::ZeroVector) - WP).Rotation(), SP) : nullptr)
			{
				USpotLightComponent* C = L->SpotLightComponent;
				C->SetMobility(EComponentMobility::Movable);
				C->SetIntensityUnits(ELightUnits::Candelas);
				C->SetIntensity(4000.f); // subtle by day; the towers sit among the crowd
				C->SetAttenuationRadius(16000.f);
				C->SetOuterConeAngle(42.f); C->SetInnerConeAngle(30.f);
				C->SetLightColor(FLinearColor(0.95f, 0.97f, 1.f));
				C->SetCastShadows(false);
			}
		}
}

void AFootieMatch::SpawnCrowd()
{
	// Seats wherever the ground around the pitch rises CrowdMinHeight..CrowdMaxHeight above it on a
	// slope that faces the pitch: on a landscape bowl, its terraced sides.
	FCollisionQueryParams Q(TEXT("FootieCrowd"), false, this);
	const float PitchZ = PitchToWorld.GetLocation().Z, Step = CrowdSpacing, R = CrowdRadius;
	const FVector Centre = PitchToWorld.GetLocation();
	FRandomStream Rand(2601);
	struct FSeat { FVector At; float Ang; };
	TArray<FSeat> Seats;
	if (Stadium && Stadium->GetSeats().Num())
	{
		// fill the stadium: fewer towards the back of each tier
		const TArray<FFootieSeat>& All = Stadium->GetSeats();
		TArray<FVector> At; TArray<float> Yw; TArray<uint8> Sd;
		float Occupied = 0.f;
		for (const FFootieSeat& S : All) Occupied += (S.Tier == 0 ? 0.9f - 0.12f * S.Row01 : 0.8f - 0.25f * S.Row01);
		const float Cap = Occupied > MaxCrowd ? MaxCrowd / Occupied : 1.f;
		for (const FFootieSeat& S : All)
		{
			if (Rand.FRand() > (S.Tier == 0 ? 0.9f - 0.12f * S.Row01 : 0.8f - 0.25f * S.Row01) * Cap) continue;
			const FVector Fwd = FRotator(0, S.Yaw, 0).Vector();
			At.Add(S.At + Fwd * 26.f); Yw.Add(S.Yaw); Sd.Add(S.Stand);
		}
		if (SpawnAnimatedFans(At, Yw, Sd)) return;
		for (int32 i = 0; i < At.Num(); ++i)
		{
			const FVector L = PitchToWorld.InverseTransformPosition(At[i]);
			Seats.Add({ At[i], FMath::Atan2(float(L.Y), float(L.X)) });
		}
	}
	else
	for (float X = -R; X <= R; X += Step)
		for (float Y = -R; Y <= R; Y += Step)
		{
			if (FMath::Abs(X) < HalfL + 10 && FMath::Abs(Y) < HalfW + 10) continue;
			if (X * X + Y * Y > R * R) continue;
			const FVector P = PitchToWorldPos(FVector(X + Rand.FRandRange(-0.2f, 0.2f) * Step, Y + Rand.FRandRange(-0.2f, 0.2f) * Step, 0));
			FHitResult H;
			if (!GetWorld()->LineTraceSingleByChannel(H, FVector(P.X, P.Y, PitchZ + 20000.f), FVector(P.X, P.Y, PitchZ - 5000.f), ECC_Visibility, Q)) continue;
			const float Rise = (H.ImpactPoint.Z - PitchZ) / 100.f;
			if (Rise < CrowdMinHeight || Rise > CrowdMaxHeight) continue;
			const FVector ToPitch = (Centre - H.ImpactPoint).GetSafeNormal2D();
			if (H.ImpactNormal.Z > 0.985f || H.ImpactNormal.Z < 0.55f || FVector::DotProduct(H.ImpactNormal, ToPitch) < 0.08f) continue;
			Seats.Add({ H.ImpactPoint, FMath::Atan2(Y, X) });
		}
	const float Keep = Seats.Num() > MaxCrowd ? float(MaxCrowd) / Seats.Num() : 1.f;

	static UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	auto MakePart = [&](UStaticMesh* Mesh, int32 Sector, bool bCheer) -> UInstancedStaticMeshComponent*
	{
		UInstancedStaticMeshComponent* I = NewObject<UInstancedStaticMeshComponent>(this);
		I->SetupAttachment(RootComponent);
		I->SetStaticMesh(Mesh);
		I->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		I->SetCastShadow(false);
		I->SetMobility(EComponentMobility::Movable);
		I->RegisterComponent();
		CrowdParts.Add(I); CrowdPhase.Add(FMath::FRandRange(0.f, 6.28f)); CrowdSector.Add(Sector); CrowdIsCheer.Add(bCheer);
		return I;
	};
	const FLinearColor Shirts[] = { Home.Shirt, Away.Shirt, FLinearColor(0.75f, 0.75f, 0.75f), FLinearColor(0.03f, 0.03f, 0.035f) };
	const float Weights[] = { 0.42f, 0.28f, 0.12f, 0.18f };
	const FLinearColor Seconds[] = { FLinearColor(0.02f, 0.02f, 0.025f), FLinearColor(0.05f, 0.06f, 0.12f), FLinearColor(0.35f, 0.2f, 0.12f), FLinearColor(0.6f, 0.4f, 0.28f), FLinearColor(0.2f, 0.12f, 0.07f) };
	auto PickShirt = [&]() { float Pick = Rand.FRand(); int32 Part = 0; for (; Part < 3 && Pick > Weights[Part]; ++Part) Pick -= Weights[Part]; return Part; };

	// character crowd: posed mannequin meshes, 4 sectors x (idle variants + cheer)
	TArray<UStaticMesh*> Idle;
	for (const TSoftObjectPtr<UStaticMesh>& M : CrowdIdleMeshes) if (UStaticMesh* L = M.LoadSynchronous()) Idle.Add(L);
	UStaticMesh* Cheer = CrowdCheerMesh.LoadSynchronous();
	UMaterialInterface* MatA = CrowdShirtMaterial.LoadSynchronous(); UMaterialInterface* MatB = CrowdSecondMaterial.LoadSynchronous();
	int32 Count = 0;
	if (Idle.Num() && MatA && MatB)
	{
		bCharacterCrowd = true;
		constexpr int32 NumSectors = 6;
		TArray<UInstancedStaticMeshComponent*> IdleParts, CheerParts;
		for (int32 Sct = 0; Sct < NumSectors; ++Sct)
		{
			for (UStaticMesh* M : Idle) IdleParts.Add(MakePart(M, Sct, false));
			CheerParts.Add(Cheer ? MakePart(Cheer, Sct, true) : nullptr);
		}
		for (UInstancedStaticMeshComponent* I : CrowdParts)
		{
			I->SetNumCustomDataFloats(6);
			for (int32 m = 0; m < I->GetNumMaterials(); ++m) I->SetMaterial(m, m == 0 ? MatA : MatB);
			if (CrowdIsCheer[CrowdParts.IndexOfByKey(I)]) I->SetRelativeLocation(FVector(0, 0, -6000.f)); // parked until the crowd erupts
		}
		float Acc = 0.f;
		for (const FSeat& S : Seats)
		{
			Acc += Keep; if (Acc < 1.f) continue; Acc -= 1.f;
			const int32 Sct = FMath::Clamp(int32((S.Ang + PI) / (2 * PI) * NumSectors), 0, NumSectors - 1);
			const int32 V = Rand.RandRange(0, Idle.Num() - 1);
			// the mannequin faces +Y in its own space
			const float Yaw = (Centre - S.At).Rotation().Yaw - 90.f + Rand.FRandRange(-14.f, 14.f);
			const FTransform T(FRotator(0, Yaw, 0), S.At, FVector(Rand.FRandRange(0.92f, 1.06f)));
			const FLinearColor A = Shirts[PickShirt()], B = Seconds[Rand.RandRange(0, UE_ARRAY_COUNT(Seconds) - 1)];
			const TArray<float> Data = { A.R, A.G, A.B, B.R, B.G, B.B };
			UInstancedStaticMeshComponent* IP = IdleParts[Sct * Idle.Num() + V];
			IP->SetCustomData(IP->AddInstance(T, true), Data);
			if (UInstancedStaticMeshComponent* CP = CheerParts[Sct]) CP->SetCustomData(CP->AddInstance(T, true), Data);
			++Count;
		}
	}
	else
	{
		// fallback: block people in four colours, heads as smaller blocks
		static UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!Cube || !Base) return;
		const FLinearColor Skin(0.32f, 0.17f, 0.1f);
		for (int32 i = 0; i < 8; ++i)
		{
			UInstancedStaticMeshComponent* I = MakePart(Cube, -1, false); CrowdSector.Last() = -1;
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this); M->SetVectorParameterValue(TEXT("Color"), i < 4 ? Shirts[i] : Skin); I->SetMaterial(0, M);
			if (i >= 4) CrowdPhase[i] = CrowdPhase[i - 4];
		}
		float Acc = 0.f;
		for (const FSeat& S : Seats)
		{
			Acc += Keep; if (Acc < 1.f) continue; Acc -= 1.f;
			const int32 Part = PickShirt(); const float Tall = Rand.FRandRange(0.92f, 1.08f);
			const FRotator Face(0, (Centre - S.At).Rotation().Yaw, 0);
			CrowdParts[Part]->AddInstance(FTransform(Face, S.At + FVector(0, 0, 55.f * Tall), FVector(0.46f, 0.3f, 1.1f * Tall)), true);
			CrowdParts[4 + Part]->AddInstance(FTransform(Face, S.At + FVector(0, 0, 125.f * Tall), FVector(0.22f, 0.22f, 0.24f)), true);
			++Count;
		}
	}
	UE_LOG(LogTemp, Log, TEXT("Footie: %d spectators (%d terrace spots, %s)"), Count, Seats.Num(), bCharacterCrowd ? TEXT("characters") : TEXT("blocks"));
}

namespace
{
	// what a fan wears: their club's shirt (or shorts) colour, neutrals in everyday colours
	FLinearColor FanShirt(uint8 Side, uint8 Kit, const FFootieTeamDef& H, const FFootieTeamDef& A)
	{
		static const FLinearColor Neutral[] = { FLinearColor(0.02f, 0.02f, 0.025f), FLinearColor(0.7f, 0.7f, 0.7f), FLinearColor(0.12f, 0.13f, 0.16f), FLinearColor(0.25f, 0.05f, 0.04f), FLinearColor(0.05f, 0.12f, 0.06f) };
		if (Side == 2) return Neutral[Kit % UE_ARRAY_COUNT(Neutral)];
		const FFootieTeamDef& T = Side == 0 ? H : A;
		return Kit == 0 ? T.Shirt : T.Shorts;
	}
}

void AFootieMatch::ApplyTeamColors()
{
	const FFootieTeamDef& H = Teams[0].Def; const FFootieTeamDef& A = Teams[1].Def;
	if (Stadium) Stadium->SetTeams(H.Shirt, A.Shirt);
	if (!bAnimatedCrowd) return;
	for (const FFan& F : Fans)
	{
		if (!FanParts.IsValidIndex(F.Part)) continue;
		const FLinearColor S = FanShirt(F.Side, F.Kit, H, A);
		UInstancedStaticMeshComponent* I = FanParts[F.Part];
		I->SetCustomDataValue(F.Index, 4, S.R, false); I->SetCustomDataValue(F.Index, 5, S.G, false); I->SetCustomDataValue(F.Index, 6, S.B, false);
	}
	for (UInstancedStaticMeshComponent* I : FanParts) if (I) I->MarkRenderInstancesDirty();
}

bool AFootieMatch::SpawnAnimatedFans(const TArray<FVector>& At, const TArray<float>& Yaw, const TArray<uint8>& Stand)
{
	UStaticMesh* Mesh = FanMesh.LoadSynchronous();
	UMaterialInterface* Mat = FanMaterial.LoadSynchronous();
	UAnimToTextureDataAsset* DA = FanAnims.LoadSynchronous();
	if (!Mesh || !Mat || !DA || DA->Animations.Num() < FanNumActs) return false;
	FanClips.Reset();
	for (int32 i = 0; i < FanNumActs; ++i) FanClips.Add(FVector2f(DA->Animations[i].StartFrame, DA->Animations[i].EndFrame));
	FanSampleRate = DA->SampleRate;
	// one instanced mesh per twelfth of the ground, so the off-screen ones cull
	constexpr int32 NumParts = 12;
	const FVector C = PitchToWorld.GetLocation();
	for (int32 i = 0; i < NumParts; ++i)
	{
		UInstancedStaticMeshComponent* I = NewObject<UInstancedStaticMeshComponent>(this);
		I->SetupAttachment(RootComponent);
		I->SetStaticMesh(Mesh);
		for (int32 m = 0; m < FMath::Max(1, I->GetNumMaterials()); ++m) I->SetMaterial(m, Mat);
		I->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		I->SetCastShadow(false);
		I->SetMobility(EComponentMobility::Movable);
		I->SetNumCustomDataFloats(11);
		// 20 000 small movers: keep them out of GI, distance fields, ray tracing and decals
		I->bAffectDynamicIndirectLighting = false; I->bAffectDistanceFieldLighting = false; I->bReceivesDecals = false;
		I->SetVisibleInRayTracing(false); I->bEvaluateWorldPositionOffsetInRayTracing = false;
		I->RegisterComponent();
		FanParts.Add(I);
	}
	FRandomStream Rand(77);
	const FLinearColor Legs[] = { FLinearColor(0.02f, 0.025f, 0.05f), FLinearColor(0.015f, 0.015f, 0.015f), FLinearColor(0.12f, 0.1f, 0.07f), FLinearColor(0.05f, 0.07f, 0.13f) };
	TArray<TArray<FTransform>> Xf; Xf.SetNum(NumParts);
	TArray<TArray<float>> Data; Data.SetNum(NumParts);
	for (int32 i = 0; i < At.Num(); ++i)
	{
		const FVector D = At[i] - C;
		const float Ang = FMath::Atan2(float(D.Y), float(D.X));
		const int32 Part = FMath::Clamp(int32((Ang + PI) / (2 * PI) * NumParts), 0, NumParts - 1);
		FFan F; F.Part = Part; F.Index = Xf[Part].Num(); F.Seed = Rand.FRand();
		const float Pick = Rand.FRand();
		F.Side = Stand[i] == 2 ? (Pick < 0.88f ? 1 : 2) : (Pick < 0.74f ? 0 : Pick < 0.8f ? 1 : 2);
		F.Kit = F.Side == 2 ? uint8(Rand.RandRange(0, 4)) : uint8(Rand.FRand() < 0.8f ? 0 : 1);
		const FLinearColor Shirt = FanShirt(F.Side, F.Kit, Home, Away);
		const FLinearColor Leg = Legs[Rand.RandRange(0, 3)];
		const uint8 Act = Rand.FRand() < 0.5f ? FanIdle : FanIdle2;
		F.Act = Act; F.Until = Rand.FRandRange(1.f, 8.f);
		const FVector2f Clip = FanClips[Act];
		Data[Part].Append({ float(Rand.FRandRange(0.f, 20.f)), float(Rand.FRandRange(0.88f, 1.12f)), Clip.X, Clip.Y, Shirt.R, Shirt.G, Shirt.B, Leg.R, Leg.G, Leg.B, Rand.FRand() });
		// the baked mannequin faces +Y
		Xf[Part].Add(FTransform(FRotator(0, Yaw[i] - 90.f + Rand.FRandRange(-12.f, 12.f), 0), At[i], FVector(Rand.FRandRange(0.93f, 1.06f))));
		Fans.Add(F);
	}
	for (int32 p = 0; p < NumParts; ++p)
	{
		UInstancedStaticMeshComponent* I = FanParts[p];
		I->AddInstances(Xf[p], false, true);
		for (int32 k = 0; k < Xf[p].Num(); ++k) I->SetCustomData(k, TArrayView<const float>(Data[p].GetData() + k * 11, 11), false);
		I->MarkRenderStateDirty();
	}
	bAnimatedCrowd = true; bCharacterCrowd = true;
	UE_LOG(LogTemp, Log, TEXT("Footie: %d animated fans in the stadium"), Fans.Num());
	return true;
}

void AFootieMatch::SetFanAct(FFan& F, uint8 Act, float Seconds, bool bFromStart)
{
	if (!FanParts.IsValidIndex(F.Part) || !FanClips.IsValidIndex(Act)) return;
	F.Act = Act; F.Until = float(Now()) + Seconds;
	UInstancedStaticMeshComponent* I = FanParts[F.Part];
	const FVector2f Clip = FanClips[Act];
	const float Rate = Act == FanChant ? 1.f : 0.9f + 0.2f * F.Seed;
	// the material plays StartFrame + (Time * Rate + Offset) * SampleRate, looped: a reaction starts at its first frame
	// (give or take a few hundredths so the stand does not move as one); a chant is kept in step on purpose
	const float Offset = Act == FanChant ? 0.f : bFromStart ? -float(Now()) * Rate + F.Seed * 0.25f : F.Seed * 37.f;
	I->SetCustomDataValue(F.Index, 0, Offset, false);
	I->SetCustomDataValue(F.Index, 1, Rate, false);
	I->SetCustomDataValue(F.Index, 2, Clip.X, false);
	I->SetCustomDataValue(F.Index, 3, Clip.Y, false);
	FanDirty.Add(F.Part);
}

void AFootieMatch::CrowdReact(int32 Kind, int32 Team)
{
	if (!bAnimatedCrowd) return;
	for (FFan& F : Fans)
	{
		const float J = F.Seed;
		if (Kind == 0)
		{
			if (F.Side == Team) SetFanAct(F, FanCheer, 5.f + 3.f * J, true);
			else if (F.Side == 2) SetFanAct(F, FanClap, 3.f + 2.f * J, true);
			else SetFanAct(F, FanDespair, 3.f + 2.f * J, true);
		}
		else if (Kind == 1)
		{
			if (F.Side == Team) SetFanAct(F, FanDespair, 1.8f + 1.2f * J, true);
			else if (J < 0.25f) SetFanAct(F, FanClap, 1.5f, true);
		}
		else if (Kind == 2 && F.Side == Team && J < 0.8f) SetFanAct(F, FanBoo, 2.f + 1.5f * J, true);
	}
}

void AFootieMatch::UpdateCrowd(float Dt)
{
	CrowdTime += Dt;
	if (bAnimatedCrowd && Fans.Num())
	{
		// fans whose reaction is over go back to the mood of the match: idle, applause, and in-step chanting when it is tense
		const float Hype = FMath::Clamp((Excite - 0.45f) / 0.55f, 0.f, 1.f), T = float(Now());
		const int32 Budget = FMath::Min(Fans.Num(), 900);
		for (int32 k = 0; k < Budget; ++k)
		{
			FFan& F = Fans[FanCursor]; FanCursor = (FanCursor + 1) % Fans.Num();
			if (T < F.Until) continue;
			const float R = FMath::FRand();
			uint8 Act = R < 0.5f ? FanIdle : FanIdle2;
			if (R < 0.07f + 0.3f * Hype) Act = FanClap;
			else if (F.Side != 2 && R < 0.07f + 0.3f * Hype + 0.3f * Hype * Hype) Act = FanChant;
			SetFanAct(F, Act, FMath::FRandRange(4.f, 10.f), Act == FanClap);
		}
		// only the changed instances go to the GPU (a full render-state rebuild of 20 000 fans every frame cost ~20 ms)
		for (int32 P : FanDirty) if (FanParts.IsValidIndex(P)) FanParts[P]->MarkRenderInstancesDirty();
		FanDirty.Reset();
		if (CrowdAudio) CrowdAudio->SetVolumeMultiplier((0.28f + 0.72f * Excite) * Volume);
		return;
	}
	const float Hype = FMath::Clamp((Excite - 0.55f) / 0.45f, 0.f, 1.f);
	for (int32 i = 0; i < CrowdParts.Num(); ++i)
	{
		UInstancedStaticMeshComponent* C = CrowdParts[i]; if (!C) continue;
		if (!bCharacterCrowd)
		{
			const int32 G = i % 4; // heads (4..7) share their body group's bounce
			C->SetRelativeLocation(FVector(0, 0, Hype * 22.f * FMath::Max(0.f, FMath::Sin(CrowdTime * (7.f + G) + CrowdPhase[G]))));
			continue;
		}
		// sectors take turns between arms-up cheering (with a jump) and the idle poses: a ripple round the ground
		const int32 Sct = CrowdSector[i];
		const float Wave = FMath::Sin(CrowdTime * 3.4f - Sct * 1.05f);
		const bool bCheering = Hype > 0.35f && Wave > 0.f;
		float Z;
		if (CrowdIsCheer[i]) Z = bCheering ? Hype * 18.f * Wave : -6000.f;
		else Z = bCheering ? -6000.f : Hype * 6.f * FMath::Max(0.f, FMath::Sin(CrowdTime * 6.f + CrowdPhase[i]));
		if (!FMath::IsNearlyEqual(C->GetRelativeLocation().Z, Z, 0.5f)) C->SetRelativeLocation(FVector(0, 0, Z));
	}
	if (CrowdAudio) CrowdAudio->SetVolumeMultiplier((0.28f + 0.72f * Excite) * Volume);
}

void AFootieMatch::SpawnTeams()
{
	// character assets: user-set first, then UE5 Third Person mannequins
	TArray<USkeletalMesh*> Meshes;
	for (const TSoftObjectPtr<USkeletalMesh>& M : PlayerMeshes) if (USkeletalMesh* L = M.LoadSynchronous()) Meshes.Add(L);
	if (Meshes.Num() == 0)
		for (const TCHAR* AssetPath : { TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"), TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple"),
			TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny.SKM_Manny"), TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn.SKM_Quinn") })
			if (USkeletalMesh* L = LoadObject<USkeletalMesh>(nullptr, AssetPath)) Meshes.Add(L);
	UClass* AnimClass = PlayerAnimClass.IsNull() ? nullptr : PlayerAnimClass.LoadSynchronous();
	if (!AnimClass)
		for (const TCHAR* AssetPath : { TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C"), TEXT("/Game/Characters/Mannequins/Animations/ABP_Manny.ABP_Manny_C"),
			TEXT("/Game/Characters/Mannequins/Animations/ABP_Quinn.ABP_Quinn_C") })
			if ((AnimClass = LoadClass<UAnimInstance>(nullptr, AssetPath)) != nullptr) break;
	// motion matching: the sample's mannequin + motion graph, retargeted live onto a Manny that leads the MetaHuman
	USkeletalMesh* MMMesh = nullptr; USkeletalMesh* MMPose = nullptr; UClass* MMAnim = nullptr; UClass* MMRetarget = nullptr;
	if (bMotionMatching)
	{
		MMMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/UEFN_Mannequin/Meshes/SKM_UEFN_Mannequin.SKM_UEFN_Mannequin"));
		MMPose = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/UE5_Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
		MMAnim = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/Blueprints/SandboxCharacter_CMC_ABP.SandboxCharacter_CMC_ABP_C"));
		MMRetarget = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/Blueprints/RetargetedCharacters/ABP_GenericRetarget.ABP_GenericRetarget_C"));
		if (!MMMesh || !MMPose || !MMAnim || !MMRetarget)
		{
			UE_LOG(LogTemp, Warning, TEXT("Footie: Game Animation Sample assets not found, using the basic locomotion graph"));
			MMMesh = nullptr;
		}
	}
	if (Meshes.Num() == 0) UE_LOG(LogTemp, Warning, TEXT("Footie: no player mesh found. Add the Third Person content pack or set PlayerMeshes on the FootieMatch actor."));

	// character Blueprints (built MetaHumans) to dress the players in
	auto FindAppearances = [](const FString& Folder)
	{
		TArray<UClass*> Out;
		if (Folder.IsEmpty()) return Out;
		IAssetRegistry& AR = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get();
		TArray<FAssetData> Found;
		AR.GetAssetsByPath(FName(*Folder), Found, true);
		for (const FAssetData& A : Found)
		{
			const FString Name = A.AssetName.ToString();
			if (!Name.StartsWith(TEXT("BP_"))) continue;
			const FString ClassPath = A.GetObjectPathString() + TEXT("_C");
			if (UClass* C = LoadClass<AActor>(nullptr, *ClassPath)) Out.Add(C);
		}
		Out.Sort([](const UClass& X, const UClass& Y) { return X.GetName() < Y.GetName(); });
		return Out;
	};
	OutfieldLooks = FindAppearances(PlayerAppearanceFolder.Path); KeeperLooks = FindAppearances(KeeperAppearanceFolder.Path);
	if (OutfieldLooks.Num()) UE_LOG(LogTemp, Log, TEXT("Footie: %d player and %d keeper appearances"), OutfieldLooks.Num(), KeeperLooks.Num());
	LookCursor = 0;
	const FFootieTeamDef* Defs[2] = { &Home, &Away };
	for (int32 Side = 0; Side < 2; ++Side)
	{
		FFootieTeam& T = Teams[Side];
		T = FFootieTeam(); T.Def = *Defs[Side]; T.Dir = Side == 0 ? 1 : -1;
		for (int32 i = 0; i < T.Def.Players.Num(); ++i)
		{
			const FFootiePlayerData& D = T.Def.Players[i];
			FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
			const FVector2D At(FromProg(T, D.Anchor.X) * 0.5f, T.Dir * D.Anchor.Y * HalfW);
			AFootiePlayer* P = GetWorld()->SpawnActor<AFootiePlayer>(AFootiePlayer::StaticClass(), PitchToWorldPos(FVector(At.X, At.Y, 0.95f)), FRotator(0, PitchYawToWorldYaw(T.Dir > 0 ? 0 : PI), 0), SP);
			if (!P) continue;
			P->Match = this; P->Team = Side; P->Data = D;
			if (Meshes.Num())
			{
				P->GetMesh()->SetSkeletalMesh(Meshes[i % Meshes.Num()]);
				if (AnimClass) { P->GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint); P->GetMesh()->SetAnimInstanceClass(AnimClass); }
				// the project's own Manny leads the MetaHuman (as before); the sample's copy differs in its bones and breaks the arms
				if (MMMesh) P->EnableMotionMatching(MMMesh, MMAnim, Meshes.Num() ? Meshes[i % Meshes.Num()] : MMPose, MMRetarget, TEXT("RTG_UEFN_to_UE5_Mannequin"));
			}
			const bool GK = D.Role == EFootieRole::GK;
			const FLinearColor Shirt = GK ? (Side == 0 ? FLinearColor(0.1f, 0.7f, 0.15f) : FLinearColor(1.f, 0.4f, 0.f)) : T.Def.Shirt;
			P->SetTeamLook(Shirt, T.Def.Shorts, Side == UserTeam ? FLinearColor(1.f, 0.78f, 0.1f) : FLinearColor(0.9f, 0.1f, 0.12f));
			Dress(P, Side, false);
			T.Players.Add(P);
		}
	}
}

// ====================================================================== tick
const TCHAR* AFootieMatch::GraphicsName(int32 L) { static const TCHAR* N[] = { TEXT("Performance"), TEXT("Balanced"), TEXT("High"), TEXT("Ultra") }; return N[FMath::Clamp(L, 0, 3)]; }

void AFootieMatch::ApplyGraphics(int32 Level)
{
	GraphicsLevel = FMath::Clamp(Level, 0, 3);
	if (UGameUserSettings* GS = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		GS->SetOverallScalabilityLevel(GraphicsLevel);
		GS->ApplySettings(false);
		GS->SaveSettings();
	}
	if (!FParse::Param(FCommandLine::Get(), TEXT("FootieBench")) && !FCString::Strifind(FCommandLine::Get(), TEXT("FootieBench=")))
	{
		GConfig->SetInt(TEXT("Footie"), TEXT("GraphicsLevel"), GraphicsLevel, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
}

void AFootieMatch::BenchTick()
{
	const float Real = float(FApp::GetDeltaTime());
	Bench.T += Real;
	if (Bench.T < Bench.Warm) return;
	Bench.Frame.Add(Real * 1000.f);
	Bench.Game.Add(FPlatformTime::ToMilliseconds(GGameThreadTime));
	Bench.Render.Add(FPlatformTime::ToMilliseconds(GRenderThreadTime));
	Bench.Gpu.Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0)));
	if (Bench.T < Bench.Warm + Bench.Dur) return;
	auto Pct = [](TArray<float> V, float P) { V.Sort(); return V.Num() ? V[FMath::Clamp(int32(P * (V.Num() - 1)), 0, V.Num() - 1)] : 0.f; };
	auto Avg = [](const TArray<float>& V) { float S = 0; for (float X : V) S += X; return V.Num() ? S / V.Num() : 0.f; };
	const float AvgMs = Avg(Bench.Frame);
	const FString R = FString::Printf(TEXT("frames %d  avg %.2f ms (%.1f fps)  median %.2f ms  1%% low %.1f fps  worst %.1f ms\ngame thread median %.2f ms  p95 %.2f\nrender thread median %.2f ms  p95 %.2f\nGPU median %.2f ms  p95 %.2f\nfans %d  res %s\n"),
		Bench.Frame.Num(), AvgMs, 1000.f / FMath::Max(AvgMs, 0.01f), Pct(Bench.Frame, 0.5f), 1000.f / FMath::Max(Pct(Bench.Frame, 0.99f), 0.01f), Pct(Bench.Frame, 1.f),
		Pct(Bench.Game, 0.5f), Pct(Bench.Game, 0.95f), Pct(Bench.Render, 0.5f), Pct(Bench.Render, 0.95f), Pct(Bench.Gpu, 0.5f), Pct(Bench.Gpu, 0.95f),
		Fans.Num(), GEngine && GEngine->GameViewport ? *FString::Printf(TEXT("%dx%d"), int32(GEngine->GameViewport->Viewport ? GEngine->GameViewport->Viewport->GetSizeXY().X : 0), int32(GEngine->GameViewport->Viewport ? GEngine->GameViewport->Viewport->GetSizeXY().Y : 0)) : TEXT("?"));
	const FString RP = R + FString::Printf(TEXT("passes %d/%d and %d/%d completed, shots %d-%d, score %d-%d\n"),
		Teams[0].PassesOk, Teams[0].Passes, Teams[1].PassesOk, Teams[1].Passes, Teams[0].Shots, Teams[1].Shots, Teams[0].Score, Teams[1].Score);
	UE_LOG(LogTemp, Display, TEXT("Footie bench:\n%s"), *RP);
	FFileHelper::SaveStringToFile(RP, *(FPaths::ProjectSavedDir() / TEXT("footie_bench.txt")));
	Bench.bOn = false;
	FPlatformMisc::RequestExit(false, TEXT("FootieBench"));
}

void AFootieMatch::Tick(float Dt)
{
	Super::Tick(Dt);
	if (Bench.bOn) BenchTick();
	if (!Ball) return;
	BannerTime = FMath::Max(0.f, BannerTime - Dt);
	LowerTime = FMath::Max(0.f, LowerTime - Dt);
	SkillTextTime = FMath::Max(0.f, SkillTextTime - Dt);
	StyleTextTime = FMath::Max(0.f, StyleTextTime - Dt);
	CaptionTime = FMath::Max(0.f, CaptionTime - Dt);
	UpdateCrowd(Dt);
	UpdateBoards(Dt);
	if (State == EFootieState::Menu)
	{
		StateTime += Dt; Excite = FMath::FInterpTo(Excite, 0.3f, Dt, 1.f);
		Ball->SyncVisual(PitchToWorld, Dt); UpdateCamera(Dt); return;
	}
	if (State == EFootieState::Replay) { ReplayTick(Dt); return; }
	SyncPlayers();
	RecordFrame(Dt);
	{
		// crowd excitement: ball in the final third, near the box, shots and goals
		float Want = 0.3f;
		const float GoalDist = HalfL - FMath::Abs(Ball->Pos.X);
		if (GoalDist < 30) Want += (30 - GoalDist) / 30 * 0.35f * (FMath::Abs(Ball->Pos.Y) < 25 ? 1.f : 0.5f);
		if (Now() - LastShot.At < 1.5) Want += 0.25f;
		if (State == EFootieState::Goal) Want = 1.f;
		if (State == EFootieState::HalfTime || State == EFootieState::FullTime) Want = 0.45f;
		Excite = FMath::FInterpTo(Excite, FMath::Min(Want, 1.f), Dt, Want > Excite ? 3.f : 0.6f);
	}
	Accum += FMath::Min(Dt, 0.1f);
	bool bFirst = true;
	while (Accum >= SimDt)
	{
		Step(SimDt); Accum -= SimDt;
		if (bFirst) { Input.bPassPressed = Input.bThroughPressed = Input.bSwitchPressed = Input.bShootPressed = Input.bShootReleased = Input.bLobReleased = Input.bPassReleased = Input.bChip = false;
				Input.bDragBack = Input.bFeint = Input.bKnockOn = Input.bFakeShot = false; bFirst = false; }
	}
	for (AFootiePlayer* P : AllPlayers()) if (P) P->ApplySteering(Dt);
	Ball->SyncVisual(PitchToWorld, Dt);
	TickNets(Dt);
	UpdateCamera(Dt);
	Charging = Input.Charging;
}

void AFootieMatch::TickNets(float Dt)
{
	// the visual ball, back in pitch space, so replays shake the net too
	const FVector B = PitchToWorld.InverseTransformPosition(Ball->GetActorLocation()) / 100.f;
	for (TSharedPtr<FFootieNet>& N : Nets) if (N.IsValid()) N->Tick(Dt, B, BallR);
}

void AFootieMatch::SyncPlayers()
{
	for (AFootiePlayer* P : AllPlayers())
	{
		if (!P) continue;
		const FVector L = PitchToWorld.InverseTransformPosition(P->GetActorLocation()) / 100.f;
		const FVector V = PitchToWorld.InverseTransformVectorNoScale(P->GetVelocity()) / 100.f;
		P->Pos = FVector2D(L.X, L.Y); P->Vel = FVector2D(V.X, V.Y);
	}
}

void AFootieMatch::Teleport(AFootiePlayer* P, const FVector2D& At, float YawRad)
{
	P->SetActorLocationAndRotation(PitchToWorldPos(FVector(At.X, At.Y, 0.95f)), FRotator(0, PitchYawToWorldYaw(YawRad), 0), false, nullptr, ETeleportType::TeleportPhysics);
	P->GetCharacterMovement()->StopMovementImmediately();
	P->Pos = At; P->Vel = FVector2D::ZeroVector; P->WantVel = FVector2D::ZeroVector; P->WantFaceYaw.Reset();
	P->bHolding = false; P->bSaveDecided = false; P->Stun = 0;
}

void AFootieMatch::Step(float Dt)
{
	StateTime += Dt;
	if (State == EFootieState::Play || State == EFootieState::Restart)
	{
		Clock += Dt * 90.f / (MatchMinutes * 60.f);
		const float End = (Half == 1 ? 45.f : 90.f) + Added;
		const bool bDanger = FMath::Abs(Ball->Pos.X) > HalfL - 20 && FMath::Abs(Ball->Pos.Y) < 20 && Ball->Vel.Size() > 3;
		// the referee lets an attack finish, but not for ever
		if (Clock >= End && State == EFootieState::Play && (!bDanger || Clock > End + 1.5f)) { if (Half == 1) HalfTime(); else FullTime(); return; }
		// time wasted over a restart you are taking goes on at the end
		if (State == EFootieState::Restart && RestartTeam == UserTeam && !bAutoplay && RestartTime > 6.f) Added += Dt * 90.f / (MatchMinutes * 60.f);
	}
	if (Ball->Holder) Teams[Ball->Holder->Team].Possession += Dt;
	PathTimer -= Dt;
	if (PathTimer <= 0) { AFootieBall::Predict(Ball->Pos, Ball->Vel, Ball->Spin, 3.2f, Path); PathTimer = 0.08f; }
	if (Pending && StateTime >= PendingAt) { auto Fn = MoveTemp(Pending); Pending = nullptr; Fn(); }
	if (State != EFootieState::Restart && RestartTarget.Num()) { RestartTarget.Reset(); RestartFace.Reset(); }

	switch (State)
	{
	case EFootieState::Restart: StepRestart(Dt); break;
	case EFootieState::Goal:
		Celebrate(Dt);
		if (bGoalReplays && !bReplayDone && StateTime > 3.f) { bReplayDone = true; if (StartReplay()) return; }
		if (StateTime > (bGoalReplays ? 3.6f : 5.5f)) Kickoff(1 - LastScorerTeam);
		break;
	case EFootieState::HalfTime: if (bAutoplay && StateTime > 6.f) SecondHalf(); break;
	case EFootieState::FullTime: if (bAutoplay && StateTime > 14.f) { if (Mode == EFootieMode::Exhibition) RestartMatch(); else QuitToMenu(); return; } break;
	case EFootieState::Stopped: for (AFootiePlayer* P : AllPlayers()) P->WantVel *= 0.9f; break;
	default: break;
	}
	if (State == EFootieState::Play || State == EFootieState::Restart) UserControl(Dt);
	if (State == EFootieState::Play)
	{
		AiTimer -= Dt;
		if (AiTimer <= 0) { AiTimer = 0.1f; TeamThink(Teams[0]); TeamThink(Teams[1]); }
		for (FFootieTeam& T : Teams)
			for (AFootiePlayer* P : T.Players) if (P && P->IsGK() && (P != Controlled || bAutoplay)) KeeperThink(T, P, Dt);
		AFootiePlayer* H = Ball->Holder;
		if (H && H->bHolding) KeeperHold(H, Dt);
		else if (H && (H != Controlled || bAutoplay)) CarrierThink(H, Dt);
	}
	if (State == EFootieState::Play) StepSkills(Dt);
	if (Ball->Holder) Dribble(Ball->Holder, Dt);
	else if (State != EFootieState::Restart) Ball->Step(Dt);
	if (State == EFootieState::Play) { Duels(Dt); Saves(); Blocks(); Acquire(); BodyContact(); Headers(); Rules(); }
	if (State == EFootieState::Shootout) ShootoutStep(Dt);
	// substitutions at a stoppage in the second half, for tired legs (and a chasing side goes direct late on)
	if (State == EFootieState::Restart && StateTime <= Dt * 1.5f && Clock > 58.f)
		for (int32 t = 0; t < 2; ++t)
		{
			AutoSubs(t, false);
			if (Clock > 72.f && (t != UserTeam || bAutoplay) && Teams[t].Score < Teams[1 - t].Score && Teams[t].Def.Tactic != EFootieTactic::Direct)
			{ Teams[t].Def.Tactic = EFootieTactic::Direct; Say(FString::Printf(TEXT("%s go direct, chasing the game."), *Teams[t].Def.Name)); }
		}
	BallEvents();
	Ball->bHitPost = false; Ball->bHitNet = false;
}

void AFootieMatch::BallEvents()
{
	const double T = Now();
	if (Ball->bHitPost && T - LastPostSfx > 0.4)
	{
		LastPostSfx = T;
		Sfx(PostSound, 0.9f); Sfx(OohSound, 0.9f); CrowdReact(1, LastTouchTeam);
		Flash(Ball->Pos.Z > GoalH - 0.15f ? TEXT("OFF THE BAR!") : TEXT("OFF THE POST!"), 1.4f);
		Excite = FMath::Max(Excite, 0.85f); Shake(0.5f); Rumble(0.6f, 0.25f);
	}
	if (Ball->bHitNet && T - LastNetSfx > 0.5) { LastNetSfx = T; Sfx(NetSound, 0.8f); }
	// a shot just wide or over: the crowd goes "ooh"
	if (LastShot.Team >= 0 && State == EFootieState::Play && FMath::Abs(Ball->Pos.X) > HalfL + BallR && T - LastShot.At < 2.5)
	{
		const float Miss = FMath::Max(FMath::Abs(Ball->Pos.Y) - GoalHalfW, Ball->Pos.Z - GoalH);
		if (Miss > 0 && Miss < 2.5f) { Sfx(OohSound, 0.8f); CrowdReact(1, LastShot.Team); Flash(Ball->Pos.Z > GoalH ? TEXT("JUST OVER") : TEXT("JUST WIDE"), 1.2f); }
		LastShot.Team = -1;
	}
}

// ====================================================================== restarts
void AFootieMatch::PlaceTeam(FFootieTeam& T, int32 Phase, bool bOwnHalf, bool bKicking, bool bTeleport)
{
	for (AFootiePlayer* P : T.Players)
	{
		FVector2D A = Anchor(T, P, Phase);
		if (bOwnHalf)
		{
			if (A.X * T.Dir > -1) A.X = -T.Dir * Rnd(1.5f, 6);
			if (!bKicking && A.Size() < 9.6f) A = A.GetSafeNormal() * 10.f;
		}
		if (bTeleport) Teleport(P, A, T.Dir > 0 ? 0 : PI); else MoveTo(P, A, T.Dir > 0 ? 0 : PI);
	}
}

void AFootieMatch::Kickoff(int32 Side)
{
	Ball->Place(0, 0); Ball->Holder = nullptr; PassInfo = FPassInfo(); OffsideSet.Reset();
	RestartTarget.Reset(); RestartFace.Reset(); AdvantageTeam = -1;
	PlaceTeam(Teams[0], 0, true, Side == 0); PlaceTeam(Teams[1], 0, true, Side == 1);
	FFootieTeam& T = Teams[Side];
	TArray<AFootiePlayer*> Fw;
	for (AFootiePlayer* P : T.Players) if (P->Data.Role == EFootieRole::ST || P->Data.Role == EFootieRole::CM || P->Data.Role == EFootieRole::AM) Fw.Add(P);
	if (Fw.Num() >= 2) { Teleport(Fw[0], FVector2D(-T.Dir * 0.45f, 0.3f), T.Dir > 0 ? 0 : PI); Teleport(Fw[1], FVector2D(-T.Dir * 6.f, -4.f), T.Dir > 0 ? 0 : PI); }
	Taker = Fw.Num() ? Fw[0] : T.Players[0];
	RestartType = EFootieRestart::Kickoff; RestartTeam = Side; RestartSpot = FVector2D::ZeroVector; RestartTime = 0;
	State = EFootieState::Restart; StateTime = 0;
	for (AFootiePlayer* P : Celebrators) if (P) P->WantFaceYaw.Reset();
	Celebrators.Reset();
	SetControlled(Side == UserTeam ? Taker : nullptr);
	if (!Controlled) SwitchPlayer();
	bReplayDone = false;
	Sfx(WhistleSound, 0.8f);
}

void AFootieMatch::SetRestart(EFootieRestart Type, int32 Side, FVector2D Spot)
{
	FFootieTeam& T = Teams[Side]; FFootieTeam& O = Teams[1 - Side];
	if (PassInfo.Team >= 0 && PassInfo.From && UE_LOG_ACTIVE(LogTemp, Verbose))
		UE_LOG(LogTemp, Verbose, TEXT("Footie pass lost: dead ball (restart %d)  kind %d  len %.1f m  launch %.1f m/s  after %.2f s  receiver %.1f m from the ball"),
			(int32)Type, PassInfo.Kind, FVector2D::Distance(PassInfo.From->Pos, PassInfo.Target), PassInfo.Speed, Now() - PassInfo.At, PassInfo.To ? FVector2D::Distance(PassInfo.To->Pos, XY(Ball->Pos)) : -1.f);
	Ball->Holder = nullptr; PassInfo = FPassInfo(); OffsideSet.Reset(); AdvantageTeam = -1;
	RestartTarget.Reset(); RestartFace.Reset();
	PlaceTeam(T, 1, false, false, false); PlaceTeam(O, 2, false, false, false);
	AFootiePlayer* Tk = nullptr;
	if (Type == EFootieRestart::GoalKick) { for (AFootiePlayer* P : T.Players) if (P->IsGK()) Tk = P; }
	else if (Type == EFootieRestart::Penalty) { int32 Best = -1; for (AFootiePlayer* P : T.Players) if (!P->IsGK() && P->Data.Shooting > Best) { Best = P->Data.Shooting; Tk = P; } }
	else { float BD = 1e9f; for (AFootiePlayer* P : T.Players) if (!P->IsGK()) { const float D = FVector2D::Distance(P->Pos, Spot); if (D < BD) { BD = D; Tk = P; } } }
	const FVector2D G = GoalOf(T);
	if (Type == EFootieRestart::Corner)
	{
		static const FVector2D Spots[6] = { {3, -2}, {6, 2.5f}, {11, 0}, {7, -5}, {14, 5}, {17, -1} };
		int32 k = 0; const float Sz = Spot.Y > 0 ? -1.f : 1.f;
		for (AFootiePlayer* P : T.Players) if (P != Tk && !P->IsGK() && k < 6) { MoveTo(P, FVector2D(G.X - T.Dir * Spots[k].X, Spots[k].Y * Sz), T.Dir > 0 ? 0 : PI); ++k; }
		k = 0;
		for (AFootiePlayer* P : O.Players) if (!P->IsGK() && k < 7) { MoveTo(P, FVector2D(G.X - T.Dir * (Spots[k % 6].X - 0.8f), Spots[k % 6].Y * Sz + 0.5f), T.Dir > 0 ? PI : 0); ++k; }
		for (AFootiePlayer* P : O.Players) if (P->IsGK()) MoveTo(P, FVector2D(G.X - T.Dir * 0.8f, 0), T.Dir > 0 ? PI : 0);
	}
	if (Type == EFootieRestart::Penalty)
	{
		for (AFootiePlayer* P : AllPlayers())
		{
			const FVector2D Tg = RestartTarget.Contains(P) ? RestartTarget[P] : P->Pos;
			if (P != Tk && !P->IsGK() && FMath::Abs(Tg.X - G.X) < BoxDepth + 1.5f) MoveTo(P, FVector2D(G.X - T.Dir * (BoxDepth + Rnd(2, 6)), FMath::Clamp(Tg.Y, -HalfW + 2, HalfW - 2)), T.Dir > 0 ? 0 : PI);
		}
		for (AFootiePlayer* P : O.Players) if (P->IsGK()) MoveTo(P, FVector2D(G.X - T.Dir * 0.3f, 0), T.Dir > 0 ? PI : 0);
	}
	if (Type != EFootieRestart::ThrowIn)
		for (AFootiePlayer* P : O.Players)
		{
			const FVector2D Tg = RestartTarget.Contains(P) ? RestartTarget[P] : P->Pos;
			if (FVector2D::Distance(Tg, Spot) < 9.2f) { FVector2D D = Tg - Spot; if (D.Size() < 0.1f) D = FVector2D(1, 0); MoveTo(P, Spot + D.GetSafeNormal() * 9.3f, YawOf(Spot - Tg)); }
		}
	if (Tk)
	{
		const FVector2D Behind = Type == EFootieRestart::ThrowIn ? FVector2D(0, FMath::Sign(Spot.Y) * 0.45f) : -(G - Spot).GetSafeNormal() * 0.75f;
		const float Face = Type == EFootieRestart::ThrowIn ? YawOf(FVector2D(0, -FMath::Sign(Spot.Y))) : YawOf(G - Spot);
		MoveTo(Tk, Spot + Behind, Face);
	}
	Ball->Place(Spot.X, Spot.Y, BallR); // a throw-in is lifted into the hands once the taker arrives
	Taker = Tk; RestartType = Type; RestartTeam = Side; RestartSpot = Spot; RestartTime = 0;
	State = EFootieState::Restart; StateTime = 0;
	if (Side == UserTeam && Tk) SetControlled(Tk);
}

bool AFootieMatch::TakerReady() const
{
	if (!Taker) return true;
	const FVector2D* T = RestartTarget.Find(Taker);
	return !T || FVector2D::Distance(Taker->Pos, *T) < 0.45f;
}

void AFootieMatch::StepRestart(float Dt)
{
	RestartTime += Dt;
	// everyone jogs (or sprints, if far) to their restart spot, then faces the ball
	for (AFootiePlayer* P : AllPlayers())
	{
		if (!P) continue;
		if (const FVector2D* Tg = RestartTarget.Find(P))
		{
			const float D = FVector2D::Distance(P->Pos, *Tg);
			const float FaceBall = YawOf(XY(Ball->Pos) - P->Pos), Face = P == Taker ? RestartFace.FindRef(P) : FaceBall;
			if (D > 0.35f)
			{
				Steer(P, *Tg, D > 14.f || (P == Taker && D > 4.f), D < 3.f ? TOptional<float>(Face) : TOptional<float>());
				if (!P->bSprinting) P->WantVel *= 0.8f; // purposeful jog, not a dash
			}
			else { P->WantVel = FVector2D::ZeroVector; P->WantFaceYaw = Face; }
		}
		else if (P != Taker) { P->WantVel = FVector2D::ZeroVector; P->WantFaceYaw = YawOf(XY(Ball->Pos) - P->Pos); }
	}
	const bool bReady = TakerReady();
	if (!bReady && RestartTime > 8.f && Taker) // stuck: put the taker on the ball
		if (const FVector2D* Tg = RestartTarget.Find(Taker)) { UE_LOG(LogTemp, Warning, TEXT("Footie: restart taker stuck, placing them")); Teleport(Taker, *Tg, RestartFace.FindRef(Taker)); }
	if (!TakerReady()) return;
	if (RestartType == EFootieRestart::ThrowIn && Ball->Pos.Z < 1.f) Ball->Place(RestartSpot.X, RestartSpot.Y, 2.0f);
	const float MinWait = RestartType == EFootieRestart::ThrowIn ? 0.5f : RestartType == EFootieRestart::Kickoff ? 1.f : RestartType == EFootieRestart::GoalKick ? 1.2f : 2.4f;
	if (RestartTime < MinWait) return;
	const bool bUserTaking = RestartTeam == UserTeam && !bAutoplay;
	if ((!bUserTaking && RestartTime > MinWait + 0.4f) || RestartTime > 14.f) AiTakeRestart();
}

void AFootieMatch::AiTakeRestart()
{
	FFootieTeam& T = Teams[RestartTeam]; AFootiePlayer* Tk = Taker; const FVector2D G = GoalOf(T);
	UE_LOG(LogTemp, Log, TEXT("Footie: restart %d taken by team %d after %.1fs"), (int32)RestartType, RestartTeam, RestartTime);
	State = EFootieState::Play; RestartTarget.Reset(); RestartFace.Reset();
	if (!Tk) return;
	auto Pick = [&](float MaxD) -> AFootiePlayer*
	{
		AFootiePlayer* Best = nullptr; float BS = -1e9f;
		for (AFootiePlayer* M : T.Players) if (M != Tk && !M->IsGK() && FVector2D::Distance(M->Pos, Tk->Pos) < MaxD)
		{ const float S = Prog(T, M->Pos.X) * 0.5f + FMath::FRand() * 0.5f + FMath::Min(Openness(T, M->Pos), 8.f) * 0.05f; if (S > BS) { BS = S; Best = M; } }
		return Best;
	};
	switch (RestartType)
	{
	case EFootieRestart::Kickoff:
	{
		AFootiePlayer* Back = nullptr; float BD = 1e9f;
		for (AFootiePlayer* M : T.Players) if (M != Tk && M->Pos.X * T.Dir < 0) { const float D = FVector2D::Distance(M->Pos, Tk->Pos); if (D < BD) { BD = D; Back = M; } }
		Pass(Tk, Back, EFootieKick::Pass); break;
	}
	case EFootieRestart::ThrowIn: ThrowBall(Tk, Pick(22), false); break;
	case EFootieRestart::Corner:
		if (FMath::FRand() < 0.8f) Pass(Tk, nullptr, EFootieKick::Cross, FVector2D(G.X - T.Dir * Rnd(5, 11), Rnd(-6, 6)));
		else Pass(Tk, Pick(18), EFootieKick::Pass);
		break;
	case EFootieRestart::GoalKick:
		if (FMath::FRand() < 0.5f) Pass(Tk, Pick(30), EFootieKick::Pass);
		else Pass(Tk, nullptr, EFootieKick::Clear, FVector2D(FromProg(T, Rnd(0.5f, 0.65f)), Rnd(-15, 15)));
		break;
	case EFootieRestart::Penalty: Shoot(Tk, (FMath::FRand() < 0.5f ? -1 : 1) * Rnd(1.5f, 3.1f), Rnd(0.3f, 1.6f), Rnd(0.6f, 0.85f), false); break;
	case EFootieRestart::FreeKick:
	{
		const float DG = FVector2D::Distance(G, RestartSpot);
		if (DG < 30 && FMath::Abs(RestartSpot.Y) < 20) Shoot(Tk, (FMath::FRand() < 0.5f ? -1 : 1) * Rnd(2.2f, 3.2f), Rnd(1.5f, 2.2f), 0.7f, true);
		else Pass(Tk, Pick(30), EFootieKick::Pass);
		break;
	}
	}
}

// ====================================================================== shape + AI
float AFootieMatch::OffsideLine(const FFootieTeam& Att) const
{
	const FFootieTeam& Def = Teams[1 - TeamIndex(Att)];
	TArray<float> Ps; for (AFootiePlayer* P : Def.Players) Ps.Add(Prog(Att, P->Pos.X));
	Ps.Sort([](float A, float B) { return A > B; });
	return FMath::Max(0.5f, Ps.Num() > 1 ? Ps[1] : 0.5f);
}

FVector2D AFootieMatch::Anchor(const FFootieTeam& T, AFootiePlayer* P, int32 Phase) const
{
	const float Bp = Prog(T, Ball->Pos.X), Bz = FMath::Clamp(Ball->Pos.Y * T.Dir / HalfW, -1.f, 1.f), Shift = Bp - 0.5f;
	const FFootiePlayerData& F = P->Data;
	if (P->IsGK()) return FVector2D(FromProg(T, 0.015f + FMath::Max(0.f, Bp - 0.55f) * 0.16f), FMath::Clamp(Ball->Pos.Y * 0.12f, -2.5f, 2.5f));
	const bool Def = F.Role == EFootieRole::CB || F.Role == EFootieRole::FB, Att = F.Role == EFootieRole::ST || F.Role == EFootieRole::W || F.Role == EFootieRole::AM;
	float X = F.Anchor.X, Z = F.Anchor.Y;
	if (Phase == 1) { X = X * 0.92f + 0.07f + Shift * 0.95f + (F.Role == EFootieRole::FB ? 0.1f : 0) + (Att ? 0.04f : 0); if (F.Role == EFootieRole::CB) X = FMath::Min(X, 0.52f); Z = Z * 1.02f + Bz * 0.12f; }
	else if (Phase == 2) { X = X * 0.82f + Shift * 0.9f - 0.03f + (Att ? 0.05f : 0); Z = Z * 0.72f + Bz * 0.3f; }
	else { X = X * 0.88f + Shift * 0.92f; Z = Z * 0.86f + Bz * 0.2f; }
	// playing role: where this player likes to be
	using PR = EFootiePlayRole;
	switch (F.PlayRole)
	{
	case PR::Poacher: if (Phase != 2) { X += 0.05f; Z *= 0.6f; } break;
	case PR::TargetForward: Z *= 0.5f; if (Phase == 1) X -= 0.02f; break;
	case PR::FalseNine: if (Phase == 1) X -= 0.09f; break;
	case PR::InsideForward: if (Phase == 1) { Z *= 0.62f; X += 0.03f; } break;
	case PR::WideRunner: if (Phase == 1) { Z = (Z < 0 ? -1.f : 1.f) * FMath::Max(FMath::Abs(Z) * 1.12f, 0.85f); X += 0.04f; } break;
	case PR::Playmaker: if (Phase == 1) { X -= 0.04f; Z *= 0.75f; } break;
	case PR::BoxToBox: if (Phase == 1) X += 0.07f; else if (Phase == 2) X -= 0.03f; break;
	case PR::Anchor: X = FMath::Min(X, Phase == 1 ? 0.45f : 0.36f); Z *= 0.6f; break;
	case PR::Stopper: if (Phase == 2) X += 0.03f; break;
	case PR::OverlappingBack: if (Phase == 1) { X += 0.09f; Z *= 1.08f; } break;
	case PR::HoldingBack: if (Phase == 1) X -= 0.07f; break;
	default: break;
	}
	// team tactic: the shape of the whole side
	switch (T.Def.Tactic)
	{
	case EFootieTactic::Possession: if (Phase == 1) { Z *= 0.94f; X -= 0.02f; } break;
	case EFootieTactic::Counter: if (Phase == 2) X -= 0.05f; if (Phase == 1 && Att) X += 0.04f; break;
	case EFootieTactic::Direct: if (Att) X += 0.03f; break;
	case EFootieTactic::WingPlay: if (Phase == 1 && (F.Role == EFootieRole::W || F.Role == EFootieRole::WM || F.Role == EFootieRole::FB)) Z *= 1.1f; break;
	case EFootieTactic::HighPress: if (Phase == 2) X += 0.07f; break;
	default: break;
	}
	Z = FMath::Clamp(Z, -1.05f, 1.05f);
	X = FMath::Clamp(X, 0.05f, 0.93f);
	if (Phase != 2 && !Def) X = FMath::Min(X, OffsideLine(T) - 0.006f);
	return FVector2D(FromProg(T, X), FMath::Clamp(T.Dir * Z * HalfW, -HalfW + 1.5f, HalfW - 1.5f));
}

float AFootieMatch::Openness(const FFootieTeam& T, const FVector2D& At) const
{
	float M = 99; for (AFootiePlayer* O : Teams[1 - TeamIndex(T)].Players) M = FMath::Min(M, FVector2D::Distance(O->Pos, At)); return M;
}

float AFootieMatch::LaneSafety(const FFootieTeam& T, const FVector2D& A, const FVector2D& B) const
{
	const FVector2D AB = B - A; const float Len = AB.Size(); const FVector2D U = AB / FMath::Max(Len, 1e-3f);
	float Worst = 9;
	for (AFootiePlayer* O : Teams[1 - TeamIndex(T)].Players)
	{
		const float Tt = FMath::Clamp(FVector2D::DotProduct(O->Pos - A, U), 0.f, Len);
		const float D = FVector2D::Distance(O->Pos, A + U * Tt), Time = Tt / 18.f + 0.15f;
		Worst = FMath::Min(Worst, D - Time * (O->IsGK() ? 4.f : 6.5f));
	}
	return Worst;
}

float AFootieMatch::Pressure(AFootiePlayer* P) const
{
	float M = 99; for (AFootiePlayer* O : Teams[1 - P->Team].Players) M = FMath::Min(M, FVector2D::Distance(O->Pos, P->Pos));
	return FMath::Clamp((3.5f - M) / 3.5f, 0.f, 1.f);
}

float AFootieMatch::InterceptTime(AFootiePlayer* P, FVector2D& Out, float MaxH) const
{
	const float S = P->MaxSpeed(false) * 0.94f;
	for (int32 i = 0; i < Path.Num(); ++i)
	{
		const float T = i / 30.f; if (Path[i].Z > MaxH) continue;
		const float D = FVector2D::Distance(XY(Path[i]), P->Pos) - 0.5f;
		if (D / S + 0.12f <= T) { Out = XY(Path[i]); return T; }
	}
	Out = Path.Num() ? XY(Path.Last()) : XY(Ball->Pos); return Path.Num() / 30.f + 2.f;
}

bool AFootieMatch::InOwnBox(const FFootieTeam& T, const FVector2D& At) const
{
	const float GX = -T.Dir * HalfL; return FMath::Abs(At.X - GX) < BoxDepth && FMath::Abs(At.Y) < BoxHalfW;
}

void AFootieMatch::Steer(AFootiePlayer* P, const FVector2D& Target, bool bSprint, TOptional<float> Face)
{
	const FVector2D D = Target - P->Pos; const float L = D.Size();
	P->bSprinting = bSprint || L > 9.f;
	const float VMax = P->MaxSpeed(false) * (P->Team == UserTeam && !bAutoplay ? 1.f : AiSpeed());
	const float S = L < 0.4f ? 0.f : FMath::Min(VMax, L * 1.6f + 0.2f);
	P->WantVel = L > 1e-3f ? D / L * S : FVector2D::ZeroVector;
	P->WantFaceYaw = Face;
}

void AFootieMatch::TeamThink(FFootieTeam& T)
{
	const int32 Side = TeamIndex(T); FFootieTeam& Opp = Teams[1 - Side];
	AFootiePlayer* H = Ball->Holder;
	const int32 Phase = H ? (H->Team == Side ? 1 : 2) : 0;
	TMap<AFootiePlayer*, int32> Jobs; // 1 chase 2 press 3 cover 4 support 5 run 6 press2
	ChasePoint.Reset();
	const bool bPassAir = PassInfo.Team >= 0 && !H;
	if (Phase == 0 || bPassAir)
	{
		AFootiePlayer* Best = nullptr; float BT = 1e9f; FVector2D BP;
		for (AFootiePlayer* P : T.Players)
		{
			if (!P->CanAct()) continue; FVector2D At;
			const float Tm = InterceptTime(P, At, P->IsGK() && InOwnBox(T, P->Pos) ? 2.4f : 1.7f);
			ChasePoint.Add(P, At);
			if (Tm < BT) { BT = Tm; Best = P; BP = At; }
		}
		// defenders read a pass a beat after it is struck (sooner for those who anticipate, and on harder levels)
		const float React = Best ? 0.3f - 0.12f * Difficulty - 0.1f * FMath::Min(1.f, Sty(Best, EFootieStyle::Anticipate)) : 0.f;
		const bool bReading = bPassAir && PassInfo.Team != Side && Now() - PassInfo.At < React;
		if (PassInfo.Team == Side && PassInfo.To && ChasePoint.Contains(PassInfo.To)) Jobs.Add(PassInfo.To, 1);
		else if (Best && !bReading) Jobs.Add(Best, 1);
	}
	if (Phase == 2)
	{
		TArray<AFootiePlayer*> C; for (AFootiePlayer* P : T.Players) if (!P->IsGK() && P->CanAct()) C.Add(P);
		C.Sort([&](const AFootiePlayer& A, const AFootiePlayer& B) { return FVector2D::Distance(A.Pos, H->Pos) < FVector2D::Distance(B.Pos, H->Pos); });
		if (C.Num() > 0 && Jobs.Num() == 0) Jobs.Add(C[0], 2);
		if (C.Num() > 1 && (Difficulty > 0.55f || T.bCallPress || T.Def.Tactic == EFootieTactic::HighPress)) Jobs.Add(C[1], T.bCallPress || T.Def.Tactic == EFootieTactic::HighPress ? 6 : 3);
	}
	if (Phase == 1)
	{
		TArray<AFootiePlayer*> C; for (AFootiePlayer* P : T.Players) if (P != H && !P->IsGK() && P->CanAct()) C.Add(P);
		C.Sort([&](const AFootiePlayer& A, const AFootiePlayer& B) { return FVector2D::Distance(A.Pos, H->Pos) < FVector2D::Distance(B.Pos, H->Pos); });
		if (OneTwoLive(Side) && OneTwoRunner.Get() != H) Jobs.Add(OneTwoRunner.Get(), 7);
		if (CalledRunner.IsValid() && CalledRunner->Team == Side && CalledRunner.Get() != H && Now() < CalledRunUntil && !Jobs.Contains(CalledRunner.Get())) Jobs.Add(CalledRunner.Get(), 5);
		for (int32 i = 0, n = 0; i < C.Num() && n < 2; ++i) if (!Jobs.Contains(C[i])) { Jobs.Add(C[i], 4); ++n; }
		const float Op = Prog(T, H->Pos.X);
		if (Op > 0.32f && Op < 0.86f)
			for (AFootiePlayer* P : C)
				if (!Jobs.Contains(P) && (P->Data.Role == EFootieRole::ST || P->Data.Role == EFootieRole::W || P->Data.Role == EFootieRole::AM) && (P->RunTimer > 0 || FMath::FRand() < 0.05f))
				{ P->RunTimer = P->RunTimer > 0 ? P->RunTimer - 0.1f : 2.2f; Jobs.Add(P, 5); }
	}
	TSet<AFootiePlayer*> Marked;
	const bool bUserIdle = Input.Move.SizeSquared() < 0.02f;
	for (AFootiePlayer* P : T.Players)
	{
		if (P == H || P->IsGK()) continue;
		if (P == Controlled && !bAutoplay && !bUserIdle) continue;
		if (!P->CanAct()) { P->WantVel = FVector2D::ZeroVector; continue; }
		const int32* R = Jobs.Find(P);
		FVector2D Target = Anchor(T, P, Phase); bool bSprint = false; TOptional<float> Face;
		if (R && *R == 1) { Target = ChasePoint.FindRef(P); bSprint = true; }
		else if (R && (*R == 2 || *R == 6))
		{
			const FVector2D ToG = (OwnGoal(T) - H->Pos).GetSafeNormal();
			Target = H->Pos + ToG * (*R == 2 ? 1.1f : 2.2f) + H->Vel * 0.25f;
			bSprint = FVector2D::Distance(P->Pos, H->Pos) > 4; Face = YawOf(H->Pos - P->Pos);
			if (*R == 2 && P != Controlled && P->Cooldown <= 0)
			{
				const float D = FVector2D::Distance(P->Pos, H->Pos);
				const float TackleSkill = 0.4f + 0.45f * Difficulty;
				if (D < 1.5f && FMath::FRand() < 0.1f * (1.2f + TackleSkill * 2.5f)) StandingTackle(P);
				else if (D > 1.5f && D < 2.6f && FVector2D::DotProduct(H->Vel.GetSafeNormal(), (P->Pos - H->Pos).GetSafeNormal()) > -0.2f && FMath::FRand() < 0.012f * (0.5f + Difficulty)) SlideTackle(P);
			}
		}
		else if (R && *R == 3)
		{
			AFootiePlayer* Threat = nullptr; float BP = -1;
			for (AFootiePlayer* O : Opp.Players) if (O != H && !O->IsGK()) { const float Pr = Prog(Opp, O->Pos.X); if (Pr > BP) { BP = Pr; Threat = O; } }
			if (Threat) Target = FMath::Lerp(H->Pos, Threat->Pos, 0.45f);
		}
		else if (R && *R == 4)
		{
			// support: best open spot 11-16 m around the carrier
			float BS = -1e9f; const FVector2D Fallback = Target;
			for (float Ang : { -1.1f, -0.6f, -0.25f, 0.25f, 0.6f, 1.1f, 2.4f, -2.4f }) for (float Dd : { 11.f, 16.f })
			{
				const FVector2D V(H->Pos.X + FMath::Cos(Ang) * Dd * T.Dir, H->Pos.Y + FMath::Sin(Ang) * Dd);
				if (FMath::Abs(V.Y) > HalfW - 2 || FMath::Abs(V.X) > HalfL - 2) continue;
				if (Prog(T, V.X) > OffsideLine(T) - 0.005f) continue;
				const float S = FMath::Min(Openness(T, V), 8.f) * 0.6f + FMath::Cos(Ang) * 1.4f - FVector2D::Distance(V, Fallback) * 0.08f
					- FVector2D::Distance(V, P->Pos) * 0.05f + FMath::Min(LaneSafety(T, H->Pos, V), 3.f);
				if (S > BS) { BS = S; Target = V; }
			}
		}
		else if (R && *R == 7)
		{
			// the one-two run: past the man he played it to, goal-side, staying level with the line until the ball comes back
			const float MyP = Prog(T, P->Pos.X), Want = FMath::Min(FMath::Max(MyP + 0.14f, Prog(T, H->Pos.X) + 0.1f), OffsideLine(T) - 0.004f);
			Target = FVector2D(FromProg(T, FMath::Clamp(Want, 0.f, 0.97f)), FMath::Clamp(FMath::Lerp(P->Pos.Y, H->Pos.Y, 0.25f) * 0.85f, -HalfW + 3, HalfW - 3));
			bSprint = true;
		}
		else if (R && *R == 5) { Target = FVector2D(FromProg(T, FMath::Min(0.97f, OffsideLine(T) + 0.1f)), FMath::Clamp(P->Pos.Y * 0.8f, -HalfW + 3, HalfW - 3)); bSprint = true; }
		else if (Phase == 2)
		{
			AFootiePlayer* M = nullptr; float MD = 13;
			for (AFootiePlayer* O : Opp.Players) { if (O->IsGK() || O == H || Marked.Contains(O)) continue; const float D = FVector2D::Distance(O->Pos, Target); if (D < MD) { MD = D; M = O; } }
			if (M) { Marked.Add(M); const FVector2D ToG = (OwnGoal(T) - M->Pos).GetSafeNormal(); Target = FMath::Lerp(M->Pos + ToG * 1.8f, Target, 0.3f); }
		}
		Steer(P, Target, bSprint, Face);
	}
}

void AFootieMatch::CarrierThink(AFootiePlayer* P, float Dt)
{
	FFootieTeam& T = Teams[P->Team]; FFootieTeam& Opp = Teams[1 - P->Team];
	P->ThinkTimer -= Dt;
	const FVector2D G = GoalOf(T), ToG = G - P->Pos; const float DG = ToG.Size();
	FVector2D Dir = ToG.GetSafeNormal();
	AFootiePlayer* Near = nullptr; float ND = 99;
	for (AFootiePlayer* O : Opp.Players) { const float D = FVector2D::Distance(O->Pos, P->Pos); if (D < ND) { ND = D; Near = O; } }
	if (Near && ND < 6) { const FVector2D AwayDir = (P->Pos - Near->Pos).GetSafeNormal(); if (FVector2D::DotProduct(AwayDir, Dir) < 0.2f) Dir = (Dir + AwayDir * 0.9f * (6 - ND) / 6).GetSafeNormal(); }
	if (FMath::Abs(P->Pos.Y) > HalfW - 4) Dir.Y -= FMath::Sign(P->Pos.Y) * 0.8f;
	Dir.Normalize();
	P->bSprinting = ND > 5 && P->Stamina > 0.25f && Prog(T, P->Pos.X) < 0.88f;
	P->WantVel = Dir * P->MaxSpeed(true) * AiSpeed() * (ND < 2.5f ? 0.75f : 1.f); P->WantFaceYaw.Reset();
	if (P->ThinkTimer > 0 || !P->CanAct() || State != EFootieState::Play) return;
	P->ThinkTimer = 0.18f + (1 - Difficulty) * 0.3f + Rnd(0, 0.15f);
	// the wall pass is played first time, into the runner who went round his man
	if (OneTwoLive(P->Team) && LastPasser.Get() == OneTwoRunner.Get() && OneTwoRunner.Get() != P && Now() - P->GotBallAt > 0.12
		&& Prog(T, OneTwoRunner->Pos.X) > Prog(T, P->Pos.X) - 0.02f && LaneSafety(T, P->Pos, OneTwoRunner->Pos) > 0.35f && ReturnOneTwo(P, FMath::FRand() < 0.6f)) return;
	if (P->GotBallAt >= 0 && Now() - P->GotBallAt < 0.42 && ND > 3) return;

	// skill moves under pressure, more often from good dribblers
	if (Near && ND < 2.8f && P->SkillCool <= 0.f && FMath::FRand() < FMath::Clamp((P->Data.Dribbling - 55) / 100.f, 0.f, 0.5f) * (0.4f + 0.6f * Difficulty))
	{
		const FVector2D Fw = P->Forward(), ToO = (Near->Pos - P->Pos).GetSafeNormal(), Left(-Fw.Y, Fw.X);
		const bool bInFront = FVector2D::DotProduct(ToO, Fw) > 0.3f;
		const float R = FMath::FRand();
		if (bInFront && DG < 26.f && R < 0.25f && FakeShot(P)) return;
		if (bInFront && R < 0.75f && Feint(P, FVector2D::DotProduct(ToO, Left) > 0.f ? -1.f : 1.f)) return;
		if (bInFront && DragBack(P)) return;
		if (!bInFront && Prog(T, P->Pos.X) < 0.8f && KnockOn(P)) return;
	}
	float Space = 30; const FVector2D F = ToG.GetSafeNormal();
	for (AFootiePlayer* O : Opp.Players)
	{
		const FVector2D R = O->Pos - P->Pos; const float Along = FVector2D::DotProduct(R, F);
		if (Along > 0 && Along < 30 && FMath::Abs(R.X * F.Y - R.Y * F.X) < Along * 0.6f + 1.5f) Space = FMath::Min(Space, Along);
	}
	struct FOpt { int32 Type; AFootiePlayer* To; FVector2D At; float V; };
	TArray<FOpt> Opts;
	// the wall pass back to a team-mate who has gone round his man
	if (OneTwoLive(P->Team) && LastPasser.Get() == OneTwoRunner.Get() && OneTwoRunner.Get() != P && Prog(T, OneTwoRunner->Pos.X) > Prog(T, P->Pos.X) - 0.02f)
		Opts.Add({ 7, OneTwoRunner.Get(), FVector2D::ZeroVector, 0.75f + FMath::Min(LaneSafety(T, P->Pos, OneTwoRunner->Pos), 2.f) * 0.2f + (ND < 3.f ? 0.25f : 0.f) });
	if (DG < 30)
	{
		int32 Blockers = 0;
		for (AFootiePlayer* O : Opp.Players)
		{
			if (O->IsGK()) continue; const FVector2D Ap = O->Pos - P->Pos; const float Tt = FVector2D::DotProduct(Ap, F);
			if (Tt > 0 && Tt < DG && (Ap - F * Tt).Size() < 1.4f + Tt * 0.08f) ++Blockers;
		}
		const float Ang = FMath::Abs(FMath::Atan2(P->Pos.Y, FMath::Abs(G.X - P->Pos.X)));
		Opts.Add({ 0, nullptr, G, (1.25f - DG / 26) * (1 - Ang * 0.8f) * (Blockers ? 0.45f / Blockers : 1.f) * (0.6f + P->Data.Shooting / 250.f) + (DG < 13 ? 0.35f : 0) });
		// chip when the keeper has come off the line
		for (AFootiePlayer* Q : Opp.Players)
			if (Q->IsGK())
			{
				const float Off = FMath::Abs(Q->Pos.X - G.X);
				if (Off > 5.f && DG > 12.f && DG < 30.f) Opts.Add({ 6, nullptr, G, 0.35f + (Off - 5.f) * 0.09f + P->Data.Shooting / 500.f });
			}
	}
	const float Line = OffsideLine(T), MyProg = Prog(T, P->Pos.X);
	for (AFootiePlayer* M : T.Players)
	{
		if (M == P || (M->IsGK() && MyProg > 0.35f)) continue;
		const float D = FVector2D::Distance(M->Pos, P->Pos); if (D < 5 || D > 42) continue;
		const float MP = Prog(T, M->Pos.X); if (MP > Line && MP > MyProg) continue;
		const float Gain = MP - MyProg, Open = FMath::Min(Openness(T, M->Pos), 9.f), Lane = LaneSafety(T, P->Pos, M->Pos);
		float V = Gain * 4.2f + Open * 0.06f + FMath::Min(Lane, 2.5f) * 0.2f - (D > 32 ? 0.2f : 0) - (Lane < 0.3f ? 1.2f : 0);
		if (Gain < -0.03f && ND > 4) V -= 0.35f;
		if (ND < 2.2f) V += 0.25f;
		Opts.Add({ 1, M, M->Pos, V });
		if (M->RunTimer > 0 || M->Data.Role == EFootieRole::ST || M->Data.Role == EFootieRole::W)
		{
			const FVector2D Tg = M->Pos + FVector2D(T.Dir * 9.f, 0) + M->Vel * 0.6f;
			if (FMath::Abs(Tg.X) < HalfL - 2 && MP <= Line) Opts.Add({ 2, M, Tg, (Prog(T, Tg.X) - MyProg) * 3.f + FMath::Min(LaneSafety(T, P->Pos, Tg), 2.f) * 0.3f - 0.15f });
		}
		if (MyProg < 0.45f && D > 24 && D < 50 && Gain > 0.15f) Opts.Add({ 4, M, M->Pos + M->Vel * 1.1f, Gain * 2.6f + FMath::Min(Openness(T, M->Pos), 8.f) * 0.05f - 0.1f });
	}
	if (MyProg > 0.8f && FMath::Abs(P->Pos.Y) > 15)
	{
		int32 InBox = 0; for (AFootiePlayer* M : T.Players) if (M != P && FMath::Abs(M->Pos.X - G.X) < 18 && FMath::Abs(M->Pos.Y) < 14) ++InBox;
		Opts.Add({ 3, nullptr, FVector2D(G.X - T.Dir * Rnd(5, 11), Rnd(-5, 5)), 0.55f + InBox * 0.12f });
	}
	Opts.Add({ 5, nullptr, G, (Space > 14 ? 0.72f : Space > 7 ? 0.45f : ND > 4 ? 0.25f : 0.05f) + (MyProg < 0.75f ? 0.08f : 0) });
	// the team's tactic and the player's role tilt the choice
	const EFootieTactic Tac = T.Def.Tactic;
	for (FOpt& O : Opts)
		switch (O.Type)
		{
		case 0: O.V += (P->Data.PlayRole == EFootiePlayRole::Poacher && DG < 16 ? 0.12f : 0.f) + (DG > 18 ? 0.05f * (Sty(P, EFootieStyle::Rocket) + Sty(P, EFootieStyle::Curler)) : 0.f); break;
		case 1: O.V += Tac == EFootieTactic::Possession ? 0.15f : Tac == EFootieTactic::Direct ? -0.1f : 0.f; if (P->Data.PlayRole == EFootiePlayRole::TargetForward) O.V += 0.08f; break;
		case 2: O.V += (Tac == EFootieTactic::Counter ? 0.15f : Tac == EFootieTactic::Direct ? 0.1f : 0.f) + (P->Data.PlayRole == EFootiePlayRole::Playmaker ? 0.1f : 0.f); break;
		case 3: O.V += Tac == EFootieTactic::WingPlay ? 0.25f : 0.f; break;
		case 4: O.V += Tac == EFootieTactic::Direct ? 0.3f : Tac == EFootieTactic::Possession ? -0.25f : Tac == EFootieTactic::Counter ? 0.1f : 0.f; break;
		case 5: O.V += (P->Data.PlayRole == EFootiePlayRole::InsideForward || P->Data.PlayRole == EFootiePlayRole::WideRunner ? 0.08f : 0.f) + 0.05f * Sty(P, EFootieStyle::Trickster); break;
		default: break;
		}
	const float Noise = 0.08f + (1 - Difficulty) * 0.15f;
	for (FOpt& O : Opts) O.V += Rnd(-0.5f, 0.5f) * Noise;
	Opts.Sort([](const FOpt& A, const FOpt& B) { return A.V > B.V; });
	const FOpt& O = Opts[0];
	switch (O.Type)
	{
	case 0:
	{
		float GkY = 0; for (AFootiePlayer* Q : Opp.Players) if (Q->IsGK()) GkY = Q->Pos.Y;
		Shoot(P, (GkY > 0 ? -1 : 1) * Rnd(1.6f, 3.1f), Rnd(0.25f, 1.9f), FMath::Clamp(0.55f + DG / 60 + Rnd(-0.1f, 0.15f), 0.45f, 0.95f), FMath::FRand() < 0.25f && DG < 24);
		break;
	}
	case 1:
		// give-and-go when closed down: play it short and go
		if (Pass(P, O.To, EFootieKick::Pass) && ND < 4.5f && FVector2D::Distance(O.To->Pos, P->Pos) < 22.f && Prog(T, P->Pos.X) > 0.35f
			&& FMath::FRand() < 0.25f + 0.35f * Difficulty + (Tac == EFootieTactic::Possession ? 0.1f : 0.f))
		{ OneTwoRunner = P; OneTwoUntil = Now() + 3.5; UE_LOG(LogTemp, Log, TEXT("Footie: give-and-go by %s"), *P->Data.Name); }
		break;
	case 7: ReturnOneTwo(P, FMath::FRand() < 0.6f); break;
	case 2: Pass(P, O.To, EFootieKick::Through, O.At); break;
	case 3: Pass(P, nullptr, EFootieKick::Cross, O.At); break;
	case 4: Pass(P, O.To, EFootieKick::Clear, O.At); break;
		case 6: Chip(P, Rnd(-1.8f, 1.8f), Rnd(0.4f, 0.8f)); break;
	default: break;
	}
}

void AFootieMatch::KeeperThink(FFootieTeam& T, AFootiePlayer* GK, float Dt)
{
	if (GK->bHolding) return;
	if (!GK->CanAct()) { if (!GK->bDiving) GK->WantVel = FVector2D::ZeroVector; return; }
	const float GX = -T.Dir * HalfL;
	const bool bToward = Ball->Vel.X * -T.Dir > 6 && !Ball->Holder;
	if (bToward && !GK->bSaveDecided)
	{
		for (int32 i = 0; i < Path.Num(); ++i)
			if ((Path[i].X - GX) * T.Dir < 0.4f)
			{
				if (i / 30.f < 1.4f && FMath::Abs(Path[i].Y) < GoalHalfW + 0.6f && Path[i].Z < GoalH + 0.5f)
				{
					GK->bSaveDecided = true; GK->ReactTimer = (0.08f + (1 - Difficulty) * 0.22f * (1 - GK->Data.Keeping / 120.f)) * (1.f - 0.25f * Sty(GK, EFootieStyle::Reflexes));
					GK->SaveTarget = Path[i]; GK->SaveTime = i / 30.f;
				}
				break;
			}
	}
	if (GK->bSaveDecided && GK->ReactTimer > -1.f)
	{
		GK->ReactTimer -= Dt;
		if (GK->ReactTimer <= 0 && GK->ReactTimer > -0.5f)
		{
			const float Lat = GK->SaveTarget.Y - GK->Pos.Y, Reach = FMath::Abs(Lat), Spd = Ball->Vel.Size();
			const float Skill = GK->Data.Keeping / 100.f * (0.6f + 0.35f * Difficulty);
			float PSave = FMath::Clamp(1.25f * Skill - Reach / 5.2f * (Spd / 26.f) - FMath::Max(0.f, GK->SaveTarget.Z - 1.8f) * 0.3f - (Spd > 28 ? 0.15f : 0), 0.05f, 0.96f);
			if (Reach < 0.9f && GK->SaveTarget.Z < 1.9f) PSave = FMath::Min(0.97f, PSave + 0.3f);
			PSave = FMath::Min(0.97f, PSave + 0.08f * Sty(GK, EFootieStyle::Reflexes));
			GK->SaveWill = FMath::FRand() < PSave ? 1 : 0;
			if (Reach > 0.8f) GK->StartDive(FMath::Sign(Lat), FMath::Clamp(GK->SaveTarget.Z / 2.4f, 0.f, 1.f));
			GK->ReactTimer = -1.f; GK->SaveWindow = 1.2f;
		}
		if (GK->ReactTimer <= -1.f) { GK->SaveWindow -= Dt; if (GK->SaveWindow <= 0) { GK->bSaveDecided = false; GK->ReactTimer = 0; } }
		return;
	}
	const FVector2D Gp(GX, 0), Bp = XY(Ball->Pos); const float D = FVector2D::Distance(Bp, Gp);
	const float OffLine = GK->Data.PlayRole == EFootiePlayRole::SweeperKeeper ? 8.5f : GK->Data.PlayRole == EFootiePlayRole::LineKeeper ? 3.f : 5.5f;
	FVector2D Target = Gp + (Bp - Gp).GetSafeNormal() * FMath::Clamp(D * 0.12f, 0.8f, OffLine);
	if (!Ball->Holder && Path.Num())
	{
		FVector2D At; const float Tm = InterceptTime(GK, At, 2.4f);
		const bool InBox = FMath::Abs(At.X - GX) < BoxDepth - 1 && FMath::Abs(At.Y) < BoxHalfW - 1;
		float OppFirst = 99; FVector2D Tmp;
		for (AFootiePlayer* O : Teams[1 - TeamIndex(T)].Players) OppFirst = FMath::Min(OppFirst, InterceptTime(O, Tmp));
		if (InBox && Tm < OppFirst + 0.2f && Tm < 2.5f) Target = At;
	}
	if (Ball->Holder && Ball->Holder->Team != TeamIndex(T) && D < 16 && FMath::Abs(Ball->Pos.Y) < 14) Target = FMath::Lerp(Gp, Bp, 0.55f);
	Steer(GK, Target, FVector2D::Distance(Target, GK->Pos) > 3, YawOf(Bp - GK->Pos));
}

// ====================================================================== ball interaction
void AFootieMatch::Dribble(AFootiePlayer* O, float Dt)
{
	const FVector2D F = O->Forward(); const float Sp = O->Speed();
	if (O->bHolding) { Ball->Pos = FVector(O->Pos.X + F.X * 0.32f, O->Pos.Y + F.Y * 0.32f, 1.05f); Ball->Vel = FVector(O->Vel.X, O->Vel.Y, 0); return; }
	const bool bSkill = O->SkillTimer > 0.f;
	const float Drib = O->Data.Dribbling / 100.f;
	// shielding: with a challenger close and no sprint, the ball is kept on the far side of the body
	FVector2D Shield = FVector2D::ZeroVector; float ND = 99.f;
	for (AFootiePlayer* D : Teams[1 - O->Team].Players)
	{
		const float Dd = FVector2D::Distance(D->Pos, O->Pos);
		if (Dd < ND) { ND = Dd; Shield = (O->Pos - D->Pos).GetSafeNormal(); }
	}
	const bool bShield = ND < 1.8f && !O->bSprinting && !bSkill;
	FVector2D Target = O->Pos + (bSkill ? O->SkillDir * (0.34f + Sp * 0.03f) : F * (0.32f + Sp * 0.032f));
	// a kick: the ball is set up exactly where the boot will come through it in the clip
	if (O->bKicking) Target = MeshToPitch(O, O->KickContact);
	if (bShield) Target += Shield * (0.12f + 0.1f * Drib + 0.06f * Sty(O, EFootieStyle::PressProof));
	O->TouchTimer -= Dt;
	if (O->bKicking || Sp < 2.2f || bSkill)
	{
		// close control: the better the dribbler, the tighter the ball sticks
		const float K = O->bKicking || bSkill ? 14.f : FMath::Lerp(7.f, 12.5f, Drib);
		Ball->Vel = FVector((Target.X - Ball->Pos.X) * K + O->Vel.X * 0.8f, (Target.Y - Ball->Pos.Y) * K + O->Vel.Y * 0.8f, 0);
		Ball->Pos += Ball->Vel * Dt; Ball->Pos.Z = BallR;
	}
	else
	{
		const FVector2D Rel = XY(Ball->Pos) - O->Pos; const float Ahead = FVector2D::DotProduct(Rel, F), Lat = Rel.X * F.Y - Rel.Y * F.X;
		const FVector2D Want = O->WantVel.SizeSquared() > 0.1f ? O->WantVel.GetSafeNormal() : F;
		// a change of direction is answered with a touch straight away, not on the next stride
		const FVector2D BallDir = FVector2D(Ball->Vel.X, Ball->Vel.Y).GetSafeNormal();
		if (FVector2D::DotProduct(BallDir, Want) < 0.6f) O->TouchTimer = FMath::Min(O->TouchTimer, 0.04f + (1 - Drib) * 0.08f);
		// the touch is made by a boot: when one is due, wait for a foot to come through the ball (a few strides at most)
		bool bDue = O->TouchTimer <= 0 && (Ahead < 0.34f + Sp * 0.035f || FMath::Abs(Lat) > 0.45f || FVector2D::DotProduct(BallDir, Want) < 0.6f);
		int32 Foot = -1;
		{
			const FVector2D B2 = XY(Ball->Pos); float BestD = 0.34f;
			for (int32 k = 0; k < 2; ++k)
			{
				const FVector2D Fp = FootPitch(O, k == 0);
				// the bones move once a rendered frame, the sim steps faster: measure the foot over the time it took to move
				O->FootAge[k] += Dt;
				if (!Fp.Equals(O->FootPrev[k], 1e-4f))
				{
					O->FootVel[k] = O->FootAge[k] < 0.1f ? (Fp - O->FootPrev[k]) / O->FootAge[k] : FVector2D::ZeroVector;
					O->FootPrev[k] = Fp; O->FootAge[k] = 0.f;
				}
				const FVector2D FV = O->FootVel[k] - O->Vel;  // the foot swinging through, relative to the body
				const float D = FVector2D::Distance(Fp, B2);
				if (D < BestD && FVector2D::DotProduct(FV, F) > 0.4f) { BestD = D; Foot = k; }
			}
		}
		if (bDue && Foot < 0)
		{
			O->TouchWait += Dt;
			// no boot there yet: keep it on the run unless it is about to be overrun or has waited a stride
			if (Ahead > 0.18f && O->TouchWait < 0.3f && FVector2D::DotProduct(BallDir, Want) > 0.3f) bDue = false;
		}
		if (bDue)
		{
			O->TouchWait = 0.f;
			// the ball leaves from the boot that touched it
			if (Foot >= 0) { const FVector2D Fp = O->FootPrev[Foot] + F * (BallR + 0.03f); if (FVector2D::Distance(Fp, XY(Ball->Pos)) < 0.3f) { Ball->Pos.X = Fp.X; Ball->Pos.Y = Fp.Y; } }
			const FVector2D D = (F + Want * 1.4f).GetSafeNormal();
			const float T = FMath::Clamp(0.48f - O->Data.Dribbling / 380.f, 0.2f, 0.42f) * (O->bSprinting ? 1.3f : 1.f);
			const float AheadWant = (O->bSprinting ? 1.05f : 0.55f) + (1 - Drib) * 0.3f;
			float V = FMath::Clamp(Sp + (AheadWant - FMath::Max(0.f, Ahead)) / T + 0.95f * T * 0.5f, Sp * 0.95f, Sp * 1.45f + 1);
			// heavy touch: knocking it too far at full tilt, more likely for poor dribblers and under pressure
			const float PHeavy = O->bSprinting ? FMath::Clamp((0.72f - Drib) * 0.55f + (ND < 3.f ? 0.08f : 0.f), 0.f, 0.3f) * (1.f - 0.5f * Sty(O, EFootieStyle::Velvet)) : 0.f;
			if (FMath::FRand() < PHeavy * T * 2.f) V *= FMath::FRandRange(1.25f, 1.55f);
			Ball->Vel = FVector(D.X * V, D.Y * V, 0); Ball->Pos.Z = BallR; O->TouchTimer = T;
		}
		Ball->Step(Dt);
	}
	if (FVector2D::Distance(XY(Ball->Pos), O->Pos) > 2.6f || Ball->Pos.Z > 1.5f) Ball->Holder = nullptr;
}

void AFootieMatch::Acquire()
{
	if (Ball->Holder) return;
	AFootiePlayer* Best = nullptr; float BD = 1e9f; bool bHands = false;
	const bool bPassAir = PassInfo.Team >= 0;
	for (AFootiePlayer* P : AllPlayers())
	{
		if (P->Cooldown > 0 || P->Stun > 0.6f || (P->bKicking && P->PendingHit)) continue;
		// back-pass rule: a deliberate pass or throw-in from a teammate has to be played with the feet
		const bool bBackPass = PassInfo.Team == P->Team && PassInfo.From && PassInfo.From != P;
		const bool Hands = P->IsGK() && !bBackPass && InOwnBox(Teams[P->Team], P->Pos) && !(P->SaveWindow > 0 && P->SaveWill == 0);
		const FVector2D Fp = P->Pos + P->Forward() * 0.3f; const float D = FVector2D::Distance(XY(Ball->Pos), Fp);
		// interceptors stretch further for a pass meant for someone else
		const float Stretch = bPassAir && PassInfo.Team != P->Team ? 1.f + 0.28f * Sty(P, EFootieStyle::Interceptor) : 1.f;
		const float ReachH = Hands ? 2.5f + 0.25f * Sty(P, EFootieStyle::Claimer) : (Ball->Vel.Size() < 14 ? 1.25f : 0.75f), ReachD = (Hands ? 1.1f : 0.72f) * Stretch;
		if (D < ReachD && Ball->Pos.Z < ReachH && D < BD) { BD = D; Best = P; bHands = Hands; }
	}
	if (!Best) return;
	if (bHands) { KeeperCatch(Best); return; }
	if (bPassAir && PassInfo.Team != Best->Team && Sty(Best, EFootieStyle::Interceptor) > 0 && BD > 0.72f) Proc(Best, EFootieStyle::Interceptor);
	if (bPassAir && PassInfo.Team != Best->Team) { Rate(Best, 0.12f); Say(FString::Printf(TEXT("Cut out by %s."), *Best->Data.Name), 2.5f); }
	// first touch: the ball's pace relative to the player, its height, the pressure on him and his touch decide it
	const float Rel = (Ball->Vel - FVector(Best->Vel.X, Best->Vel.Y, 0)).Size();
	const float Skill = (Best->Data.Dribbling * 0.6f + Best->Data.Passing * 0.4f) / 100.f;
	const float Press = Pressure(Best) * (1.f - 0.6f * FMath::Min(1.f, Sty(Best, EFootieStyle::PressProof)));
	const bool bMeant = bPassAir && PassInfo.Team == Best->Team && PassInfo.To == Best;
	const float Hard = Rel / (bMeant ? 27.f : 19.f) + (Ball->Pos.Z > 0.5f ? (bMeant ? 0.18f : 0.3f) : 0.f) + Press * 0.25f;
	// your own receiver: hold sprint for a sharp touch pushed into space, jockey to kill it dead under the sole
	const bool bMine = Best == Controlled && !bAutoplay && Best->Team == UserTeam;
	const bool bStopTouch = bMine && Input.bJockey, bPushTouch = bMine && !bStopTouch && Input.bSprint && Input.Move.SizeSquared() > 0.05f;
	const float Q = Skill * 1.1f + 0.22f * Sty(Best, EFootieStyle::Velvet) - Hard * 0.8f + Rnd(-0.15f, 0.15f) + (bStopTouch ? 0.12f : 0.f) - (bPushTouch ? 0.06f : 0.f);
	if (Q < (bMeant ? -0.3f : -0.08f))
	{
		// it bounces off him
		Ball->Vel = Ball->Vel * -0.25f + FVector(Rnd(-3, 3), Rnd(-3, 3), 0) + FVector(Best->Vel.X, Best->Vel.Y, 0) * 0.7f; Ball->Vel.Z = FMath::Abs(Ball->Vel.Z) * 0.3f;
		Best->Cooldown = 0.35f; Ball->LastTouch = Best; LastTouchTeam = Best->Team; Rate(Best, -0.05f); return;
	}
	GainPossession(Best);
	if (Ball->Holder != Best) return;
	const FVector2D Want = Best == Controlled && !bAutoplay && Input.Move.SizeSquared() > 0.05f ? Input.Move.GetSafeNormal() : Best->WantVel.SizeSquared() > 1.f ? Best->WantVel.GetSafeNormal() : FVector2D::ZeroVector;
	if (Q < 0.3f)
	{
		// a heavy first touch: it gets away from him a little, there to be nicked
		const FVector2D D = (Want.IsNearlyZero() ? FVector2D(Ball->Vel.X, Ball->Vel.Y).GetSafeNormal() : Want);
		const float V = FMath::Lerp(4.5f, 2.f, FMath::Clamp(Q / 0.3f, 0.f, 1.f));
		Ball->Vel = FVector(D.X * V, D.Y * V, 0); Best->TouchTimer = 0.45f;
	}
	else if (bStopTouch)
	{
		// dead at his feet: shape to pick a pass, at the cost of momentum
		Ball->Vel = FVector(Best->Vel.X * 0.3f, Best->Vel.Y * 0.3f, 0); Best->TouchTimer = 0.25f;
	}
	else if (!Want.IsNearlyZero())
	{
		// a directional first touch: taken in stride, into the space he is heading for (a sharp touch knocks it further on)
		const float V = bPushTouch ? FMath::Max(Best->Speed() + 3.8f, 7.f) : FMath::Max(Best->Speed() + 1.2f, 3.f);
		Ball->Vel = FVector(Want.X * V, Want.Y * V, 0); Best->TouchTimer = 0.3f;
		if (Sty(Best, EFootieStyle::Velvet) > 0 && Rel > 12.f) Proc(Best, EFootieStyle::Velvet);
	}
}

bool AFootieMatch::OneTwoLive(int32 Team) const
{
	return OneTwoRunner.IsValid() && OneTwoRunner->Team == Team && Now() < OneTwoUntil && OneTwoRunner->CanAct();
}

bool AFootieMatch::ReturnOneTwo(AFootiePlayer* P, bool bThrough)
{
	AFootiePlayer* R = OneTwoRunner.Get(); if (!R || R == P) return false;
	FFootieTeam& T = Teams[P->Team];
	// into his path: ahead of him towards goal, weighted for him to run onto
	const FVector2D Run = (R->Vel.SizeSquared() > 4.f ? R->Vel.GetSafeNormal() : FVector2D(T.Dir, 0.f));
	const FVector2D At = R->Pos + (Run * 0.6f + (GoalOf(T) - R->Pos).GetSafeNormal() * 0.4f).GetSafeNormal() * (bThrough ? 7.f : 3.5f) + R->Vel * 0.35f;
	OneTwoRunner = nullptr;
	if (!Pass(P, R, bThrough ? EFootieKick::Through : EFootieKick::Pass, At)) return false;
	Say(FString::Printf(TEXT("%s and %s play the one-two!"), *R->Data.Name, *P->Data.Name), 2.5f);
	return true;
}

void AFootieMatch::CallRun(AFootiePlayer* P, const FVector2D& Dir)
{
	FFootieTeam& T = Teams[P->Team]; AFootiePlayer* Best = nullptr; float BS = -1e9f;
	const float MyP = Prog(T, P->Pos.X);
	for (AFootiePlayer* M : T.Players)
	{
		if (M == P || M->IsGK() || !M->CanAct()) continue;
		const FVector2D V = M->Pos - P->Pos; const float D = V.Size(); if (D < 4.f || D > 45.f) continue;
		const float Ahead = Prog(T, M->Pos.X) - MyP; if (Ahead < -0.04f) continue;
		const float Ang = FMath::Abs(FMath::FindDeltaAngleRadians(YawOf(Dir), YawOf(V)));
		const bool bForward = M->Data.Role == EFootieRole::ST || M->Data.Role == EFootieRole::W || M->Data.Role == EFootieRole::AM;
		const float S = Ahead * 6.f - Ang * 1.6f - D * 0.03f + (bForward ? 0.6f : 0.f) + M->Stamina * 0.4f;
		if (S > BS) { BS = S; Best = M; }
	}
	if (!Best) return;
	CalledRunner = Best; CalledRunUntil = Now() + 3.0; Best->RunTimer = 3.f;
	Say(FString::Printf(TEXT("%s makes the run."), *Best->Data.Name), 1.8f);
}

void AFootieMatch::BodyContact()
{
	// a loose ball that nobody takes does not pass through people: it comes off shins, bodies and backs
	if (Ball->Holder || Ball->Pos.Z > 1.85f) return;
	const FVector2D B = XY(Ball->Pos), V(Ball->Vel.X, Ball->Vel.Y);
	for (AFootiePlayer* P : AllPlayers())
	{
		if (!P || (P == LastKicker && Now() - LastKickTime < 0.25)) continue;
		const FVector2D Rel = B - P->Pos; const float D = Rel.Size(), R = 0.26f + BallR;
		if (D >= R || D < 1e-3f) continue;
		const FVector2D N = Rel / D;
		const FVector2D Vr = V - P->Vel; const float Vn = FVector2D::DotProduct(Vr, N);
		Ball->Pos.X = P->Pos.X + N.X * R; Ball->Pos.Y = P->Pos.Y + N.Y * R;
		if (Vn < 0.f)
		{
			const FVector2D Out = V - N * Vn * 1.45f; // most of the pace goes, it drops off him
			Ball->Vel.X = Out.X * 0.55f; Ball->Vel.Y = Out.Y * 0.55f; Ball->Vel.Z *= 0.5f;
			Ball->LastTouch = P; LastTouchTeam = P->Team;
			if (-Vn > 8.f) KickSfx(0.15f);
		}
	}
}

void AFootieMatch::SnapshotOffside(int32 Team, AFootiePlayer* Kicker)
{
	// teammates beyond the second-last defender, the ball and halfway when the ball is played
	FFootieTeam& T = Teams[Team];
	OffsideSet.Reset(); OffsideTeam = Team;
	const float Line = OffsideLine(T), Bp = Prog(T, Ball->Pos.X);
	for (AFootiePlayer* M : T.Players) { const float Mp = Prog(T, M->Pos.X); if (M != Kicker && Mp > 0.5f && Mp > Line + 0.004f && Mp > Bp + 0.004f) OffsideSet.Add(M); }
}

bool AFootieMatch::CallOffside(AFootiePlayer* P)
{
	if (!P || OffsideTeam != P->Team || !OffsideSet.Contains(P)) return false;
	Teams[P->Team].Offsides++; Flash(TEXT("OFFSIDE")); Sfx(WhistleSound, 0.8f); Say(FString::Printf(TEXT("The flag is up: %s is offside."), *P->Data.Name), 3.f);
	OffsideSet.Reset(); OffsideTeam = -1; ThrowInBy = nullptr;
	const FVector2D Spot = P->Pos; const int32 Side = 1 - P->Team;
	StopThen([this, Side, Spot]() { SetRestart(EFootieRestart::FreeKick, Side, Spot); });
	return true;
}

void AFootieMatch::GainPossession(AFootiePlayer* P)
{
	if (CallOffside(P)) return;
	OffsideSet.Reset(); OffsideTeam = -1; ThrowInBy = nullptr;
	if (PassInfo.Team >= 0)
	{
		if (PassInfo.Team == P->Team && PassInfo.From != P) { Teams[P->Team].PassesOk++; Rate(PassInfo.From, 0.04f); LastPasser = PassInfo.From; LastPassAt = Now(); }
		else if (PassInfo.Team != P->Team)
		{
			LastPasser = nullptr;
			if (UE_LOG_ACTIVE(LogTemp, Verbose) && PassInfo.From)
				UE_LOG(LogTemp, Verbose, TEXT("Footie pass lost: intercepted  kind %d  len %.1f m  launch %.1f m/s  after %.2f s  cut %.1f m from the passer  receiver %.1f m from the ball"),
					PassInfo.Kind, FVector2D::Distance(PassInfo.From->Pos, PassInfo.Target), PassInfo.Speed, Now() - PassInfo.At,
					FVector2D::Distance(PassInfo.From->Pos, P->Pos), PassInfo.To ? FVector2D::Distance(PassInfo.To->Pos, XY(Ball->Pos)) : -1.f);
		}
		PassInfo = FPassInfo();
	}
	else if (!Ball->LastTouch || Ball->LastTouch->Team != P->Team) LastPasser = nullptr;
	if (OneTwoRunner.IsValid() && (OneTwoRunner->Team != P->Team || OneTwoRunner.Get() == P)) OneTwoRunner = nullptr;
	if (CalledRunner.Get() == P || (CalledRunner.IsValid() && CalledRunner->Team != P->Team)) CalledRunner = nullptr;
	Ball->Holder = P; Ball->LastTouch = P; LastTouchTeam = P->Team; P->TouchTimer = 0.15f; P->GotBallAt = Now();
	Ball->Vel.Z = 0; if (Ball->Pos.Z > 0.6f) Ball->Pos.Z = BallR;
	if (P->Team == UserTeam && !P->IsGK()) SetControlled(P);
}

void AFootieMatch::KeeperCatch(AFootiePlayer* GK)
{
	OffsideSet.Reset(); PassInfo = FPassInfo();
	if (Ball->Vel.Size() > 24 && FMath::FRand() < 0.45f * (1.f - 0.4f * FMath::Min(1.f, Sty(GK, EFootieStyle::Claimer))))
	{
		Ball->Vel = FVector(-Ball->Vel.X * 0.25f, Ball->Vel.Y * 0.3f + Rnd(-6, 6), FMath::Abs(Ball->Vel.Z) * 0.4f + 2);
		GK->Cooldown = 0.6f; Ball->LastTouch = GK; LastTouchTeam = GK->Team; ThrowInBy = nullptr; Flash(TEXT("SAVED!"), 1.2f); Sfx(OohSound, 0.9f); KickSfx(0.4f); CrowdReact(1, 1 - GK->Team); return;
	}
	Ball->Holder = GK; Ball->LastTouch = GK; LastTouchTeam = GK->Team; Ball->Vel = FVector::ZeroVector; ThrowInBy = nullptr;
	GK->bHolding = true; GK->HoldTime = 0;
	// gather it: scooped off the floor, taken into the chest, or plucked out of the air
	if (!GK->bDiving)
	{
		const float Z = Ball->Pos.Z;
		if (UAnimSequenceBase* A = LoadAnim(Z < 0.45f ? GKScoopAnim : Z < 1.55f ? GKCatchChestAnim : GKCatchHighAnim)) GK->PlayOneShot(A, Z < 0.45f ? 0.12f : 0.06f);
	}
	if (LastShot.Team >= 0 && LastShot.Team != GK->Team && Now() - LastShot.At < 3.0)
	{
		Flash(TEXT("GREAT SAVE"), 1.2f); Sfx(OohSound, 0.9f); CrowdReact(1, 1 - GK->Team); LastShot.Team = -1; Rate(GK, 0.3f);
		Say(FString::Printf(TEXT("Held by %s. Safe hands."), *GK->Data.Name), 2.5f);
		if (Sty(GK, EFootieStyle::Claimer) > 0) Proc(GK, EFootieStyle::Claimer);
	}
}

void AFootieMatch::KeeperHold(AFootiePlayer* GK, float Dt)
{
	GK->HoldTime += Dt; GK->WantVel = FVector2D::ZeroVector;
	if (GK->bDiving) return;
	if (GK == Controlled && !bAutoplay) return;
	if (GK->HoldTime > (GK->Team == UserTeam ? 3.5f : 1.8f))
	{
		FFootieTeam& T = Teams[GK->Team];
		AFootiePlayer* Short = nullptr; float BO = -1;
		for (AFootiePlayer* P : T.Players) if (!P->IsGK() && FVector2D::Distance(P->Pos, GK->Pos) < 32) { const float O = Openness(T, P->Pos); if (O > BO) { BO = O; Short = P; } }
		GK->bHolding = false;
		if (Short && BO > 6 && FMath::FRand() < 0.4f) ThrowBall(GK, Short, true);
		else Pass(GK, nullptr, EFootieKick::Clear, FVector2D(FromProg(T, Rnd(0.52f, 0.66f)), Rnd(-14, 14)));
	}
}

void AFootieMatch::Saves()
{
	if (Ball->Holder) return;
	for (FFootieTeam& T : Teams) for (AFootiePlayer* GK : T.Players)
	{
		if (!GK->IsGK() || !GK->bDiving || GK->SaveWill != 1) continue;
		const FVector Body = PitchToWorld.InverseTransformPosition(GK->GetActorLocation()) / 100.f;
		if (FVector::Dist(Ball->Pos, Body) < 1.15f)
		{
			if (Ball->Vel.Size() < 20 && FMath::FRand() < 0.55f) { KeeperCatch(GK); GK->bHolding = true; }
			else
			{
				Ball->Vel = FVector(-Ball->Vel.X * 0.3f, Ball->Vel.Y * 0.4f + Rnd(-6, 6), FMath::Abs(Ball->Vel.Z) * 0.5f + Rnd(1, 3)); Ball->LastTouch = GK; LastTouchTeam = GK->Team; ThrowInBy = nullptr;
				Flash(TEXT("SAVED!"), 1.2f); Sfx(OohSound, 0.9f); KickSfx(0.4f); CrowdReact(1, 1 - GK->Team);
				Say(FString::Printf(TEXT("What a save from %s!"), *GK->Data.Name), 3.f);
			}
			Rate(GK, 0.35f); Shake(0.3f); if (Sty(GK, EFootieStyle::Reflexes) > 0) Proc(GK, EFootieStyle::Reflexes);
			LastShot.Team = -1; GK->SaveWill = -1; PassInfo = FPassInfo();
		}
	}
}

void AFootieMatch::Blocks()
{
	if (Ball->Holder || Ball->Vel.Size() < 11) return;
	const double T = Now();
	for (AFootiePlayer* P : AllPlayers())
	{
		if (P->IsGK() || (P == LastKicker && T - LastKickTime < 0.4) || BlockUntil.FindRef(P) > T) continue;
		const FVector2D D = XY(Ball->Pos) - P->Pos;
		if (D.SizeSquared() < 0.36f * 0.36f && Ball->Pos.Z < 1.85f && Ball->Pos.Z > 0.15f)
		{
			if (CallOffside(P)) return;
			BlockUntil.Add(P, T + 0.4); ThrowInBy = nullptr;
			const FVector2D N = D.GetSafeNormal(); const float VN = Ball->Vel.X * N.X + Ball->Vel.Y * N.Y;
			Ball->Vel += FVector(N.X, N.Y, 0) * (-1.4f * FMath::Min(0.f, VN));
			Ball->Vel = Ball->Vel * 0.38f + FVector(Rnd(-2, 2), Rnd(-2, 2), Rnd(0, 2));
			Ball->LastTouch = P; LastTouchTeam = P->Team; PassInfo = FPassInfo();
		}
	}
}

void AFootieMatch::Headers()
{
	if (Ball->Holder || Ball->Pos.Z < 1.35f || Ball->Pos.Z > 2.75f || Ball->Vel.Size() < 4) return;
	for (AFootiePlayer* P : AllPlayers())
	{
		if (!P->CanAct() || P->Cooldown > 0 || (P->IsGK() && InOwnBox(Teams[P->Team], P->Pos))) continue;
		if (FVector2D::Distance(XY(Ball->Pos), P->Pos) > 0.75f + 0.2f * Sty(P, EFootieStyle::Aerial)) continue;
		if (CallOffside(P)) return; // an offside player cannot win the header either
		FFootieTeam& T = Teams[P->Team]; const FVector2D G = GoalOf(T);
		P->Cooldown = 0.5f; LastTouchTeam = P->Team; Ball->LastTouch = P; ThrowInBy = nullptr;
		P->LaunchCharacter(FVector(0, 0, 320), false, true);
		if (!HeaderAnim.IsNull()) P->PlayOneShot(HeaderAnim.LoadSynchronous(), FMath::Max(0.f, HeaderContactTime - 0.15f));
		KickSfx(0.35f);
		FVector V;
		if (FMath::Abs(P->Pos.X - G.X) < 18 && FMath::Abs(P->Pos.Y) < 15)
		{
			const float Air = Sty(P, EFootieStyle::Aerial);
			V = (FVector(G.X, Rnd(-3, 3) * (1.f - 0.3f * FMath::Min(1.f, Air)), Rnd(0.3f, 2.1f) * (1.f - 0.25f * FMath::Min(1.f, Air))) - Ball->Pos).GetSafeNormal() * (Rnd(11, 16) + 2.5f * Air); T.Shots++;
			LastShot.Team = P->Team; LastShot.At = Now();
			if (Air > 0) Proc(P, EFootieStyle::Aerial);
			Say(FString::Printf(TEXT("%s rises highest!"), *P->Data.Name), 2.5f);
		}
		else { const FVector2D A = (G - P->Pos).GetSafeNormal(); V = FVector(A.X, A.Y, 0) * Rnd(12, 17); V.Z = Rnd(3, 6); }
		const bool bFlick = !(FMath::Abs(P->Pos.X - G.X) < 18 && FMath::Abs(P->Pos.Y) < 15);
		// a team-mate's cross or lofted ball met with the head is a completed pass
		if (PassInfo.Team == P->Team && PassInfo.From && PassInfo.From != P) { T.PassesOk++; Rate(PassInfo.From, 0.04f); }
		Ball->Kick(V, FVector::ZeroVector, P); PassInfo = FPassInfo();
		if (bFlick) SnapshotOffside(P->Team, P); else { OffsideSet.Reset(); OffsideTeam = -1; } // a flick-on is a pass: offside applies
		return;
	}
}

// ====================================================================== actions
bool AFootieMatch::Pass(AFootiePlayer* P, AFootiePlayer* To, EFootieKick Kind, TOptional<FVector2D> At, float Power)
{
	if (!P || (!P->CanAct() && !P->bHolding)) return false;
	FVector2D Target = At.IsSet() ? At.GetValue() : (To ? To->Pos + To->Vel * (Kind == EFootieKick::Pass ? 0.45f : 0.9f) : P->Pos + P->Forward() * 20.f);
	const bool bLofted = Kind == EFootieKick::Cross || Kind == EFootieKick::Clear;
	P->bHolding = false;
	// a pass against the way the body faces takes longer to wind up
	const float BodyAng = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector2D::DotProduct(P->Forward(), (Target - P->Pos).GetSafeNormal()), -1.f, 1.f)));
	P->KickFaceYaw = PitchYawToWorldYaw(YawOf(Target - P->Pos));
	const float Lead = (bLofted ? 0.34f : 0.26f) + FMath::Max(0.f, BodyAng - 70.f) / 110.f * 0.12f;
	P->StartKick(Kind, Lead, KickWithLeft(P, Target), [this, P, To, Kind, Target, bLofted, At, Power, BodyAng]()
	{
		if (Ball->Holder != P && FVector2D::Distance(XY(Ball->Pos), P->Pos) > 1.5f) return; // whiff
		const bool bThrough = Kind == EFootieKick::Through, bCross = Kind == EFootieKick::Cross;
		// lead a moving receiver by the time the ball takes to get there
		FVector2D Tgt = Target;
		if (To && !At.IsSet())
		{
			const float D0 = FVector2D::Distance(XY(Ball->Pos), To->Pos);
			// lead him by where he will be, but a pass to feet never runs away from him: he also comes to meet it
			const float Travel = FMath::Clamp(D0 / (bLofted ? 16.f : 11.f), 0.2f, 2.2f);
			Tgt = To->Pos + To->Vel * (bThrough || bLofted ? Travel : FMath::Min(Travel, 0.7f) * 0.6f);
		}
		// error: passing skill, pressure, body shape, a first-time ball, sprinting and the weaker foot
		const float PP = 1.f - 0.6f * FMath::Min(1.f, Sty(P, EFootieStyle::PressProof));
		const bool bFirstTime = P->GotBallAt >= 0 && Now() - P->GotBallAt < 0.35;
		const FVector2D Dir0 = (Tgt - XY(Ball->Pos)).GetSafeNormal(), Fw = P->Forward();
		const float Side = Fw.X * Dir0.Y - Fw.Y * Dir0.X;                       // > 0: to the player's left
		const bool bWeak = FMath::Abs(Side) > 0.35f && ((Side > 0) != P->Data.bLeftFooted);
		float Acc = (1 - P->Data.Passing / 100.f) * 0.09f + Pressure(P) * 0.05f * PP + (P->bSprinting ? 0.02f : 0)
			+ FMath::Max(0.f, BodyAng - 60.f) / 120.f * 0.05f + (bFirstTime ? 0.03f * (1.f - 0.6f * FMath::Min(1.f, Sty(P, EFootieStyle::Maestro))) : 0.f);
		if (bWeak) Acc *= 1.f + (5 - P->Data.WeakFoot) * 0.14f;
		if (!bLofted) Acc *= 1.f - 0.25f * Sty(P, EFootieStyle::Maestro);
		else if (bCross) Acc *= 1.f - 0.4f * FMath::Min(1.f, Sty(P, EFootieStyle::Whip));
		else Acc *= 1.f - 0.4f * FMath::Min(1.f, Sty(P, EFootieStyle::Pinger));
		if (PassAssist == 2 && P == Controlled && !bAutoplay) Acc *= 0.8f; // manual passes go exactly where aimed, give or take the strike
		else if (PassAssist == 0 && P->Team == UserTeam && !bAutoplay && To) Acc *= 0.6f; // assisted: to the man you picked
		FVector2D D = Tgt - XY(Ball->Pos); const float Dist = D.Size(); D = D.GetSafeNormal().GetRotated(FMath::RadiansToDegrees(Rnd(-1, 1) * Acc));
		FVector Vel, Spin = FVector::ZeroVector;
		if (!bLofted)
		{
			// an assisted pass arrives at a comfortable pace; a charged one is driven firmer
			// weighted to arrive at a crisp pace: solve the launch speed against the ball's real rolling friction
			// (dv/dx = -(Roll + k v^2) / v, k = 0.6 Drag, as in AFootieBall::Integrate)
			const float Arrive = Power > 0.05f ? FMath::Lerp(7.5f, 14.f, Power) : bThrough ? 9.f : 8.f;
			const float K = Footie::Drag * 0.6f, E = FMath::Exp(2.f * K * Dist);
			const float V0 = FMath::Clamp(FMath::Sqrt(((Footie::Roll + K * Arrive * Arrive) * E - Footie::Roll) / K) * (1 + Rnd(-0.03f, 0.03f) * (1 + Acc * 5)), 7.f, 31.f);
			Vel = FVector(D.X * V0, D.Y * V0, Dist > 22 ? 1.2f : 0.2f);
		}
		else
		{
			const FVector2D Land = XY(Ball->Pos) + D * Dist * (1 + Rnd(-1, 1) * Acc * 0.75f);
			const float Elev = bCross ? (Sty(P, EFootieStyle::Whip) > 0 ? 0.36f : 0.5f) : 0.62f;
			Vel = AFootieBall::SolveLob(Ball->Pos, FVector(Land.X, Land.Y, 0), Elev);
			// crosses curl away from the keeper, lofted balls carry backspin and check up
			if (bCross) { const float Curl = (P->Data.bLeftFooted ? 1.f : -1.f) * (1.f + 0.5f * Sty(P, EFootieStyle::Whip)); Spin = FVector(0, 0, Curl * 9.f); }
		}
		Ball->Kick(Vel, Spin, P); LastKicker = P; LastKickTime = Now(); LastTouchTeam = P->Team;
		KickSfx(FMath::Clamp(Vel.Size() / 32.f, 0.f, 1.f));
		if (P == Controlled) Rumble(bLofted ? 0.3f : 0.16f, 0.09f);
		if (bCross && Sty(P, EFootieStyle::Whip) > 0) Proc(P, EFootieStyle::Whip);
		else if (bLofted && Dist > 35.f && Sty(P, EFootieStyle::Pinger) > 0) Proc(P, EFootieStyle::Pinger);
		else if (bThrough && Sty(P, EFootieStyle::Maestro) > 0) Proc(P, EFootieStyle::Maestro);
		if (bCross) Say(FString::Printf(TEXT("%s swings it into the box..."), *P->Data.Name), 2.5f);
		else if (bThrough) Say(FString::Printf(TEXT("%s threads one through!"), *P->Data.Name), 2.5f);
		FFootieTeam& T = Teams[P->Team]; T.Passes++;
		AFootiePlayer* Recv = To;
		if (!Recv) { float BD = 1e9f; for (AFootiePlayer* M : T.Players) if (M != P) { const float DD = FVector2D::Distance(M->Pos, Tgt); if (DD < BD) { BD = DD; Recv = M; } } }
		PassInfo.Team = P->Team; PassInfo.To = Recv; PassInfo.From = P;
		PassInfo.Target = Tgt; PassInfo.At = Now(); PassInfo.Speed = Vel.Size(); PassInfo.Kind = (int32)Kind;
		SnapshotOffside(P->Team, P);
		P->Cooldown = 0.3f;
		if (P->Team == UserTeam && Recv) SetControlled(Recv);
	});
	return true;
}

bool AFootieMatch::Shoot(AFootiePlayer* P, float AimY, float AimZ, float Power, bool bFinesse)
{
	if (!P || (!P->CanAct() && !P->bHolding)) return false;
	FFootieTeam& T = Teams[P->Team]; const FVector2D G = GoalOf(T);
	const FVector Target(G.X + T.Dir * 0.2f, AimY, AimZ);
	const FVector2D ToTgt = (FVector2D(Target.X, Target.Y) - P->Pos).GetSafeNormal();
	const float BodyAng = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector2D::DotProduct(P->Forward(), ToTgt), -1.f, 1.f)));
	P->KickFaceYaw = PitchYawToWorldYaw(YawOf(FVector2D(Target.X, Target.Y) - P->Pos));
	const float Lead = 0.34f + FMath::Max(0.f, BodyAng - 60.f) / 120.f * 0.14f;
	// the keeper gets set as the striker shapes to shoot
	for (AFootiePlayer* Q : Teams[1 - P->Team].Players)
		if (Q && Q->IsGK() && Q->CanAct() && !Q->bHolding && FVector2D::Distance(Q->Pos, P->Pos) < 38.f)
			if (UAnimSequenceBase* A = LoadAnim(GKSetAnim)) Q->PlayOneShot(A, 0.f);
	P->StartKick(Power > 0.8f ? EFootieKick::Power : EFootieKick::Shot, Lead + (Power > 0.8f ? 0.08f : 0.f), KickWithLeft(P, FVector2D(Target.X, Target.Y)), [this, P, Target, Power, bFinesse, BodyAng]()
	{
		if (Ball->Holder != P && FVector2D::Distance(XY(Ball->Pos), P->Pos) > 1.6f) return;
		FFootieTeam& T = Teams[P->Team];
		const float DistG = FVector2D::Distance(P->Pos, GoalOf(T));
		const bool bBox = DistG < 17.f, bFirstTime = P->GotBallAt >= 0 && Now() - P->GotBallAt < 0.35;
		const float PP = 1.f - 0.6f * FMath::Min(1.f, Sty(P, EFootieStyle::PressProof));
		const float Skill = P->Data.Shooting / 100.f, Press = Pressure(P) * PP, Air = Ball->Pos.Z > 0.45f ? 1.f : 0.f;
		const float Over = FMath::Max(0.f, Power - 0.78f) * 3.2f * (1.f - 0.45f * FMath::Min(1.f, Sty(P, EFootieStyle::Rocket)));
		// weaker foot and an awkward body shape both cost accuracy
		const FVector2D Fw = P->Forward(), Dir0 = (FVector2D(Target.X, Target.Y) - P->Pos).GetSafeNormal();
		const float Side = Fw.X * Dir0.Y - Fw.Y * Dir0.X;
		const bool bWeak = FMath::Abs(Side) > 0.3f && ((Side > 0) != P->Data.bLeftFooted);
		float Err = 1.f + (bWeak ? (5 - P->Data.WeakFoot) * 0.16f : 0.f) + FMath::Max(0.f, BodyAng - 50.f) / 90.f * 0.5f + (bFirstTime ? 0.15f : 0.f);
		if (bBox) Err *= 1.f - 0.22f * Sty(P, EFootieStyle::Poacher);
		if (bFinesse) Err *= 1.f - 0.2f * Sty(P, EFootieStyle::Curler);
		const float SY = ((1 - Skill) * 1.7f + Press * 0.9f + Over * 0.7f + (P->bSprinting ? 0.3f : 0) + Air * 0.6f - (bFinesse ? 0.2f : 0)) * Err;
		const float SZ = ((1 - Skill) * 0.7f + Over * 0.9f + Press * 0.3f + Air * 0.5f) * Err;
		FVector Tg = Target; Tg.Y += Gauss() * SY * 0.5f; Tg.Z = FMath::Clamp(Tg.Z + Gauss() * SZ * 0.6f + Over * 0.6f, 0.15f, 4.5f);
		float Speed = FMath::Lerp(17.f, 34.f, Power) * (0.86f + Skill * 0.18f) * (1.f + 0.05f * Sty(P, EFootieStyle::Rocket));
		if (bFinesse) Speed *= 0.74f;
		if (Air > 0) Speed *= 0.92f;
		FVector Spin = FVector::ZeroVector;
		if (bFinesse) { const float Curl = -FMath::Sign(Tg.Y == 0 ? 1.f : Tg.Y) * FMath::Sign(Tg.X - Ball->Pos.X); Spin = FVector(0, 0, Curl * 30.f * (1.f + 0.3f * Sty(P, EFootieStyle::Curler))); }
		else if (Power > 0.82f) Spin = FVector(0, 0, Rnd(-7.f, 7.f)); // a driven shot moves about in the air
		FVector Vel = AFootieBall::SolveShot(Ball->Pos, Tg, Speed, Spin);
		for (int32 k = 0; k < 3 && Vel.Z / Vel.Size() > 0.38f && Speed < 36; ++k) { Speed = FMath::Min(36.f, Speed * 1.18f); Vel = AFootieBall::SolveShot(Ball->Pos, Tg, Speed, Spin); }
		Ball->Kick(Vel, Spin, P); LastKicker = P; LastKickTime = Now(); LastTouchTeam = P->Team; PassInfo = FPassInfo(); OffsideSet.Reset();
		KickSfx(0.6f + Power * 0.4f); LastShot.Team = P->Team; LastShot.At = Now();
		if (Power > 0.8f) Shake(0.22f);
		if (P == Controlled) Rumble(0.3f + 0.5f * Power, 0.18f);
		const bool bOn = FMath::Abs(Tg.Y) < GoalHalfW && Tg.Z < GoalH;
		T.Shots++; if (bOn) { T.OnTarget++; Rate(P, 0.1f); } else Rate(P, -0.04f);
		if (bFinesse && Sty(P, EFootieStyle::Curler) > 0) Proc(P, EFootieStyle::Curler);
		else if (Power > 0.82f && Sty(P, EFootieStyle::Rocket) > 0) Proc(P, EFootieStyle::Rocket);
		else if (bBox && Sty(P, EFootieStyle::Poacher) > 0) Proc(P, EFootieStyle::Poacher);
		Say(DistG > 22.f ? FString::Printf(TEXT("%s lets fly from distance!"), *P->Data.Name) : bFinesse ? FString::Printf(TEXT("%s tries to bend one in..."), *P->Data.Name)
			: FString::Printf(TEXT("%s shoots!"), *P->Data.Name), 2.5f);
		P->Cooldown = 0.35f;
	});
	return true;
}

void AFootieMatch::ThrowBall(AFootiePlayer* P, AFootiePlayer* To, bool bFromHands)
{
	const FVector2D Tgt = To ? To->Pos + To->Vel * 0.5f : P->Pos + P->Forward() * 12.f;
	const FVector From(P->Pos.X, P->Pos.Y, bFromHands ? 1.6f : 2.0f);
	FVector2D D = Tgt - FVector2D(From.X, From.Y); const float Dist = D.Size(); D = D.GetSafeNormal();
	const float V = FMath::Clamp(FMath::Sqrt(Gravity * Dist / FMath::Sin(1.0f)) * 0.92f, 6.f, bFromHands ? 26.f : 19.f);
	Ball->Holder = nullptr; Ball->Place(From.X, From.Y, From.Z);
	Ball->Kick(FVector(D.X * V * FMath::Cos(0.5f), D.Y * V * FMath::Cos(0.5f), V * FMath::Sin(0.5f)), FVector::ZeroVector, P);
	LastKicker = P; LastKickTime = Now();
	PassInfo.Team = P->Team; PassInfo.To = To; PassInfo.From = P; LastTouchTeam = P->Team; Teams[P->Team].Passes++;
	P->Cooldown = 0.5f; P->bHolding = false; OffsideSet.Reset(); OffsideTeam = -1; // no offside from a throw-in
	ThrowInBy = bFromHands ? nullptr : P;
	if (P->Team == UserTeam && To) SetControlled(To);
	State = EFootieState::Play;
}

void AFootieMatch::StandingTackle(AFootiePlayer* D)
{
	if (!D->CanAct() || D->Cooldown > 0) return;
	D->Cooldown = 0.9f;
	D->StartKick(EFootieKick::Tackle, 0.2f, D->Data.bLeftFooted, [this, D]()
	{
		AFootiePlayer* O = Ball->Holder; if (!O || O->Team == D->Team) return;
		if (FVector2D::Distance(XY(Ball->Pos), D->Pos) > 1.5f) { D->Stun = 0.45f; return; }
		if (O->bHolding) { Foul(D, O, 1); return; } // the keeper has it in his hands: hands off
		const bool bBehind = FVector2D::DotProduct(O->Forward(), (D->Pos - O->Pos).GetSafeNormal()) < -0.5f;
		// timing matters: a ball away from the carrier's feet is there to be taken
		const float Exposed = FMath::Clamp((FVector2D::Distance(XY(Ball->Pos), O->Pos) - 0.55f) / 0.8f, 0.f, 1.f);
		const float PWin = FMath::Clamp(0.42f + (D->Data.Defending - O->Data.Dribbling) / 100.f * 0.8f - (bBehind ? 0.25f : 0) + (O->bSprinting ? 0.1f : 0)
			+ Exposed * 0.2f + 0.1f * Sty(D, EFootieStyle::Anticipate) - 0.08f * Sty(O, EFootieStyle::PressProof), 0.12f, 0.9f);
		if (FMath::FRand() < PWin)
		{
			Ball->Holder = nullptr; O->Stun = 0.45f; LastTouchTeam = D->Team; Ball->LastTouch = D; KickSfx(0.25f);
			const FVector2D F = D->Forward() * Rnd(2, 5) + FVector2D(Rnd(-1.5f, 1.5f), Rnd(-1.5f, 1.5f));
			Ball->Vel = FVector(F.X, F.Y, 0);
			Rate(D, 0.15f); Rate(O, -0.05f); if (D == Controlled || O == Controlled) Rumble(0.5f, 0.2f);
			Say(FString::Printf(TEXT("Well won by %s."), *D->Data.Name), 2.5f);
			if (FMath::FRand() < 0.45f + 0.3f * FMath::Min(1.f, Sty(D, EFootieStyle::Anticipate))) GainPossession(D);
			if (Sty(D, EFootieStyle::Anticipate) > 0) Proc(D, EFootieStyle::Anticipate);
		}
		else if (bBehind && FMath::FRand() < 0.4f) Foul(D, O, FMath::FRand() < 0.4f ? 2 : 1);
		else D->Stun = 0.5f;
	});
}

void AFootieMatch::SlideTackle(AFootiePlayer* D)
{
	if (!D->CanAct() || D->Cooldown > 0) return;
	D->Cooldown = 1.6f;
	const FVector2D Aim = (XY(Ball->Pos) + FVector2D(Ball->Vel.X, Ball->Vel.Y) * 0.25f - D->Pos).GetSafeNormal();
	D->KickFaceYaw = PitchYawToWorldYaw(YawOf(Aim));
	// a low lunge along the ground, leg sweeping through the ball
	D->LaunchCharacter(PitchDirToWorld(Aim) * 820.f, true, false);
	D->StartKick(EFootieKick::Clear, 0.22f, D->Data.bLeftFooted, [this, D, Aim]()
	{
		D->Stun = 0.75f; // back on their feet
		const float Dist = FVector2D::Distance(XY(Ball->Pos), D->Pos);
		AFootiePlayer* O = Ball->Holder;
		if (Dist > 1.9f || Ball->Pos.Z > 0.8f)
		{
			// missed the ball: a late or from-behind lunge on the carrier is a foul
			if (O && O->Team != D->Team && FVector2D::Distance(O->Pos, D->Pos) < 1.6f)
			{
				const bool bBehind = FVector2D::DotProduct(O->Forward(), (D->Pos - O->Pos).GetSafeNormal()) < -0.3f;
				if (bBehind || FMath::FRand() < 0.5f) Foul(D, O, bBehind ? 3 : 2);
			}
			return;
		}
		if (!O || O->Team == D->Team)
		{
			Ball->Kick(FVector(Aim.X, Aim.Y, 0.f) * Rnd(8.f, 13.f) + FVector(Rnd(-2, 2), Rnd(-2, 2), Rnd(0.f, 1.5f)), FVector::ZeroVector, D);
			LastTouchTeam = D->Team; KickSfx(0.5f); PassInfo = FPassInfo();
			return;
		}
		if (O->bHolding) { Foul(D, O, 2); return; } // sliding in on a keeper holding the ball
		const bool bBehind = FVector2D::DotProduct(O->Forward(), (D->Pos - O->Pos).GetSafeNormal()) < -0.3f;
		const float PWin = FMath::Clamp(0.55f + (D->Data.Defending - O->Data.Dribbling) / 100.f * 0.8f - (bBehind ? 0.35f : 0) + (O->bSprinting ? 0.05f : 0)
			+ 0.12f * Sty(D, EFootieStyle::Slider), 0.12f, 0.92f);
		if (FMath::FRand() < PWin)
		{
			Rate(D, 0.18f); Rate(O, -0.05f); if (D == Controlled || O == Controlled) Rumble(0.65f, 0.25f); if (Sty(D, EFootieStyle::Slider) > 0) Proc(D, EFootieStyle::Slider);
			Say(FString::Printf(TEXT("Superb sliding challenge from %s!"), *D->Data.Name), 2.5f);
			Ball->Holder = nullptr; O->Stun = 0.9f; LastTouchTeam = D->Team; Ball->LastTouch = D;
			Ball->Kick(FVector(Aim.X, Aim.Y, 0.f) * Rnd(5.f, 10.f) + FVector(Rnd(-3, 3), Rnd(-3, 3), Rnd(0.f, 1.f)), FVector::ZeroVector, D);
			KickSfx(0.55f); Excite = FMath::Max(Excite, 0.6f); PassInfo = FPassInfo();
		}
		else if (Sty(D, EFootieStyle::Slider) > 0 && !bBehind && FMath::FRand() < 0.4f) { O->Stun = 0.4f; D->Stun = 0.6f; } // clean, just mistimed
		else Foul(D, O, bBehind ? 3 : 2);
	});
}

bool AFootieMatch::Chip(AFootiePlayer* P, float AimY, float Power)
{
	if (!P || !P->CanAct()) return false;
	FFootieTeam& T = Teams[P->Team]; const FVector2D G = GoalOf(T);
	P->KickFaceYaw = PitchYawToWorldYaw(YawOf(G - P->Pos));
	P->StartKick(EFootieKick::Shot, 0.3f, P->Data.bLeftFooted, [this, P, AimY, Power]()
	{
		if (Ball->Holder != P && FVector2D::Distance(XY(Ball->Pos), P->Pos) > 1.6f) return;
		FFootieTeam& T = Teams[P->Team]; const FVector2D G = GoalOf(T);
		// a lofted ball that drops under the bar: land just inside the goal
		const float Skill = P->Data.Shooting / 100.f, Err = (1 - Skill) * 1.6f + Pressure(P) * 0.8f;
		const FVector Land(G.X - T.Dir * (0.8f + Rnd(-1.f, 1.f) * Err), FMath::Clamp(AimY, -GoalHalfW + 0.6f, GoalHalfW - 0.6f) + Gauss() * Err * 0.6f, 0.f);
		const FVector Vel = AFootieBall::SolveLob(Ball->Pos, Land, FMath::Lerp(0.72f, 0.95f, FMath::Clamp(Power, 0.f, 1.f)));
		Ball->Kick(Vel, FVector(0, 0, 0), P); LastKicker = P; LastKickTime = Now(); LastTouchTeam = P->Team; PassInfo = FPassInfo(); OffsideSet.Reset();
		KickSfx(0.45f); LastShot.Team = P->Team; LastShot.At = Now(); T.Shots++; if (FMath::Abs(Land.Y) < GoalHalfW) T.OnTarget++;
		P->Cooldown = 0.35f;
	});
	return true;
}

void AFootieMatch::Foul(AFootiePlayer* D, AFootiePlayer* Victim, int32 Severity)
{
	Teams[D->Team].Fouls++;
	const int32 Side = Victim->Team; const FFootieTeam& T = Teams[Side];
	FVector2D Spot(FMath::Clamp(Victim->Pos.X, -HalfL + 1, HalfL - 1), FMath::Clamp(Victim->Pos.Y, -HalfW + 1, HalfW - 1));
	const FVector2D G = GoalOf(T);
	const bool bPen = FMath::Abs(Spot.X - G.X) < BoxDepth && FMath::Abs(Spot.Y) < BoxHalfW;
	Sfx(WhistleSound, 0.9f); Sfx(BooSound, 0.7f); CrowdReact(2, Side);

	// card: reckless challenges are booked, dangerous ones (or denying a clear chance) can be red
	const bool bClearChance = Prog(T, Victim->Pos.X) > 0.78f && FMath::Abs(Victim->Pos.Y) < 18.f && BallHolder() == Victim;
	int32 Card = 0; // 1 yellow, 2 red
	const float R = FMath::FRand();
	if (Severity >= 3) Card = R < 0.25f ? 2 : R < 0.85f ? 1 : 0;
	else if (Severity == 2) Card = R < 0.55f ? 1 : 0;
	else Card = R < 0.08f ? 1 : 0;
	if (bClearChance && Severity >= 2 && !D->IsGK() && FMath::FRand() < 0.5f) Card = 2;
	if (Card == 1 && ++D->Yellows >= 2) Card = 2;
	if (D->IsGK() && Card == 2) Card = 1; // keep both keepers on (no substitutes)
	if (Card) { Teams[D->Team].Yellows += Card == 1 ? 1 : 0; Teams[D->Team].Reds += Card == 2 ? 1 : 0; }
	Rate(D, Card == 2 ? -1.5f : Card == 1 ? -0.3f : -0.1f);
	Say(Card == 2 ? FString::Printf(TEXT("Off! %s sees red, and %s are down to ten."), *D->Data.Name, *Teams[D->Team].Def.Name)
		: Card == 1 ? FString::Printf(TEXT("%s goes into the book."), *D->Data.Name)
		: bPen ? FString::Printf(TEXT("Penalty! %s brings down %s."), *D->Data.Name, *Victim->Data.Name)
		: FString::Printf(TEXT("Foul by %s on %s."), *D->Data.Name, *Victim->Data.Name), 3.5f);

	// advantage: the fouled side still has the ball in the opposition half -> play on for a moment
	const bool bAdvantage = !bPen && Card < 2 && BallHolder() == Victim && Prog(T, Victim->Pos.X) > 0.5f && Severity < 3;
	if (bAdvantage)
	{
		AdvantageTeam = Side; AdvantageUntil = Now() + 2.5; AdvantageSpot = Spot;
		Victim->Stun = 0.25f;
		Flash(Card == 1 ? FString::Printf(TEXT("ADVANTAGE   (yellow card: %s)"), *D->Data.Name) : FString(TEXT("ADVANTAGE")), 1.6f,
			Card == 1 ? FLinearColor(0.55f, 0.45f, 0.02f) : FLinearColor(0.02f, 0.03f, 0.06f));
		return;
	}
	Victim->Stun = 1.2f;
	if (Card == 2) Flash(FString::Printf(TEXT("RED CARD   %d %s"), D->Data.Number, *D->Data.Name), 2.6f, FLinearColor(0.6f, 0.02f, 0.03f));
	else if (Card == 1) Flash(FString::Printf(TEXT("YELLOW CARD   %d %s"), D->Data.Number, *D->Data.Name), 2.2f, FLinearColor(0.6f, 0.5f, 0.02f));
	else Flash(bPen ? TEXT("PENALTY!") : TEXT("FOUL"));
	if (Card == 2) SendOff(D);
	const int32 Dir = T.Dir;
	StopThen([this, bPen, Side, Spot, Dir]()
	{
		if (bPen) { Flash(TEXT("PENALTY!"), 1.5f); SetRestart(EFootieRestart::Penalty, Side, FVector2D(Dir * (HalfL - PenSpot), 0)); }
		else SetRestart(EFootieRestart::FreeKick, Side, Spot);
	}, Card ? 2.4f : 1.2f);
}

void AFootieMatch::SendOff(AFootiePlayer* P)
{
	if (!P) return;
	FFootieTeam& T = Teams[P->Team];
	T.Players.Remove(P);
	// drop every reference to the player, then remove them (replays restart their buffer)
	if (Controlled == P) Controlled = nullptr;
	if (Taker == P) Taker = nullptr;
	if (LastKicker == P) LastKicker = nullptr;
	if (PassInfo.To == P) PassInfo.To = nullptr;
	if (Ball->Holder == P) Ball->Holder = nullptr;
	if (Ball->LastTouch == P) Ball->LastTouch = nullptr;
	if (ThrowInBy == P) ThrowInBy = nullptr;
	Celebrators.Remove(P); BlockUntil.Remove(P); ChasePoint.Remove(P); OffsideSet.Remove(P); RestartTarget.Remove(P); RestartFace.Remove(P);
	Frames.Reset(); AnimEvents.Reset();
	P->Destroy();
	if (P->Team == UserTeam && !bAutoplay) SwitchPlayer();
}

// ====================================================================== rules / flow
void AFootieMatch::StopThen(TFunction<void()> Fn, float Delay)
{
	Pending = MoveTemp(Fn); PendingAt = StateTime + Delay; State = EFootieState::Stopped; Ball->Holder = nullptr;
}

void AFootieMatch::Rules()
{
	if (Pending) return;
	if (AdvantageTeam >= 0)
	{
		AFootiePlayer* H = Ball->Holder;
		if (H && H->Team != AdvantageTeam && Now() < AdvantageUntil)
		{
			// advantage did not accrue: bring it back for the free kick
			const int32 Side = AdvantageTeam; const FVector2D Spot = AdvantageSpot; AdvantageTeam = -1;
			Sfx(WhistleSound, 0.9f); Flash(TEXT("FREE KICK"), 1.4f);
			StopThen([this, Side, Spot]() { SetRestart(EFootieRestart::FreeKick, Side, Spot); });
			return;
		}
		if (Now() >= AdvantageUntil) AdvantageTeam = -1; // played on
	}
	if (Ball->InGoal)
	{
		const int32 S = Ball->InGoal; Ball->InGoal = 0;
		if (ThrowInBy && Ball->LastTouch == ThrowInBy)
		{
			// straight in from a throw-in: no goal. Into the other side's net it is a goal kick, into your own a corner
			const int32 Att = Teams[0].Dir == S ? 0 : 1, Thrower = ThrowInBy->Team; ThrowInBy = nullptr;
			const float SY = Ball->Pos.Y >= 0 ? 1.f : -1.f;
			Flash(TEXT("NO GOAL: STRAIGHT FROM A THROW-IN"), 2.f); Sfx(WhistleSound, 0.8f);
			if (Thrower == Att) StopThen([this, Att, S, SY]() { SetRestart(EFootieRestart::GoalKick, 1 - Att, FVector2D(S * (HalfL - 5.5f), SY * 4.f)); });
			else StopThen([this, Att, S, SY]() { SetRestart(EFootieRestart::Corner, Att, FVector2D(S * (HalfL - 0.4f), SY * (HalfW - 0.4f))); });
			return;
		}
		Goal(S); return;
	}
	if (FMath::Abs(Ball->Pos.Y) > HalfW + BallR)
	{
		const int32 Last = LastTouchTeam; const FVector2D Spot(FMath::Clamp(Ball->Pos.X, -HalfL + 1, HalfL - 1), FMath::Sign(Ball->Pos.Y) * HalfW);
		StopThen([this, Last, Spot]() { SetRestart(EFootieRestart::ThrowIn, 1 - Last, Spot); });
		return;
	}
	if (FMath::Abs(Ball->Pos.X) > HalfL + BallR && !(FMath::Abs(Ball->Pos.Y) < GoalHalfW && Ball->Pos.Z < GoalH))
	{
		const float S = FMath::Sign(Ball->Pos.X), SY = Ball->Pos.Y >= 0 ? 1.f : -1.f;
		const int32 DefSide = Teams[0].Dir == -S ? 0 : 1, AttSide = 1 - DefSide;
		if (LastTouchTeam == DefSide)
		{
			Teams[AttSide].Corners++; Say(FString::Printf(TEXT("Corner to %s."), *Teams[AttSide].Def.Name), 2.5f);
			StopThen([this, AttSide, S, SY]() { SetRestart(EFootieRestart::Corner, AttSide, FVector2D(S * (HalfL - 0.4f), SY * (HalfW - 0.4f))); });
		}
		else StopThen([this, DefSide, S, SY]() { SetRestart(EFootieRestart::GoalKick, DefSide, FVector2D(S * (HalfL - 5.5f), SY * 4.f)); });
	}
}

void AFootieMatch::Goal(int32 Side)
{
	if (State == EFootieState::Shootout) return; // the shootout keeps its own score
	const int32 Scorer = Teams[0].Dir == Side ? 0 : 1;
	FFootieTeam& T = Teams[Scorer]; T.Score++;
	AFootiePlayer* By = Ball->LastTouch;
	{
		const bool bOG = By && By->Team != Scorer;
		AFootiePlayer* Assist = LastPasser.Get();
		if (By && !bOG) { By->Goals++; Rate(By, 1.f); }
		if (bOG) Rate(By, -0.8f);
		const bool bAssist = Assist && !bOG && Assist != By && Assist->Team == Scorer && Now() - LastPassAt < 10.0;
		if (bAssist) { Assist->Assists++; Rate(Assist, 0.6f); }
		for (AFootiePlayer* Q : Teams[1 - Scorer].Players) if (Q && (Q->IsGK() || Q->Data.Role == EFootieRole::CB)) Rate(Q, Q->IsGK() ? -0.3f : -0.12f);
		Say(bOG ? FString::Printf(TEXT("Own goal! %s turns it into his own net."), By ? *By->Data.Name : TEXT("?"))
			: bAssist ? FString::Printf(TEXT("GOAL! %s scores for %s, set up by %s!"), By ? *By->Data.Name : TEXT("?"), *T.Def.Name, *Assist->Data.Name)
			: FString::Printf(TEXT("GOAL! %s scores for %s!"), By ? *By->Data.Name : TEXT("?"), *T.Def.Name), 6.f);
		LastPasser = nullptr;
	}
	const bool bOwn = By && By->Team != Scorer;
	T.Scorers.Add(FString::Printf(TEXT("%s %d'%s"), By ? *By->Data.Name : TEXT("?"), FMath::Min(90, FMath::CeilToInt(Clock)), bOwn ? TEXT(" (OG)") : TEXT("")));
	State = EFootieState::Goal; StateTime = 0; Ball->Holder = nullptr; PassInfo = FPassInfo(); LastScorerTeam = Scorer;
	Flash(TEXT("GOAL!"), 4.f);
	Shake(1.f); Rumble(Scorer == UserTeam ? 1.f : 0.35f, Scorer == UserTeam ? 0.8f : 0.4f);
	Sfx(RoarSound, 1.f); Sfx(NetSound, 0.9f); Excite = 1.f; GoalAt = Now(); LastShot.Team = -1;
	CrowdReact(0, Scorer); if (Stadium) Stadium->Celebrate(Teams[Scorer].Def.Shirt);
	Lower = FString::Printf(TEXT("%s%s  %d'   %s %d - %d %s"), By ? *By->Data.Name : TEXT("?"), bOwn ? TEXT(" (OG)") : TEXT(""), FMath::Min(90, FMath::CeilToInt(Clock)),
		*Teams[0].Def.Short, Teams[0].Score, Teams[1].Score, *Teams[1].Def.Short);
	LowerTime = 6.f;
	// celebration: scorer and nearest teammates run to the corner flag
	Celebrators.Reset();
	AFootiePlayer* Hero = (By && !bOwn) ? By : T.Players.Last();
	TArray<AFootiePlayer*> C; for (AFootiePlayer* P : T.Players) if (!P->IsGK()) C.Add(P);
	C.Sort([&](const AFootiePlayer& A, const AFootiePlayer& B) { return FVector2D::Distance(A.Pos, Hero->Pos) < FVector2D::Distance(B.Pos, Hero->Pos); });
	for (int32 i = 0; i < FMath::Min(4, C.Num()); ++i) Celebrators.Add(C[i]);
	CelebrateSpot = FVector2D(FMath::Sign(Hero->Pos.X == 0 ? T.Dir : Hero->Pos.X) * HalfL, (Hero->Pos.Y >= 0 ? 1 : -1) * HalfW * 0.85f);
}

void AFootieMatch::Celebrate(float Dt)
{
	Ball->Step(Dt);
	for (AFootiePlayer* P : AllPlayers())
	{
		const int32 i = Celebrators.IndexOfByKey(P);
		if (i != INDEX_NONE)
		{
			const FVector2D Tg = CelebrateSpot - FVector2D(FMath::Sign(CelebrateSpot.X) * i * 1.4f, FMath::Sign(CelebrateSpot.Y) * i * 0.9f);
			Steer(P, Tg, true);
			if (FVector2D::Distance(P->Pos, Tg) < 1.5f) { P->WantVel = FVector2D::ZeroVector; P->WantFaceYaw = YawOf(-CelebrateSpot); }
		}
		else { Steer(P, Anchor(Teams[P->Team], P, 0), false); P->WantVel = P->WantVel.GetClampedToMaxSize(2.f); }
	}
}

void AFootieMatch::HalfTime()
{
	State = EFootieState::HalfTime; StateTime = 0; PanelRow = 0; Flash(TEXT("HALF TIME"), 4.f); Sfx(WhistleLongSound, 0.9f);
	Say(FString::Printf(TEXT("Half time: %s %d, %s %d."), *Teams[0].Def.Name, Teams[0].Score, *Teams[1].Def.Name, Teams[1].Score), 6.f);
	AutoSubs(0, true); AutoSubs(1, true);
	for (AFootiePlayer* P : AllPlayers()) P->WantVel = FVector2D::ZeroVector;
	if (Ball) Ball->Holder = nullptr;
}
void AFootieMatch::FullTime()
{
	// a level cup tie goes to penalties
	if (Mode == EFootieMode::Cup && Teams[0].Score == Teams[1].Score && ShootWinner < 0) { StartShootout(); return; }
	if (ShootRes[0].Num() || ShootRes[1].Num()) { Teams[0].Dir = SavedDir[0]; Teams[1].Dir = SavedDir[1]; }
	State = EFootieState::FullTime; StateTime = 0; PanelRow = 0; Flash(TEXT("FULL TIME"), 6.f); Sfx(WhistleEndSound, 0.9f);
	{
		AFootiePlayer* Best = nullptr;
		for (AFootiePlayer* P : AllPlayers()) if (P && (!Best || P->Rating > Best->Rating)) Best = P;
		Potm = Best ? FString::Printf(TEXT("PLAYER OF THE MATCH   %d %s (%s)   %.1f"), Best->Data.Number, *Best->Data.Name.ToUpper(), *Teams[Best->Team].Def.Short, Best->Rating) : FString();
		Say(FString::Printf(TEXT("Full time: %s %d, %s %d.%s"), *Teams[0].Def.Name, Teams[0].Score, *Teams[1].Def.Name, Teams[1].Score,
			ShootWinner >= 0 ? *FString::Printf(TEXT(" %s win on penalties."), *Teams[ShootWinner].Def.Name) : TEXT("")), 8.f);
	}
	RecordResult();
	for (AFootiePlayer* P : AllPlayers()) P->WantVel = FVector2D::ZeroVector;
	if (Ball) Ball->Holder = nullptr;
}
void AFootieMatch::SecondHalf()
{
	Half = 2; Clock = 45.f; Added = Rnd(2, 4);
	Teams[0].Dir *= -1; Teams[1].Dir *= -1;
	Kickoff(1);
}

// ====================================================================== user control
void AFootieMatch::SetControlled(AFootiePlayer* P)
{
	if (Controlled == P) return;
	if (Controlled) Controlled->SetControlled(false);
	Controlled = (P && P->Team == UserTeam) ? P : nullptr;
	if (Controlled) Controlled->SetControlled(true);
}

void AFootieMatch::SwitchPlayer()
{
	FFootieTeam& T = Teams[UserTeam]; const FVector2D B = XY(Ball->Pos), G = OwnGoal(T);
	AFootiePlayer* Best = nullptr; float BS = 1e9f;
	for (AFootiePlayer* P : T.Players)
	{
		if (P == Controlled || P->IsGK()) continue;
		const float S = FVector2D::Distance(P->Pos, B) - (FVector2D::Distance(P->Pos, G) < FVector2D::Distance(B, G) ? 3.f : 0.f);
		if (S < BS) { BS = S; Best = P; }
	}
	if (Best) SetControlled(Best);
}

AFootiePlayer* AFootieMatch::PickTarget(AFootiePlayer* P, const FVector2D& Dir, float MaxD, float PrefDist) const
{
	AFootiePlayer* Best = nullptr; float BS = 1e9f; const FFootieTeam& T = Teams[P->Team];
	for (AFootiePlayer* M : T.Players)
	{
		if (M == P) continue; const FVector2D V = M->Pos - P->Pos; const float D = V.Size(); if (D > MaxD || D < 3) continue;
		const float A = FMath::Abs(FMath::FindDeltaAngleRadians(YawOf(Dir), YawOf(V))); if (A > 0.85f) continue;
		const float S = A * 14 + (PrefDist > 0 ? FMath::Abs(D - PrefDist) * 0.18f : D * 0.12f) - FMath::Min(Openness(T, M->Pos), 6.f) * 0.3f;
		if (S < BS) { BS = S; Best = M; }
	}
	return Best;
}

void AFootieMatch::UserControl(float Dt)
{
	if (bAutoplay) return;
	FFootieTeam& T = Teams[UserTeam];
	if (!Controlled) SwitchPlayer();
	// you take your keeper's goal kicks, but you do not keep him: he goes back in goal
	if (Controlled && Controlled->IsGK() && State == EFootieState::Play && Ball->Holder != Controlled) SwitchPlayer();
	AFootiePlayer* P = Controlled; if (!P) return;
	const FVector2D Mv = Input.Move; const bool bIdle = Mv.SizeSquared() < 0.02f;
	T.bCallPress = Input.bPressCall;
	AFootiePlayer* H = Ball->Holder;
	if (H && H->Team != UserTeam && FVector2D::Distance(P->Pos, XY(Ball->Pos)) > 22 && bIdle) { SwitchPlayer(); P = Controlled; }
	if (Input.bSwitchPressed && (!H || H->Team != UserTeam)) { SwitchPlayer(); P = Controlled; }
	const FVector2D Aim = !bIdle ? Mv.GetSafeNormal() : P->Forward();
	// tap = assisted pass to the best option in that direction; holding = a firmer, longer pass
	auto PassTarget = [&](const FVector2D& Dir) { return Input.PassPower < 0.05f ? PickTarget(P, Dir, 55) : PickTarget(P, Dir, 70, FMath::Lerp(10.f, 50.f, Input.PassPower)); };
	// passing assistance: assisted picks the receiver; semi-assisted splits the difference with the stick; manual plays it where you aim
	auto UserPass = [&](const FVector2D& Dir)
	{
		if (PassAssist == 2) return Pass(P, nullptr, EFootieKick::Pass, P->Pos + Dir * FMath::Lerp(8.f, 45.f, Input.PassPower), FMath::Max(Input.PassPower, 0.1f));
		AFootiePlayer* M = PassTarget(Dir);
		if (PassAssist == 1 && M)
		{
			const float D = FVector2D::Distance(M->Pos, P->Pos);
			return Pass(P, M, EFootieKick::Pass, FMath::Lerp(M->Pos + M->Vel * 0.5f, P->Pos + Dir * D, 0.5f), Input.PassPower);
		}
		return Pass(P, M, EFootieKick::Pass, {}, Input.PassPower);
	};
	if (State == EFootieState::Restart)
	{
		if (RestartTeam != UserTeam || P != Taker || !TakerReady() || RestartTime < 0.5f) return;
		const FVector2D Dir = !bIdle ? Aim : (RestartType == EFootieRestart::ThrowIn ? FVector2D(0, -FMath::Sign(RestartSpot.Y)) : (GoalOf(T) - P->Pos).GetSafeNormal());
		P->WantFaceYaw = YawOf(Dir);
		if (RestartType == EFootieRestart::ThrowIn) { if (Input.bPassReleased || Input.bThroughPressed || Input.bLobReleased) ThrowBall(P, PickTarget(P, Dir, Input.bLobReleased ? 34 : 24), false); return; }
		if (Input.bPassReleased) { State = EFootieState::Play; UserPass(Dir); }
		else if (Input.bThroughPressed) { State = EFootieState::Play; AFootiePlayer* M = PickTarget(P, Dir, 60); Pass(P, M, EFootieKick::Through, M ? TOptional<FVector2D>(M->Pos + Dir * 8.f) : TOptional<FVector2D>()); }
		else if (Input.bLobReleased) { State = EFootieState::Play; Pass(P, nullptr, EFootieKick::Cross, P->Pos + Dir * FMath::Lerp(15.f, 50.f, Input.LobPower)); }
		else if (Input.bShootReleased)
		{
			State = EFootieState::Play;
			const FVector2D G = GoalOf(T), ToG = (G - P->Pos).GetSafeNormal(), Across(-ToG.Y, ToG.X);
			const float S = !bIdle ? FMath::Clamp(FVector2D::DotProduct(Mv, Across) * 1.5f, -1.f, 1.f) : 0.f;
			const float Y = FMath::Abs(S) > 0.15f ? FMath::Sign(S) * FMath::Lerp(1.4f, 3.1f, FMath::Abs(S)) * (Across.Y >= 0 ? 1.f : -1.f) : Rnd(-2.6f, 2.6f);
			Shoot(P, Y, FMath::Lerp(0.3f, 1.9f, FMath::Clamp(Input.ShootPower - 0.25f, 0.f, 1.f)), Input.ShootPower, Input.bFinesse);
		}
		return;
	}
	if (P->bHolding)
	{
		P->WantFaceYaw = YawOf(!bIdle ? Aim : (GoalOf(T) - P->Pos).GetSafeNormal());
		if (Input.bPassReleased) ThrowBall(P, PickTarget(P, Aim, 35), true);
		else if (Input.bLobReleased || Input.bShootReleased) Pass(P, nullptr, EFootieKick::Clear, P->Pos + Aim * FMath::Lerp(30.f, 60.f, FMath::Max(Input.LobPower, Input.ShootPower)));
		return;
	}
	const bool bHasBall = H == P;
	P->bSprinting = Input.bSprint;
	// the man you passed to comes to meet it: he attacks the ball unless you steer him clearly away
	FVector2D MeetAt; const bool bMeet = !bHasBall && PassInfo.To == P && PassInfo.Team == UserTeam && !H && (InterceptTime(P, MeetAt), true)
		&& (bIdle || FVector2D::DotProduct(Mv.GetSafeNormal(), (MeetAt - P->Pos).GetSafeNormal()) > -0.3f);
	if (bMeet) { Steer(P, MeetAt + Mv * 1.2f, Input.bSprint || FVector2D::Distance(P->Pos, MeetAt) > 6.f); }
	else if (Input.bJockey && !bHasBall && H) { P->WantVel = Mv * 3.6f; P->WantFaceYaw = YawOf(XY(Ball->Pos) - P->Pos); P->bSprinting = false; }
	else if (Input.bPassHeld && !bHasBall && H && H->Team != UserTeam && !H->bHolding)
	{
		// match-up: close him down goal-side and stay with him, the stick nudges the angle you show him
		const FVector2D ToG = (OwnGoal(T) - H->Pos).GetSafeNormal();
		const FVector2D Spot = H->Pos + H->Vel * 0.22f + ToG * 1.25f + Mv * 0.9f;
		const float D = FVector2D::Distance(P->Pos, H->Pos);
		Steer(P, Spot, Input.bSprint || D > 5.f, YawOf(XY(Ball->Pos) - P->Pos));
		if (D < 3.f && !Input.bSprint) P->WantVel = P->WantVel.GetClampedToMaxSize(FMath::Max(H->Speed() + 0.8f, 3.6f));
	}
	else { P->WantVel = Mv * P->MaxSpeed(bHasBall); P->WantFaceYaw.Reset(); }
	if (!P->CanAct()) return;
	const bool bFree = !H && FVector2D::Distance(XY(Ball->Pos), P->Pos) < 2.2f;
	if (bHasBall || bFree)
	{
		if (bFree && Ball->Pos.Z > 1.3f) return; // headers happen automatically on contact
		const FVector2D G = GoalOf(T), ToG = (G - P->Pos).GetSafeNormal(), Across(-ToG.Y, ToG.X);
		const float S = !bIdle ? FMath::Clamp(FVector2D::DotProduct(Mv, Across) * 1.5f, -1.f, 1.f) : 0.f;
		const float AimY = FMath::Abs(S) > 0.15f ? FMath::Sign(S) * FMath::Lerp(1.4f, 3.1f, FMath::Abs(S)) * (Across.Y >= 0 ? 1.f : -1.f) : Rnd(-2.6f, 2.6f);
		if (Input.bDragBack || Input.bFeint || Input.bKnockOn || Input.bFakeShot)
			UE_LOG(LogTemp, Log, TEXT("Footie: skill input (has ball %d, can act %d, cooldown %.2f)"), bHasBall ? 1 : 0, P->CanAct() ? 1 : 0, P->SkillCool);
		if (bHasBall && Input.bDragBack) DragBack(P);
		else if (bHasBall && Input.bFeint)
		{
			const FVector2D Fw = P->Forward(), Left(-Fw.Y, Fw.X);
			Feint(P, Input.FeintSide != 0.f ? Input.FeintSide : !bIdle ? (FVector2D::DotProduct(Mv, Left) >= 0.f ? 1.f : -1.f) : (FMath::FRand() < 0.5f ? 1.f : -1.f));
		}
		else if (bHasBall && Input.bKnockOn) KnockOn(P);
		else if (bHasBall && Input.bFakeShot) FakeShot(P);
		else if ((Input.bPassReleased || Input.bThroughPressed) && OneTwoLive(UserTeam) && LastPasser.Get() == OneTwoRunner.Get() && OneTwoRunner.Get() != P
			&& (bIdle || FMath::Abs(FMath::FindDeltaAngleRadians(YawOf(Aim), YawOf(OneTwoRunner->Pos - P->Pos))) < 1.0f) && ReturnOneTwo(P, Input.bThroughPressed)) {}
		else if (Input.bPassReleased && Input.bOneTwoHeld && bHasBall)
		{
			if (UserPass(Aim)) { OneTwoRunner = P; OneTwoUntil = Now() + 3.5; Say(TEXT("Give and go..."), 1.5f); }
		}
		else if (bHasBall && Input.bSwitchPressed) CallRun(P, Aim);
		else if (Input.bPassReleased) UserPass(Aim);
		else if (Input.bThroughPressed)
		{
			AFootiePlayer* M = PickTarget(P, Aim, 55);
			Pass(P, M, EFootieKick::Through, M ? TOptional<FVector2D>(M->Pos + Aim * 7.f + M->Vel * 0.6f) : TOptional<FVector2D>(P->Pos + Aim * 16.f));
		}
		else if (Input.bShootReleased && Input.bChip) Chip(P, AimY * 0.7f, Input.ShootPower);
		else if (Input.bLobReleased)
		{
			AFootiePlayer* M = PickTarget(P, Aim, 60);
			if (Prog(T, P->Pos.X) > 0.74f && FMath::Abs(P->Pos.Y) > 13) Pass(P, nullptr, EFootieKick::Cross, FVector2D(G.X - T.Dir * FMath::Lerp(5.f, 12.f, Input.LobPower), Rnd(-4, 4)));
			else if (M) Pass(P, M, EFootieKick::Clear, M->Pos + M->Vel * 0.9f);
			else Pass(P, nullptr, EFootieKick::Clear, P->Pos + Aim * FMath::Lerp(18.f, 50.f, Input.LobPower));
		}
		else if (Input.bShootReleased)
			Shoot(P, AimY, FMath::Lerp(0.3f, 1.9f, FMath::Clamp(Input.ShootPower - 0.25f, 0.f, 1.f)), FMath::Clamp(Input.ShootPower, 0.2f, 1.f), Input.bFinesse);
	}
	else if (H && H->Team != UserTeam)
	{
		// defending: J / A = standing tackle when you are on him, hold it to match up (and nick it when he shows it); K / B = slide tackle
		const float DB = FVector2D::Distance(P->Pos, XY(Ball->Pos));
		const bool bExposed = FVector2D::Distance(XY(Ball->Pos), H->Pos) > 0.7f;
		if (Input.bPassPressed && DB < 1.9f) StandingTackle(P);
		else if (Input.bPassHeld && DB < 1.35f && bExposed && P->Cooldown <= 0) StandingTackle(P);
		else if (Input.bShootPressed) SlideTackle(P);
	}
}

// ====================================================================== camera
void AFootieMatch::UpdateCamera(float Dt)
{
	if (!BroadcastCam) return;
	if (State == EFootieState::Menu)
	{
		// slow orbit of the empty stadium behind the setup screen
		const float A = StateTime * 0.06f - 1.2f;
		const FVector WP = PitchToWorldPos(Stadium ? FVector(FMath::Cos(A) * 58.f, FMath::Sin(A) * 40.f, 22.f) : FVector(FMath::Cos(A) * 92.f, FMath::Sin(A) * 74.f, 30.f)), WL = PitchToWorldPos(FVector(0, 0, 2.f));
		BroadcastCam->SetActorLocationAndRotation(WP, (WL - WP).Rotation());
		BroadcastCam->GetCameraComponent()->SetFieldOfView(55.f);
		bCamInit = false;
		return;
	}
	FVector F = Ball->Pos + FVector(Ball->Vel.X, Ball->Vel.Y, 0) * 0.35f; F.Z = 0;
	if (Controlled && CamMode != 2) F = FMath::Lerp(F, FVector(Controlled->Pos.X, Controlled->Pos.Y, 0), 0.2f);
	F.X = FMath::Clamp(F.X, -HalfL - 2, HalfL + 2); F.Y = FMath::Clamp(F.Y, -HalfW, HalfW);
	CamFocus = bCamInit ? FMath::Lerp(CamFocus, F, 1 - FMath::Exp(-Dt * 3.2f)) : F; bCamInit = true;
	FVector Pos, Look; float Fov;
	if (CamMode == 2 && Controlled)
	{
		const float D = Teams[Controlled->Team].Dir;
		Pos = FVector(Controlled->Pos.X - D * 13, Controlled->Pos.Y * 0.85f, 6.5f); Look = FVector(Controlled->Pos.X + D * 10, Controlled->Pos.Y, 0.5f); Fov = 60;
	}
	else
	{
		// the camera works from the front of the TV gantry: never drift back behind its rail and the stand's back wall
		const bool bTele = CamMode == 1; const float H = bTele ? 13.f : 19.5f, Dd = bTele ? 20.f : 26.f;
		Pos = FVector(CamFocus.X * 0.9f, -(HalfW + Dd) + CamFocus.Y * 0.06f, H);
		// aim nearly on the ball's line, so play on the near touchline stays clear of the minimap and the player card
		Look = FVector(CamFocus.X, CamFocus.Y * 0.86f - 2.5f, 0); Fov = bTele ? 40.f : 37.f;
	}
	const FVector WP = PitchToWorldPos(Pos), WL = PitchToWorldPos(Look);
	BroadcastCam->SetActorLocationAndRotation(FMath::VInterpTo(BroadcastCam->GetActorLocation(), WP, Dt, 4.f), (WL - WP).Rotation());
	BroadcastCam->GetCameraComponent()->SetFieldOfView(Fov);
	if (CamShake > 0.01f)
	{
		const float T = (float)Now() * 23.f;
		const FVector O(FMath::PerlinNoise1D(T), FMath::PerlinNoise1D(T + 13.7f), FMath::PerlinNoise1D(T + 29.1f));
		BroadcastCam->AddActorWorldRotation(FRotator(O.X, O.Y, O.Z * 0.5f) * CamShake * 1.1f);
	}
	CamShake *= FMath::Exp(-Dt * 4.f);
}

void AFootieMatch::Rumble(float Intensity, float Secs)
{
	if (bAutoplay) return;
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
		PC->PlayDynamicForceFeedback(FMath::Clamp(Intensity, 0.f, 1.f), Secs, true, true, true, true);
}

// ====================================================================== replay
void AFootieMatch::NoteAnim(AFootiePlayer* P, UAnimSequenceBase* Anim, float StartAt, float Rate)
{
	if (State == EFootieState::Replay || !bGoalReplays) return;
	FReplayAnim E; E.T = Now(); E.P = P; E.Anim = Anim; E.Start = StartAt; E.Rate = Rate;
	AnimEvents.Add(E);
}

void AFootieMatch::RecordFrame(float Dt)
{
	if (!bGoalReplays || !Ball) return;
	RecordAcc += Dt;
	if (RecordAcc < 1.0 / 30.0) return;
	RecordAcc = 0;
	FReplayFrame F; F.T = Now();
	for (AFootiePlayer* P : AllPlayers())
	{
		F.Loc.Add(P ? P->GetActorLocation() : FVector::ZeroVector);
		F.Yaw.Add(P ? P->GetActorRotation().Yaw : 0.f);
		F.Vel.Add(P ? P->GetVelocity() : FVector::ZeroVector);
	}
	F.BallLoc = Ball->GetActorLocation(); F.BallRot = Ball->GetActorQuat();
	const double Cut = F.T - (ReplaySeconds + 5.0);
	Frames.Add(MoveTemp(F));
	int32 Drop = 0; while (Drop < Frames.Num() && Frames[Drop].T < Cut) ++Drop;
	if (Drop) Frames.RemoveAt(0, Drop);
	Drop = 0; while (Drop < AnimEvents.Num() && AnimEvents[Drop].T < Cut) ++Drop;
	if (Drop) AnimEvents.RemoveAt(0, Drop);
}

const AFootieMatch::FReplayFrame* AFootieMatch::FrameAt(double T, const FReplayFrame*& Next, float& Alpha) const
{
	Next = nullptr; Alpha = 0.f;
	if (Frames.Num() == 0) return nullptr;
	int32 i = 0;
	while (i + 1 < Frames.Num() && Frames[i + 1].T <= T) ++i;
	const FReplayFrame* F = &Frames[i];
	Next = i + 1 < Frames.Num() ? &Frames[i + 1] : F;
	const double Span = Next->T - F->T;
	Alpha = Span > 1e-4 ? FMath::Clamp(float((T - F->T) / Span), 0.f, 1.f) : 0.f;
	return F;
}

bool AFootieMatch::StartReplay()
{
	if (Frames.Num() < 15) return false;
	ReplayFrom = FMath::Max(Frames[0].T, GoalAt - (ReplaySeconds - 1.0));
	ReplayTo = FMath::Min(Frames.Last().T, GoalAt + 1.2);
	if (ReplayTo - ReplayFrom < 1.0) return false;
	const TArray<AFootiePlayer*> All = AllPlayers();
	if (Frames[0].Loc.Num() != All.Num()) return false;
	State = EFootieState::Replay; StateTime = 0; ReplayT = ReplayFrom; ReplayAnimIdx = 0;
	while (ReplayAnimIdx < AnimEvents.Num() && AnimEvents[ReplayAnimIdx].T < ReplayFrom) ++ReplayAnimIdx;
	const FReplayFrame* Next; float A; const FReplayFrame* F = FrameAt(ReplayT, Next, A);
	for (int32 i = 0; i < All.Num(); ++i)
	{
		AFootiePlayer* P = All[i]; if (!P) continue;
		P->bKicking = false; P->PendingHit = nullptr; P->bDiving = false; P->WantFaceYaw.Reset(); P->WantVel = FVector2D::ZeroVector;
		if (UAnimInstance* AI = P->GetMesh()->GetAnimInstance()) AI->StopAllMontages(0.f);
		P->SetActorLocationAndRotation(F->Loc[i], FRotator(0, F->Yaw[i], 0), false, nullptr, ETeleportType::TeleportPhysics);
		P->GetCharacterMovement()->StopMovementImmediately();
		P->GetCharacterMovement()->bOrientRotationToMovement = false;
	}
	BannerTime = 0; LowerTime = 0; bCamInit = false;
	for (AFootiePlayer* P : All) if (P) P->SetHairDetail(true); // the replay camera is close: full hair
	UGameplayStatics::SetGlobalTimeDilation(this, ReplaySpeed);
	return true;
}

void AFootieMatch::ReplayTick(float Dt)
{
	StateTime += Dt;
	ReplayT += Dt;
	const FReplayFrame* Next; float A; const FReplayFrame* F = FrameAt(ReplayT, Next, A);
	if (!F) { EndReplay(); return; }
	const TArray<AFootiePlayer*> All = AllPlayers();
	for (int32 i = 0; i < All.Num() && i < F->Loc.Num(); ++i)
	{
		AFootiePlayer* P = All[i]; if (!P) continue;
		const FVector Target = FMath::Lerp(F->Loc[i], Next->Loc[i], A), Vel = FMath::Lerp(F->Vel[i], Next->Vel[i], A);
		FVector Err = Target - P->GetActorLocation(); Err.Z = 0;
		if (Err.Size() > 150.f) { P->SetActorLocation(Target, false, nullptr, ETeleportType::TeleportPhysics); Err = FVector::ZeroVector; }
		// drive the character so its own locomotion animation plays (slowed by the global time dilation)
		FVector Want = Vel + Err * 5.f; Want.Z = 0;
		UCharacterMovementComponent* M = P->GetCharacterMovement();
		M->bOrientRotationToMovement = false;
		M->MaxWalkSpeed = FMath::Max(150.f, Want.Size() * 1.1f);
		if (Want.Size() > 20.f) P->AddMovementInput(Want.GetSafeNormal(), FMath::Clamp(Want.Size() / M->MaxWalkSpeed, 0.f, 1.f));
		P->SetActorRotation(FMath::Lerp(FRotator(0, F->Yaw[i], 0), FRotator(0, Next->Yaw[i], 0), A));
	}
	Ball->SetActorLocationAndRotation(FMath::Lerp(F->BallLoc, Next->BallLoc, A), FQuat::Slerp(F->BallRot, Next->BallRot, A));
	TickNets(Dt);
	while (ReplayAnimIdx < AnimEvents.Num() && AnimEvents[ReplayAnimIdx].T <= ReplayT)
	{
		const FReplayAnim& E = AnimEvents[ReplayAnimIdx++];
		if (E.P.IsValid() && E.Anim.IsValid()) E.P->PlayOneShot(E.Anim.Get(), E.Start, false, E.Rate);
	}
	// low pitch-side camera circling the ball
	if (BroadcastCam)
	{
		const FVector B = Ball->GetActorLocation();
		const float Ang = FMath::DegreesToRadians(PitchToWorld.Rotator().Yaw) - PI / 2 + FMath::Sin(StateTime * 0.35f) * 0.9f;
		const FVector WP = B + FVector(FMath::Cos(Ang), FMath::Sin(Ang), 0) * 1100.f + FVector(0, 0, 320.f);
		const FVector Cur = bCamInit ? BroadcastCam->GetActorLocation() : WP; bCamInit = true;
		const FVector P = FMath::VInterpTo(Cur, WP, Dt, 3.f);
		BroadcastCam->SetActorLocationAndRotation(P, (B + FVector(0, 0, 60.f) - P).Rotation());
		BroadcastCam->GetCameraComponent()->SetFieldOfView(42.f);
	}
	if (ReplayT >= ReplayTo) EndReplay();
}

void AFootieMatch::EndReplay()
{
	UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
	for (AFootiePlayer* P : AllPlayers())
	{
		if (P) if (UAnimInstance* AI = P->GetMesh()->GetAnimInstance()) AI->StopAllMontages(0.1f);
		if (P) P->SetHairDetail(false);
	}
	bCamInit = false;
	State = EFootieState::Goal;
	Kickoff(1 - LastScorerTeam);
}

// ====================================================================== sponsors
namespace
{
	// Invented brands only: any likeness to a real company is unintended.
	struct FSponsor { const TCHAR* Name; const TCHAR* Bg; const TCHAR* Fg; };
	const FSponsor Sponsors[] = {
		{ TEXT("ZEPHYRA AIR"), TEXT("0b2a5b"), TEXT("ffffff") },
		{ TEXT("KORVEX TYRES"), TEXT("111111"), TEXT("ffcc00") },
		{ TEXT("NOVA FIZZ"), TEXT("e5262b"), TEXT("ffffff") },
		{ TEXT("BRIGHTWELL BANK"), TEXT("00695c"), TEXT("ffffff") },
		{ TEXT("QUASAR GAMES"), TEXT("4a148c"), TEXT("7ef9ff") },
		{ TEXT("PEBBLEPAY"), TEXT("f5f5f5"), TEXT("1565c0") },
		{ TEXT("HALVARD WATCHES"), TEXT("1b1b1b"), TEXT("d4af37") },
		{ TEXT("SOLACE COFFEE"), TEXT("4e342e"), TEXT("ffe0b2") },
		{ TEXT("ORBITAL MOBILE"), TEXT("ff6f00"), TEXT("ffffff") },
		{ TEXT("TIDEMARK RAIL"), TEXT("0277bd"), TEXT("ffffff") },
		{ TEXT("FOOTie 26"), TEXT("c8102e"), TEXT("ffffff") },
		{ TEXT("GRITSTONE BUILD"), TEXT("ffd600"), TEXT("212121") },
	};
}

void AFootieMatch::SetBoard(FBoard& B, int32 Sponsor)
{
	const FSponsor& S = Sponsors[((Sponsor % UE_ARRAY_COUNT(Sponsors)) + UE_ARRAY_COUNT(Sponsors)) % UE_ARRAY_COUNT(Sponsors)];
	if (!bSponsorBoards)
	{
		const FLinearColor Plain[] = { Home.Shirt, FLinearColor(0.02f, 0.03f, 0.08f), Away.Shirt, FLinearColor(0.85f, 0.85f, 0.85f) };
		if (B.Mat.IsValid()) B.Mat->SetVectorParameterValue(TEXT("Color"), Plain[B.Slot % 4]);
		return;
	}
	if (B.Mat.IsValid()) B.Mat->SetVectorParameterValue(TEXT("Color"), FLinearColor(FColor::FromHex(S.Bg)));
	if (B.Text.IsValid())
	{
		B.Text->SetText(FText::FromString(S.Name));
		B.Text->SetTextRenderColor(FColor::FromHex(S.Fg));
	}
}

void AFootieMatch::UpdateBoards(float Dt)
{
	if (!bSponsorBoards || BoardCycleSeconds <= 0.f || Boards.Num() == 0) return;
	BoardTime += Dt;
	if (BoardTime < BoardCycleSeconds) return;
	BoardTime = 0.f; ++BoardShift;
	for (FBoard& B : Boards) SetBoard(B, B.Slot + BoardShift);
}

// ====================================================================== skill moves
void AFootieMatch::Skill(AFootiePlayer* P, const TCHAR* Name, const FVector2D& Dir, float Speed, float Secs, bool bFace)
{
	const float Tr = Sty(P, EFootieStyle::Trickster);
	P->SkillTimer = Secs / (1.f + 0.15f * Tr); P->SkillDir = Dir.GetSafeNormal(); P->SkillSpeed = Speed * (1.f + 0.12f * Tr); P->bSkillFace = bFace;
	P->SkillCool = P->SkillTimer + 0.45f * (1.f - 0.35f * FMath::Min(1.f, Tr)); P->TouchTimer = 0.f;
	if (Tr > 0) Proc(P, EFootieStyle::Trickster);
	SkillText = Name; SkillTextTime = 1.1f; SkillBy = P;
	UE_LOG(LogTemp, Log, TEXT("Footie: skill %s by %s"), Name, *P->Data.Name);
}

void AFootieMatch::StepSkills(float Dt)
{
	for (AFootiePlayer* P : AllPlayers())
	{
		if (!P || P->SkillTimer <= 0.f) continue;
		P->SkillTimer -= Dt;
		P->WantVel = P->SkillDir * P->SkillSpeed;
		P->bSprinting = P->SkillSpeed > 6.f;
		if (P->bSkillFace) P->WantFaceYaw = YawOf(P->SkillDir); else P->WantFaceYaw.Reset();
		if (P->SkillTimer <= 0.f) { P->bSkillFace = false; P->WantFaceYaw.Reset(); }
	}
}

bool AFootieMatch::DragBack(AFootiePlayer* P)
{
	if (!P || Ball->Holder != P || P->SkillCool > 0 || !P->CanAct()) return false;
	// sole the ball back and turn away from pressure
	Skill(P, TEXT("DRAG BACK"), -P->Forward(), 2.4f, 0.45f, true);
	return true;
}

bool AFootieMatch::Feint(AFootiePlayer* P, float SideLeft)
{
	if (!P || Ball->Holder != P || P->SkillCool > 0 || !P->CanAct()) return false;
	const FVector2D F = P->Forward(), Left(-F.Y, F.X);
	const float Side = SideLeft >= 0.f ? 1.f : -1.f;
	Skill(P, TEXT("BODY FEINT"), F * 0.55f + Left * Side * 0.85f, P->MaxSpeed(true) * 1.12f, 0.5f, false);
	const bool bStale = Now() - P->TrickAt < 4.0; P->TrickAt = Now(); // the same dummy again so soon fools nobody
	// defenders in front buy the dummy and are wrong-footed
	for (AFootiePlayer* O : Teams[1 - P->Team].Players)
	{
		const FVector2D D = O->Pos - P->Pos;
		if (O->IsGK() || D.Size() > 3.4f || FVector2D::DotProduct(D, F) < 0.f) continue;
		const float Chance = FMath::Clamp(0.45f + (P->Data.Dribbling - O->Data.Defending) / 100.f * 0.9f + 0.12f * Sty(P, EFootieStyle::Trickster) - 0.08f * Sty(O, EFootieStyle::Anticipate), 0.15f, 0.9f);
		if (FMath::FRand() < Chance * (bStale ? 0.3f : 1.f)) { O->Stun = FMath::Max(O->Stun, 0.55f); O->WantVel = FVector2D::ZeroVector; }
	}
	return true;
}

bool AFootieMatch::KnockOn(AFootiePlayer* P)
{
	if (!P || Ball->Holder != P || P->SkillCool > 0 || !P->CanAct()) return false;
	FVector2D Dir = P == Controlled && Input.Move.SizeSquared() > 0.05f ? Input.Move.GetSafeNormal() : P->Forward();
	Ball->Holder = nullptr;
	Ball->Kick(FVector(Dir.X, Dir.Y, 0.f) * FMath::Lerp(9.f, 11.5f, P->Data.Pace / 100.f), FVector::ZeroVector, P);
	LastTouchTeam = P->Team; KickSfx(0.3f);
	P->Cooldown = 0.25f;
	// a burst, not a free turbo: no faster than his sprint, and it costs legs
	P->Stamina = FMath::Max(0.f, P->Stamina - 0.05f);
	Skill(P, TEXT("KNOCK ON"), Dir, P->MaxSpeed(false), 0.9f, false);
	return true;
}

bool AFootieMatch::FakeShot(AFootiePlayer* P)
{
	if (!P || Ball->Holder != P || P->SkillCool > 0 || !P->CanAct()) return false;
	const FVector2D F = P->Forward();
	if (UAnimSequenceBase* A = KickAnimFor(EFootieKick::Shot, P->Data.bLeftFooted)) P->PlayOneShot(A, FMath::Max(0.f, KickContactTime - 0.3f));
	Skill(P, TEXT("FAKE SHOT"), F, 1.2f, 0.55f, true);
	const bool bStale = Now() - P->TrickAt < 4.0; P->TrickAt = Now();
	// anyone in front throws themselves in the way of the "shot"; the keeper may set early
	for (AFootiePlayer* O : Teams[1 - P->Team].Players)
	{
		const FVector2D D = O->Pos - P->Pos; const float Dist = D.Size();
		if (FVector2D::DotProduct(D, F) < 0.f) continue;
		if (!O->IsGK() && Dist < 6.f && FMath::FRand() < (bStale ? 0.15f : 0.6f)) { O->Stun = FMath::Max(O->Stun, 0.5f); O->WantVel = FVector2D::ZeroVector; }
		if (O->IsGK() && Dist < 22.f && FMath::FRand() < (bStale ? 0.08f : 0.4f)) O->Stun = FMath::Max(O->Stun, 0.35f);
	}
	return true;
}

void AFootieMatch::DebugGiveBallToControlled()
{
	if (!Controlled && !Teams[UserTeam].Players.IsEmpty()) SwitchPlayer();
	if (!Controlled || !Ball) return;
	State = EFootieState::Play; RestartTarget.Reset(); RestartFace.Reset(); Pending = nullptr;
	Ball->Place(Controlled->Pos.X + Controlled->Forward().X * 0.4f, Controlled->Pos.Y + Controlled->Forward().Y * 0.4f);
	GainPossession(Controlled);
}

void AFootieMatch::DebugGoal(int32 TeamIndex)
{
	const int32 T = FMath::Clamp(TeamIndex, 0, 1);
	if (!Ball || Teams[T].Players.Num() == 0 || State == EFootieState::Menu) return;
	Ball->LastTouch = Teams[T].Players.Last();
	Goal(Teams[T].Dir);
}

void AFootieMatch::DebugShotIntoNet(int32 Side, float AimY, float AimZ, float Speed)
{
	if (!Ball) return;
	const float S = Side >= 0 ? 1.f : -1.f;
	for (AFootiePlayer* P : AllPlayers()) if (P && P->IsGK() && FMath::Sign(P->Pos.X) == S) Teleport(P, FVector2D(S * (HalfL - 3.f), 9.f), 0.f);
	Ball->Holder = nullptr; Ball->Place(S * (HalfL - 12.f), 0.f);
	Ball->Kick(AFootieBall::SolveShot(Ball->Pos, FVector(S * (HalfL + 1.5f), AimY, AimZ), Speed, FVector::ZeroVector), FVector::ZeroVector, nullptr);
}

void AFootieMatch::DebugKeeperAnim(int32 Which, float Side)
{
	for (AFootiePlayer* P : Teams[0].Players)
	{
		if (!P || !P->IsGK()) continue;
		if (Which == 1 || Which == 2) { P->StartDive(Side, Which == 1 ? 0.8f : 0.15f); return; }
		const TSoftObjectPtr<UAnimSequenceBase>* A[] = { &GKSetAnim, &GKSetAnim, &GKSetAnim, &GKCatchChestAnim, &GKCatchHighAnim, &GKScoopAnim };
		if (UAnimSequenceBase* S = LoadAnim(*A[FMath::Clamp(Which, 0, 5)])) P->PlayOneShot(S, 0.f);
		return;
	}
}

void AFootieMatch::DebugCarry(float X, float Y, float FaceDeg)
{
	if (!Ball || State == EFootieState::Menu) return;
	AFootiePlayer* P = Controlled && Controlled->Team == 0 && !Controlled->IsGK() ? Controlled : nullptr;
	if (!P) for (AFootiePlayer* Q : Teams[0].Players) if (Q && !Q->IsGK()) { P = Q; break; }
	if (!P) return;
	const float Yaw = FMath::DegreesToRadians(FaceDeg);
	Teleport(P, FVector2D(X, Y), Yaw);
	Ball->Holder = nullptr; Ball->Place(X + FMath::Cos(Yaw) * 0.4f, Y + FMath::Sin(Yaw) * 0.4f); Ball->Vel = FVector::ZeroVector;
	State = EFootieState::Play; GainPossession(P);
}

void AFootieMatch::DebugSpray()
{
	if (!PitchFX || !Ball) return;
	PitchFX->Spray(Ball->Pos, FVector2D(1, 0.3f), 1.f, 40, 6);
	PitchFX->Stamp(FVector2D(Ball->Pos.X, Ball->Pos.Y), 0.6f, FLinearColor(0.6f, 0.6f, 0.5f));
}

// ====================================================================== playstyles, duels
void AFootieMatch::Proc(AFootiePlayer* P, EFootieStyle S)
{
	if (!P) return;
	StyleBy = P; StyleTextTime = 1.6f;
	StyleText = FString(Footie::StyleName(S)).ToUpper() + ((P->Data.Elite & (1 << (int32)S)) ? TEXT("+") : TEXT(""));
}

void AFootieMatch::Duels(float Dt)
{
	AFootiePlayer* H = Ball->Holder;
	if (!H || H->bHolding || H->IsGK() || H->SkillTimer > 0.f) { DuelTimer.Reset(); return; }
	for (AFootiePlayer* D : Teams[1 - H->Team].Players)
	{
		if (!D || D->IsGK() || !D->CanAct()) continue;
		const FVector2D Rel = H->Pos - D->Pos; const float Dist = Rel.Size();
		float& Tm = DuelTimer.FindOrAdd(D);
		if (Dist > 1.0f) { Tm = 0.f; continue; }
		Tm += Dt; if (Tm < 0.4f) continue; Tm = 0.f;
		// shoulder to shoulder: strength, balance and who is moving with purpose
		const bool bBehind = FVector2D::DotProduct(H->Forward(), (D->Pos - H->Pos).GetSafeNormal()) < -0.4f;
		const float SH = H->Data.Physical + 18.f * Sty(H, EFootieStyle::Bruiser) + 10.f * Sty(H, EFootieStyle::PressProof) + (H->bSprinting ? 6.f : 0.f) + H->Data.Dribbling * 0.2f;
		const float SD = D->Data.Physical + 18.f * Sty(D, EFootieStyle::Bruiser) + D->Data.Defending * 0.25f + (D->Speed() > 5.f ? 5.f : 0.f);
		const float PKeep = 1.f / (1.f + FMath::Exp(-(SH - SD + 10.f) / 9.f));
		if (FMath::FRand() < PKeep)
		{
			D->Stun = FMath::Max(D->Stun, 0.3f);
			D->LaunchCharacter(PitchDirToWorld(-Rel.GetSafeNormal()) * 220.f, true, false);
			if (Sty(H, EFootieStyle::Bruiser) > 0) Proc(H, EFootieStyle::Bruiser);
		}
		else if (bBehind && FMath::FRand() < 0.35f) { Foul(D, H, 1); return; }
		else
		{
			Ball->Holder = nullptr; H->Stun = 0.35f; LastTouchTeam = D->Team; Ball->LastTouch = D;
			const FVector2D K = ((D->Pos - H->Pos).GetSafeNormal() * -0.3f + D->Forward()).GetSafeNormal() * Rnd(2.f, 4.f);
			Ball->Vel = FVector(K.X, K.Y, 0);
			Rate(D, 0.12f); Rate(H, -0.06f); if (D == Controlled || H == Controlled) Rumble(0.45f, 0.18f);
			if (Sty(D, EFootieStyle::Bruiser) > 0) Proc(D, EFootieStyle::Bruiser);
			Say(FString::Printf(TEXT("%s muscles %s off the ball."), *D->Data.Name, *H->Data.Name), 2.5f);
			return;
		}
	}
}

// ====================================================================== kit, substitutions
void AFootieMatch::Dress(AFootiePlayer* P, int32 Side, bool bNewLook)
{
	const FFootieTeam& T = Teams[Side];
	const bool GK = P->IsGK();
	const FLinearColor Shirt = GK ? (Side == 0 ? FLinearColor(0.1f, 0.7f, 0.15f) : FLinearColor(1.f, 0.4f, 0.f)) : T.Def.Shirt;
	// spread the faces over both squads; keepers use keeper looks when there are any
	const TArray<UClass*>& Pool = (GK && KeeperLooks.Num()) ? KeeperLooks : OutfieldLooks;
	if (!Pool.Num()) return;
	const int32 K = GK && KeeperLooks.Num() ? (Side + (bNewLook ? 1 : 0)) % Pool.Num() : (LookCursor++ * 7 + Side * 3) % Pool.Num();
	FFootieKit Kit;
	Kit.Shirt = Shirt; Kit.Alt = GK ? Shirt * 0.4f : T.Def.Alt; Kit.Pattern = GK ? 0 : T.Def.Pattern;
	Kit.Shorts = GK ? FLinearColor(0.03f, 0.03f, 0.03f) : T.Def.Shorts;
	// socks in the shirt colour (or the shorts colour when the shirt is very light), trimmed in the other
	Kit.Socks = GK ? Shirt : (T.Def.Shirt.GetLuminance() > 0.6f ? T.Def.Shorts : T.Def.Shirt);
	Kit.SockStripe = GK ? FLinearColor(0.03f, 0.03f, 0.03f) : (Kit.Socks.Equals(T.Def.Alt, 0.05f) ? T.Def.Shorts : T.Def.Alt);
	static const FLinearColor BootPalette[] = { FLinearColor(0.02f, 0.02f, 0.02f), FLinearColor(0.85f, 0.85f, 0.85f), FLinearColor(1.f, 0.22f, 0.02f),
		FLinearColor(0.02f, 0.2f, 0.95f), FLinearColor(0.45f, 0.95f, 0.04f), FLinearColor(0.75f, 0.02f, 0.05f), FLinearColor(0.9f, 0.62f, 0.02f) };
	Kit.Boots = GK ? FLinearColor(0.02f, 0.02f, 0.02f) : BootPalette[(P->Data.Number * 3 + P->Data.Name.Len()) % UE_ARRAY_COUNT(BootPalette)];
	Kit.Number = P->Data.Number; Kit.NameSlot = FootieTeams::NameSlot(P->Data.Name); Kit.Club = T.Def.Club;
	Kit.bGloves = GK; Kit.Gloves = Side == 0 ? FLinearColor(0.9f, 0.9f, 0.9f) : FLinearColor(0.05f, 0.05f, 0.05f);
	P->ApplyAppearance(Pool[K], Kit);
}

void AFootieMatch::Substitute(AFootiePlayer* Out, int32 BenchIndex)
{
	FFootieTeam& T = Teams[Out->Team];
	if (!T.Def.Bench.IsValidIndex(BenchIndex)) return;
	FFootiePlayerData In = T.Def.Bench[BenchIndex];
	const FFootiePlayerData Old = Out->Data;
	In.Anchor = Old.Anchor; if (!Out->IsGK()) In.Role = Old.Role == EFootieRole::GK ? In.Role : Old.Role;
	T.Def.Bench.RemoveAt(BenchIndex); T.Subs++;
	Out->Data = In; Out->Stamina = 1.f; Out->Fitness = 1.f; Out->Rating = 6.f; Out->Goals = Out->Assists = 0; Out->Yellows = 0;
	Dress(Out, Out->Team, true);
	Flash(FString::Printf(TEXT("SUBSTITUTION  %s   ON %d %s   OFF %d %s"), *T.Def.Short, In.Number, *In.Name.ToUpper(), Old.Number, *Old.Name.ToUpper()), 2.4f, FLinearColor(0.05f, 0.3f, 0.12f));
	Say(FString::Printf(TEXT("Change for %s: %s replaces %s."), *T.Def.Name, *In.Name, *Old.Name), 4.f);
}

void AFootieMatch::AutoSubs(int32 Side, bool bHalfTime)
{
	FFootieTeam& T = Teams[Side];
	int32 Made = 0;
	TArray<AFootiePlayer*> Tired = T.Players;
	Tired.Sort([](const AFootiePlayer& A, const AFootiePlayer& B) { return A.Fitness + A.Rating * 0.03f < B.Fitness + B.Rating * 0.03f; });
	for (AFootiePlayer* P : Tired)
	{
		if (T.Subs >= 5 || Made >= (bHalfTime ? 1 : 2) || !P || P->IsGK()) continue;
		const bool bNeed = P->Fitness < (bHalfTime ? 0.8f : 0.7f) || P->Rating < 5.2f || (P->Yellows > 0 && bHalfTime && FMath::FRand() < 0.5f);
		if (!bNeed) continue;
		// like for like where possible: defender for defender, forward for forward
		auto Group = [](EFootieRole R) { return R == EFootieRole::CB || R == EFootieRole::FB ? 0 : R == EFootieRole::ST || R == EFootieRole::W ? 2 : 1; };
		int32 Pick = INDEX_NONE;
		for (int32 b = 0; b < T.Def.Bench.Num(); ++b)
			if (T.Def.Bench[b].Role != EFootieRole::GK && (Pick == INDEX_NONE || Group(T.Def.Bench[b].Role) == Group(P->Data.Role))) Pick = b;
		if (Pick == INDEX_NONE) break;
		Substitute(P, Pick); ++Made;
	}
}

// ====================================================================== penalty shootout
void AFootieMatch::StartShootout()
{
	State = EFootieState::Shootout; StateTime = 0;
	ShootRes[0].Reset(); ShootRes[1].Reset(); ShootWinner = -1; ShootIdx[0] = ShootIdx[1] = 0;
	ShootTurn = FMath::RandBool() ? 0 : 1; SavedDir[0] = Teams[0].Dir; SavedDir[1] = Teams[1].Dir;
	for (int32 t = 0; t < 2; ++t) { ShotSnap[t].Shots = Teams[t].Shots; ShotSnap[t].OnTarget = Teams[t].OnTarget; }
	Ball->Holder = nullptr; PassInfo = FPassInfo(); OffsideSet.Reset(); Celebrators.Reset();
	Sfx(WhistleLongSound, 0.9f); Flash(TEXT("PENALTIES"), 3.f); Excite = 0.9f;
	Say(TEXT("Nothing to separate them. It goes to penalties!"), 5.f);
	ShootoutNext();
}

void AFootieMatch::ShootoutNext()
{
	auto Sum = [&](int32 t) { int32 N = 0; for (int32 R : ShootRes[t]) N += R; return N; };
	const int32 K0 = ShootRes[0].Num(), K1 = ShootRes[1].Num(), S0 = Sum(0), S1 = Sum(1);
	int32 W = -1;
	if (K0 == K1 && K0 >= 5 && S0 != S1) W = S0 > S1 ? 0 : 1;
	if (K0 <= 5 && K1 <= 5) { if (S0 + (5 - K0) < S1) W = 1; else if (S1 + (5 - K1) < S0) W = 0; }
	if (W >= 0)
	{
		ShootWinner = W; Teams[0].Dir = SavedDir[0]; Teams[1].Dir = SavedDir[1];
		Flash(FString::Printf(TEXT("%s WIN ON PENALTIES  %d-%d"), *Teams[W].Def.Short, W == 0 ? S0 : S1, W == 0 ? S1 : S0), 4.f, Teams[W].Def.Shirt * 0.6f);
		Say(FString::Printf(TEXT("%s hold their nerve and win the shootout %d-%d!"), *Teams[W].Def.Name, W == 0 ? S0 : S1, W == 0 ? S1 : S0), 6.f);
		Sfx(RoarSound, 1.f); Excite = 1.f; CrowdReact(0, W); if (Stadium) Stadium->Celebrate(Teams[W].Def.Shirt);
		StopThen([this]() { FullTime(); }, 3.5f);
		return;
	}
	const int32 t = ShootTurn;
	// the taker: best finishers first, then round again
	TArray<AFootiePlayer*> Takers; for (AFootiePlayer* P : Teams[t].Players) if (P && !P->IsGK()) Takers.Add(P);
	Takers.Sort([](const AFootiePlayer& A, const AFootiePlayer& B) { return A.Data.Shooting > B.Data.Shooting; });
	if (Takers.Num() == 0) return;
	ShootTaker = Takers[ShootIdx[t]++ % Takers.Num()];
	ShootKeeper = nullptr; for (AFootiePlayer* P : Teams[1 - t].Players) if (P && P->IsGK()) ShootKeeper = P;
	// everyone shoots at the +X goal: the kicking side attacks it, the other side's keeper defends it
	Teams[t].Dir = 1; Teams[1 - t].Dir = -1;
	const float SpotX = HalfL - PenSpot;
	Ball->Place(SpotX, 0); Ball->InGoal = 0; Ball->Holder = nullptr;
	int32 k = 0;
	for (AFootiePlayer* P : AllPlayers())
	{
		if (!P) continue;
		P->WantVel = FVector2D::ZeroVector; P->WantFaceYaw.Reset(); P->Stun = 0; P->Cooldown = 0;
		if (P == ShootTaker) Teleport(P, FVector2D(SpotX - 1.1f, -0.15f), 0.f);
		else if (P == ShootKeeper) Teleport(P, FVector2D(HalfL - 0.35f, 0.f), PI);
		else { const float A = k++ * 0.33f; Teleport(P, FVector2D(FMath::Cos(A) * 6.f, FMath::Sin(A) * 6.f), FMath::Atan2(0.f, SpotX)); }
	}
	if (!bAutoplay) SetControlled(t == UserTeam ? ShootTaker : ShootKeeper);
	ShootPhase = 0; ShootT = 0.f; bShootSave = false; bShootDived = false; ShootGuess = 0;
	Flash(FString::Printf(TEXT("%s   %d %s"), *Teams[t].Def.Short, ShootTaker->Data.Number, *ShootTaker->Data.Name.ToUpper()), 1.6f, Teams[t].Def.Shirt * 0.5f);
	Say(FString::Printf(TEXT("%s steps up for %s..."), *ShootTaker->Data.Name, *Teams[t].Def.Name), 3.f);
}

void AFootieMatch::ShootoutStep(float Dt)
{
	if (!ShootTaker || Pending) return;
	ShootT += Dt;
	for (AFootiePlayer* P : AllPlayers()) if (P && P != ShootTaker && !P->bDiving) { P->WantVel = FVector2D::ZeroVector; P->bSprinting = false; }
	const int32 t = ShootTaker->Team;
	if (ShootPhase == 0)
	{
		ShootTaker->WantVel = FVector2D::ZeroVector; ShootTaker->WantFaceYaw = 0.f;
		const bool bUser = !bAutoplay && t == UserTeam;
		bool bFire = false; float Y = 0, Z = 0.6f, Pw = 0.75f;
		if (bUser && ShootT > 0.8f && Input.bShootReleased)
		{
			// aim with the stick across the goal, height with the power
			Y = FMath::Clamp(Input.Move.Y * 3.3f, -3.4f, 3.4f); Z = FMath::Lerp(0.25f, 2.1f, FMath::Clamp(Input.ShootPower - 0.25f, 0.f, 1.f)); Pw = FMath::Clamp(Input.ShootPower, 0.35f, 1.f); bFire = true;
		}
		else if ((!bUser && ShootT > 1.2f) || ShootT > 14.f)
		{
			const bool bMiddle = FMath::FRand() < 0.14f;
			Y = bMiddle ? Rnd(-0.6f, 0.6f) : (FMath::RandBool() ? 1.f : -1.f) * Rnd(1.4f, 3.45f); Z = Rnd(0.3f, 2.f); Pw = Rnd(0.6f, 0.92f); bFire = true;
		}
		if (bFire)
		{
			Shoot(ShootTaker, Y, Z, Pw, false);
			// the keeper picks a side as the taker strikes: yours from the stick, the CPU's a guess
			const bool bUserKeeper = !bAutoplay && ShootKeeper && ShootKeeper->Team == UserTeam;
			if (bUserKeeper) ShootGuess = Input.Move.Y > 0.3f ? 1 : Input.Move.Y < -0.3f ? -1 : 0;
			else { const float R = FMath::FRand(); ShootGuess = R < 0.42f ? -1 : R < 0.84f ? 1 : 0; }
			ShootPhase = 1; ShootT = 0.f;
		}
		return;
	}
	if (ShootPhase == 1)
	{
		if (ShootKeeper && !bShootDived && Ball->Vel.Size() > 5.f && ShootT < 1.f)
		{
			// where is it going?
			const float Tm = (HalfL - Ball->Pos.X) / FMath::Max(1.f, Ball->Vel.X);
			const float GY = Ball->Pos.Y + Ball->Vel.Y * Tm, GZ = Ball->Pos.Z + Ball->Vel.Z * Tm - 0.5f * Gravity * Tm * Tm;
			const int32 Side = FMath::Abs(GY) < 1.1f ? 0 : (GY > 0 ? 1 : -1);
			if (ShootGuess != 0) ShootKeeper->StartDive(ShootGuess, FMath::Clamp(GZ / 2.4f, 0.f, 1.f));
			const float Spd = Ball->Vel.Size();
			const float PSave = 0.7f + ShootKeeper->Data.Keeping / 100.f * 0.25f + 0.08f * Sty(ShootKeeper, EFootieStyle::Reflexes)
				- (Spd > 27.f ? 0.18f : 0.f) - (FMath::Abs(GY) > 2.8f ? 0.25f : 0.f) - (GZ > 1.9f ? 0.15f : 0.f);
			bShootSave = Side == ShootGuess && FMath::Abs(GY) < GoalHalfW + 0.1f && GZ < GoalH && FMath::FRand() < PSave;
			bShootDived = true;
		}
		if (bShootSave && Ball->Pos.X > HalfL - 1.2f)
		{
			Ball->Vel = FVector(-Ball->Vel.X * 0.25f, Ball->Vel.Y * 0.3f + Rnd(-4, 4), FMath::Abs(Ball->Vel.Z) * 0.4f + 2.f);
			Ball->LastTouch = ShootKeeper; bShootSave = false; Sfx(OohSound, 1.f); KickSfx(0.4f); Rate(ShootKeeper, 0.4f);
			if (Sty(ShootKeeper, EFootieStyle::Reflexes) > 0) Proc(ShootKeeper, EFootieStyle::Reflexes);
			ShootGuess = 99; // remembers it was saved
		}
		int32 Res = -1;
		if (Ball->InGoal != 0) { Res = 1; Ball->InGoal = 0; }
		else if (ShootT > 0.3f && (Ball->Pos.X > HalfL + 0.5f || FMath::Abs(Ball->Pos.Y) > HalfW || (Ball->Vel.Size() < 1.f && ShootT > 1.f) || ShootT > 4.f)) Res = 0;
		if (Res >= 0)
		{
			ShootRes[t].Add(Res);
			Teams[t].Shots = ShotSnap[t].Shots; Teams[t].OnTarget = ShotSnap[t].OnTarget;
			if (Res) { Flash(TEXT("SCORED!"), 1.6f, Teams[t].Def.Shirt * 0.6f); Sfx(NetSound, 0.9f); Sfx(RoarSound, 0.7f); CrowdReact(0, t); Rate(ShootTaker, 0.1f); Say(FString::Printf(TEXT("%s buries it!"), *ShootTaker->Data.Name), 2.5f); }
			else if (ShootGuess == 99) { Flash(TEXT("SAVED!"), 1.6f); Say(FString::Printf(TEXT("Saved by %s!"), *ShootKeeper->Data.Name), 2.5f); }
			else { Flash(TEXT("MISSED!"), 1.6f); Sfx(OohSound, 0.9f); CrowdReact(1, t); Rate(ShootTaker, -0.3f); Say(FString::Printf(TEXT("%s misses!"), *ShootTaker->Data.Name), 2.5f); }
			ShootPhase = 2; ShootT = 0.f;
		}
		return;
	}
	if (ShootPhase == 2 && ShootT > 1.8f) { ShootTurn = 1 - ShootTurn; ShootoutNext(); }
}

void AFootieMatch::DebugMenu(int32 InMode, bool bSquad, int32 Len)
{
	if (State != EFootieState::Menu) QuitToMenu();
	if (Len >= 0) MenuLen = FMath::Clamp(Len, 0, 4);
	MenuMode = (EFootieMode)FMath::Clamp(InMode, 0, 2); bShowSquad = bSquad; SquadSide = 0; MenuRow = MenuMenuIndex(MR_Go);
}

void AFootieMatch::DebugKickOff(bool bWatch)
{
	if (State != EFootieState::Menu) return;
	bMenuWatch = bWatch; bShowSquad = false; MenuRow = MenuMenuIndex(MR_Go);
	FFootieMenuInput In; In.bConfirm = true; MenuInput(In);
}

void AFootieMatch::DebugFullTime()
{
	if (State == EFootieState::Play || State == EFootieState::Restart || State == EFootieState::Stopped) { Pending = nullptr; FullTime(); }
}
