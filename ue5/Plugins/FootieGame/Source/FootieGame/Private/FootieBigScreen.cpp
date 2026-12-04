#include "FootieBigScreen.h"
#include "FootieMatch.h"
#include "FootieBall.h"
#include "FootiePlayer.h"
#include "FootieDraw.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

using namespace Footie;
namespace FD = FootieDraw;

AFootieBigScreen::AFootieBigScreen()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetMobility(EComponentMobility::Movable);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SM(TEXT("/Game/Footie/Stadium/SM_BigScreen.SM_BigScreen"));
	if (SM.Succeeded()) Mesh->SetStaticMesh(SM.Object);
	Feed = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Feed"));
	Feed->SetupAttachment(RootComponent);
	Feed->bCaptureEveryFrame = false; Feed->bCaptureOnMovement = false;
	Feed->CaptureSource = SCS_FinalColorLDR;
	Feed->FOVAngle = 28.f;
	Feed->SetUsingAbsoluteLocation(true); Feed->SetUsingAbsoluteRotation(true);
}

void AFootieBigScreen::Init(AFootieMatch* InMatch, bool bInDirector)
{
	Match = InMatch; bDirector = bInDirector;
	Screen = LoadObject<UTextureRenderTarget2D>(nullptr, TEXT("/Game/Footie/Stadium/RT_BigScreen.RT_BigScreen"));
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Footie/Stadium/M_BigScreen.M_BigScreen")))
		for (int32 i = 0; i < Mesh->GetNumMaterials(); ++i)
			if (Mesh->GetMaterialSlotNames().IsValidIndex(i) && Mesh->GetMaterialSlotNames()[i].ToString().Contains(TEXT("Screen"))) Mesh->SetMaterial(i, M);
	if (bDirector && bLiveFeed)
	{
		FeedRT = UKismetRenderingLibrary::CreateRenderTarget2D(this, 640, 360, RTF_RGBA8);
		Feed->TextureTarget = FeedRT;
		// a cheap picture: no motion blur or bloom fringes on a 16 m LED wall
		Feed->ShowFlags.SetMotionBlur(false); Feed->ShowFlags.SetBloom(false);
		Feed->ShowFlags.SetScreenSpaceReflections(false); Feed->ShowFlags.SetAmbientOcclusion(false);
	}
	else Feed->Deactivate();
}

void AFootieBigScreen::MoveFeedCamera(float Dt)
{
	if (!Match || !Match->Ball) return;
	// the screen director's camera: low and tight, behind the play, looking at the ball
	const FVector B = Match->Ball->Pos;
	const int32 Att = Match->Ball->LastTouch ? Match->Teams[Match->Ball->LastTouch->Team].Dir : 1;
	const FVector Want(B.X - Att * 16.f, B.Y - 10.f * FMath::Sign(B.Y + 0.01f) - 4.f, 6.5f);
	if (!bCamInit) { CamPos = Want; bCamInit = true; }
	CamPos = FMath::VInterpTo(CamPos, Want, Dt, 1.2f);
	const FVector W = Match->PitchToWorldPos(CamPos), L = Match->PitchToWorldPos(FVector(B.X, B.Y, 0.6f));
	Feed->SetWorldLocationAndRotation(W, (L - W).Rotation());
}

void AFootieBigScreen::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bDirector || !Match || !Screen) return;
	T += Dt;
	for (int32 t = 0; t < 2; ++t)
		if (Match->Teams[t].Score != PrevScore[t]) { if (Match->Teams[t].Score > PrevScore[t]) { GoalAt = T; GoalTeam = t; } PrevScore[t] = Match->Teams[t].Score; }
	if (Match->Banner != PrevBanner) { PrevBanner = Match->Banner; BannerAt = T; }
	if (FeedRT && bLiveFeed)
	{
		MoveFeedCamera(Dt);
		FeedAcc += Dt;
		if (FeedAcc >= 1.f / FMath::Max(1.f, FeedFps) && Match->State != EFootieState::Menu) { FeedAcc = 0.f; Feed->CaptureScene(); }
	}
	DrawAcc += Dt;
	if (DrawAcc >= 1.f / 30.f) { DrawAcc = 0.f; Draw(); }
}

void AFootieBigScreen::Draw()
{
	UCanvas* C = nullptr; FVector2D Size; FDrawToRenderTargetContext Ctx;
	UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this, Screen, C, Size, Ctx);
	if (!C) { UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this, Ctx); return; }
	const float W = Size.X, H = Size.Y, U = H / 576.f;
	const FFootieTeam& Ho = Match->Teams[0]; const FFootieTeam& Aw = Match->Teams[1];
	const FLinearColor Navy(0.01f, 0.015f, 0.04f, 1.f), Gold(1.f, 0.78f, 0.2f, 1.f);
	const EFootieState S = Match->State;
	const float SinceGoal = T - GoalAt;

	auto ScoreLine = [&](float Y, float Px)
	{
		FD::Crest(C, Ho.Def.Club, W / 2 - 330 * U, Y - Px * 0.15f, Px * 1.3f);
		FD::Crest(C, Aw.Def.Club, W / 2 + 330 * U - Px * 1.3f, Y - Px * 0.15f, Px * 1.3f);
		FD::Text(C, Ho.Def.Short, W / 2 - 110 * U, Y, Px, FLinearColor::White, FD::Right);
		FD::Text(C, Aw.Def.Short, W / 2 + 110 * U, Y, Px, FLinearColor::White, FD::Left);
		FD::Text(C, FString::Printf(TEXT("%d - %d"), Ho.Score, Aw.Score), W / 2, Y, Px, Gold, FD::Centre);
	};

	if (S == EFootieState::Menu)
	{
		// before kick-off: both clubs, pulsing
		FD::Gradient(C, 0, 0, W, H, FLinearColor(0.02f, 0.04f, 0.1f), Navy, 12);
		FD::Rect(C, 0, 0, W / 2, 10 * U, Ho.Def.Shirt); FD::Rect(C, W / 2, 0, W / 2, 10 * U, Aw.Def.Shirt);
		const float P = 1.f + 0.04f * FMath::Sin(T * 3.f);
		FD::Crest(C, Ho.Def.Club, W * 0.25f - 110 * U * P, 120 * U, 220 * U * P);
		FD::Crest(C, Aw.Def.Club, W * 0.75f - 110 * U * P, 120 * U, 220 * U * P);
		FD::Text(C, TEXT("v"), W / 2, 190 * U, 70 * U, Gold, FD::Centre);
		FD::Text(C, Ho.Def.Name.ToUpper(), W * 0.25f, 370 * U, 34 * U, FLinearColor::White, FD::Centre);
		FD::Text(C, Aw.Def.Name.ToUpper(), W * 0.75f, 370 * U, 34 * U, FLinearColor::White, FD::Centre);
		if (FMath::Fmod(T, 1.2f) < 0.85f) FD::Text(C, TEXT("KICK-OFF SOON"), W / 2, 470 * U, 40 * U, Gold, FD::Centre);
	}
	else if ((S == EFootieState::Goal || SinceGoal < 7.f) && SinceGoal < 9.f && S != EFootieState::Replay)
	{
		// GOAL takeover: flashing team colours, racing stripes, the scorer
		const FFootieTeamDef& D = Match->Teams[GoalTeam].Def;
		const bool bFlip = FMath::Fmod(SinceGoal, 0.5f) < 0.25f && SinceGoal < 3.f;
		const FLinearColor Bg = bFlip ? (D.Pattern > 0 ? D.Alt : FLinearColor::White) : D.Shirt;
		FD::Rect(C, 0, 0, W, H, Bg);
		const FLinearColor St = FD::WithA(bFlip ? D.Shirt : (D.Pattern > 0 ? D.Alt : FLinearColor::White), 0.35f);
		for (int32 i = 0; i < 9; ++i) FD::Slant(C, FMath::Fmod(SinceGoal * 700 * U + i * 160 * U, W + 300 * U) - 150 * U, 0, 50 * U, H, 120 * U, St);
		const float Sc = FMath::Lerp(2.f, 1.f, FD::OutBack(SinceGoal / 0.5f)) * (1.f + 0.05f * FMath::Sin(SinceGoal * 9.f));
		const FLinearColor InkC = FD::InkOn(Bg);
		FD::Text(C, TEXT("GOAL!"), W / 2, H * 0.42f - 95 * U * Sc, 190 * U * Sc, InkC, FD::Centre);
		FString Scorer = Match->Lower, Rest; Match->Lower.Split(TEXT("   "), &Scorer, &Rest);
		FD::Rect(C, 0, H - 150 * U, W, 150 * U, FLinearColor(0, 0, 0, 0.55f));
		FD::Text(C, Scorer.ToUpper(), W / 2, H - 140 * U, 44 * U, FLinearColor::White, FD::Centre);
		ScoreLine(H - 78 * U, 46 * U);
	}
	else if (S == EFootieState::HalfTime || S == EFootieState::FullTime)
	{
		FD::Gradient(C, 0, 0, W, H, FLinearColor(0.02f, 0.04f, 0.1f), Navy, 12);
		FD::Text(C, S == EFootieState::HalfTime ? TEXT("HALF TIME") : TEXT("FULL TIME"), W / 2, 30 * U, 58 * U, Gold, FD::Centre);
		ScoreLine(120 * U, 64 * U);
		const float PT = FMath::Max(0.01f, Ho.Possession + Aw.Possession);
		struct FR { const TCHAR* L; float A, B; FString SA, SB; };
		const FR Rows[] = {
			{ TEXT("POSSESSION"), Ho.Possession, Aw.Possession, FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Ho.Possession / PT * 100)), FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Aw.Possession / PT * 100)) },
			{ TEXT("SHOTS"), (float)Ho.Shots, (float)Aw.Shots, FString::FromInt(Ho.Shots), FString::FromInt(Aw.Shots) },
			{ TEXT("ON TARGET"), (float)Ho.OnTarget, (float)Aw.OnTarget, FString::FromInt(Ho.OnTarget), FString::FromInt(Aw.OnTarget) },
			{ TEXT("CORNERS"), (float)Ho.Corners, (float)Aw.Corners, FString::FromInt(Ho.Corners), FString::FromInt(Aw.Corners) } };
		for (int32 i = 0; i < 4; ++i)
		{
			const float Y = 250 * U + i * 74 * U, Sum = Rows[i].A + Rows[i].B, HS = Sum > 0 ? Rows[i].A / Sum : 0.5f;
			FD::Text(C, Rows[i].L, W / 2, Y, 24 * U, FLinearColor(0.75f, 0.8f, 0.9f), FD::Centre);
			FD::Text(C, Rows[i].SA, 120 * U, Y + 6 * U, 40 * U, FLinearColor::White);
			FD::Text(C, Rows[i].SB, W - 120 * U, Y + 6 * U, 40 * U, FLinearColor::White, FD::Right);
			FD::Rect(C, W / 2 - 300 * U * HS, Y + 38 * U, 300 * U * HS, 10 * U, Ho.Def.Shirt);
			FD::Rect(C, W / 2, Y + 38 * U, 300 * U * (1 - HS), 10 * U, Aw.Def.Shirt);
		}
	}
	else
	{
		// live: the feed (or a dark plate), the score strip and clock along the bottom
		if (FeedRT && bLiveFeed)
		{
			FCanvasTileItem F(FVector2D::ZeroVector, FeedRT->GetResource(), FVector2D(W, H), FLinearColor::White);
			F.BlendMode = SE_BLEND_Opaque; C->DrawItem(F);
		}
		else FD::Gradient(C, 0, 0, W, H, FLinearColor(0.02f, 0.05f, 0.04f), Navy, 12);
		if (S == EFootieState::Replay)
		{
			FD::Slant(C, 24 * U, 22 * U, 230 * U, 56 * U, 12 * U, FLinearColor(0.72f, 0.03f, 0.06f, 0.95f));
			if (FMath::Fmod(T, 1.f) < 0.6f) FD::Rect(C, 44 * U, 42 * U, 16 * U, 16 * U, FLinearColor::White);
			FD::Text(C, TEXT("REPLAY"), 150 * U, 30 * U, 36 * U, FLinearColor::White, FD::Centre);
		}
		// event flash at the top: cards, saves, offside...
		if (Match->BannerTime > 0 && S != EFootieState::Replay && !Match->Banner.StartsWith(TEXT("GOAL")))
		{
			const float E = FD::OutCubic((T - BannerAt) / 0.3f), A = FMath::Clamp(Match->BannerTime * 2.f, 0.f, 1.f);
			const FLinearColor Tint = Match->BannerTint;
			FD::Rect(C, 0, 24 * U, W * E, 74 * U, FLinearColor(Tint.R, Tint.G, Tint.B, 0.9f * A));
			FD::Rect(C, 0, 24 * U, W * E, 5 * U, FD::WithA(Gold, A));
			FD::Text(C, Match->Banner, W / 2, 36 * U, 46 * U, FD::WithA(FLinearColor::White, A * E), FD::Centre);
		}
		const float BY = H - 104 * U;
		FD::Rect(C, 0, BY, W, 104 * U, FLinearColor(0.01f, 0.015f, 0.04f, 0.88f));
		FD::Rect(C, 0, BY, W / 2, 6 * U, Ho.Def.Shirt); FD::Rect(C, W / 2, BY, W / 2, 6 * U, Aw.Def.Shirt);
		ScoreLine(BY + 26 * U, 54 * U);
		const int32 Min = FMath::FloorToInt(Match->Clock), Sec = FMath::FloorToInt(FMath::Fmod(Match->Clock, 1.f) * 60);
		const float Reg = Match->Half == 1 ? 45.f : 90.f;
		const FString Clock = Match->Clock > Reg ? FString::Printf(TEXT("%d' +%d"), (int32)Reg, FMath::Max(1, FMath::RoundToInt(Match->Added))) : FString::Printf(TEXT("%02d:%02d"), Min, Sec);
		FD::Rect(C, W - 190 * U, 22 * U, 166 * U, 56 * U, FLinearColor(0.01f, 0.015f, 0.04f, 0.85f));
		FD::Text(C, Clock, W - 107 * U, 30 * U, 36 * U, FLinearColor::White, FD::Centre);
	}
	UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this, Ctx);
}
