#include "FootieHUD.h"
#include "FootieMatch.h"
#include "FootieBall.h"
#include "FootiePlayer.h"
#include "FootiePlayerController.h"
#include "FootieDraw.h"
#include "EngineUtils.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "FootieTeams.h"
#include "FootieCompetition.h"

using namespace Footie;
namespace FD = FootieDraw;

namespace
{
	const FLinearColor Ink(0.012f, 0.016f, 0.035f, 0.92f);   // panel navy
	const FLinearColor Ink2(0.03f, 0.045f, 0.09f, 0.92f);
	const FLinearColor Gold(1.f, 0.78f, 0.2f);
	FLinearColor Lighter(const FLinearColor& C, float K) { return FLinearColor(FMath::Lerp(C.R, 1.f, K), FMath::Lerp(C.G, 1.f, K), FMath::Lerp(C.B, 1.f, K), C.A); }
}

void AFootieHUD::Text(const FString& S, float X, float Y, const FLinearColor& C, float Scale, bool bCenter)
{
	FD::Text(Canvas, S, X, Y, 17.f * Scale, C, bCenter ? FD::Centre : FD::Left, true, FMath::Max(1.f, 1.6f * Scale));
}

void AFootieHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Match) for (TActorIterator<AFootieMatch> It(GetWorld()); It; ++It) { Match = *It; break; }
	if (!Match || !Canvas || !Match->Ball) return;
	const float Dt = FMath::Min(GetWorld()->DeltaRealTimeSeconds, 0.1f); Now += Dt;
	const float SW = Canvas->SizeX, SH = Canvas->SizeY, U = SH / 1080.f;
	if ((int32)Match->State != PrevState) { PrevState = (int32)Match->State; StateAt = Now; }
	if (Match->State == EFootieState::Menu) { BugIn = 0.f; PrevScore[0] = PrevScore[1] = 0; Menu(); return; }
	// goals: remember when each score changed (drives the pop, the flash and the confetti)
	for (int32 t = 0; t < 2; ++t)
		if (Match->Teams[t].Score != PrevScore[t])
		{
			if (Match->Teams[t].Score > PrevScore[t])
			{
				ScoreAt[t] = Now;
				const FFootieTeamDef& D = Match->Teams[t].Def;
				for (int32 i = 0; i < 160; ++i)
				{
					FConfetti C; C.P = FVector2D(SW * FMath::FRandRange(0.2f, 0.8f), -20.f * U);
					C.V = FVector2D(FMath::FRandRange(-260.f, 260.f), FMath::FRandRange(80.f, 520.f)) * U;
					C.Rot = FMath::FRandRange(0.f, 6.28f); C.Spin = FMath::FRandRange(4.f, 12.f); C.Life = FMath::FRandRange(2.5f, 4.5f);
					const int32 K = i % 3; C.C = K == 0 ? D.Shirt : K == 1 ? D.Alt : FLinearColor(1, 1, 1); C.C.A = 1;
					Confetti.Add(C);
				}
			}
			PrevScore[t] = Match->Teams[t].Score;
		}

	Scorebug(U, Dt);
	GoalSting(U);
	Banner(U);
	StepConfetti(Dt, U);

	// controlled player: name over the head, power bar, and a card bottom-left
	if (AFootiePlayer* C = Match->Controlled)
	{
		const FLinearColor TC = Match->Teams[C->Team].Def.Shirt;
		const FVector P = Project(C->GetActorLocation() + FVector(0, 0, 120));
		if (P.Z > 0)
		{
			const FString N = FString::Printf(TEXT("%d  %s"), C->Data.Number, *C->Data.Name.ToUpper());
			const float W = FD::Measure(N, 15.f * U).X + 18.f * U;
			FD::Slant(Canvas, P.X - W / 2, P.Y - 40 * U, W, 22 * U, 5 * U, FLinearColor(0.01f, 0.015f, 0.03f, 0.75f));
			FD::Rect(Canvas, P.X - W / 2 + 2 * U, P.Y - 18 * U, W - 4 * U, 2.5f * U, FD::WithA(Gold, 0.9f));
			FD::Text(Canvas, N, P.X + 2.5f * U, P.Y - 38 * U, 15.f * U, Gold, FD::Centre);
			if (Match->Charging > 0)
			{
				const float BW = 96 * U, BX = P.X - BW / 2, BY = P.Y - 8 * U;
				FD::Rect(Canvas, BX - 2 * U, BY - 2 * U, BW + 4 * U, 11 * U, FLinearColor(0, 0, 0, 0.75f));
				const int32 Seg = 12; const float Lit = Match->Charging * Seg;
				for (int32 i = 0; i < Seg; ++i)
				{
					const float A = FMath::Clamp(Lit - i, 0.f, 1.f);
					const FLinearColor SC = FLinearColor::LerpUsingHSV(FLinearColor(0.2f, 0.95f, 0.3f), FLinearColor(1, 0.12f, 0.08f), (float)i / Seg);
					FD::Rect(Canvas, BX + i * BW / Seg + 1, BY, BW / Seg - 2, 7 * U, FD::WithA(SC, 0.25f + 0.75f * A));
				}
			}
		}
		const float CX = 40 * U, CY = SH - 92 * U;
		FD::Slant(Canvas, CX, CY, 380 * U, 54 * U, 10 * U, Ink);
		FD::Rect(Canvas, CX + 6 * U, CY + 50 * U, 370 * U, 4 * U, TC);
		FD::Text(Canvas, FString::FromInt(C->Data.Number), CX + 46 * U, CY + 8 * U, 34 * U, Gold, FD::Centre);
		FD::Text(Canvas, C->Data.Name.ToUpper(), CX + 82 * U, CY + 8 * U, 20 * U, FLinearColor::White);
		FD::Text(Canvas, TEXT("STAMINA"), CX + 82 * U, CY + 32 * U, 11 * U, FLinearColor(0.7f, 0.75f, 0.85f), FD::Left, false);
		FD::Rect(Canvas, CX + 140 * U, CY + 35 * U, 210 * U, 7 * U, FLinearColor(1, 1, 1, 0.12f));
		FD::Rect(Canvas, CX + 140 * U, CY + 35 * U, 210 * U * C->Stamina, 7 * U, FLinearColor::LerpUsingHSV(FLinearColor(1, 0.3f, 0.1f), FLinearColor(0.3f, 0.85f, 1.f), C->Stamina));
		FD::Rect(Canvas, CX + 140 * U + 210 * U * C->Fitness - 1, CY + 33 * U, 2 * U, 11 * U, FLinearColor(1, 1, 1, 0.6f));
		// role and playstyle chips above the card
		float ChipX = CX + 6 * U;
		const FString RoleS = FString(Footie::RoleName(C->Data.PlayRole)).ToUpper();
		if (!RoleS.IsEmpty()) { const float W = FD::Measure(RoleS, 12 * U).X + 14 * U; FD::Rect(Canvas, ChipX, CY - 24 * U, W, 20 * U, FLinearColor(0.2f, 0.35f, 0.6f, 0.9f)); FD::Text(Canvas, RoleS, ChipX + 7 * U, CY - 21 * U, 12 * U, FLinearColor::White); ChipX += W + 4 * U; }
		for (int32 k = 0; k < (int32)EFootieStyle::Count; ++k)
		{
			const float Lv = C->Data.Style((EFootieStyle)k); if (Lv <= 0) continue;
			const FString L = FString(Footie::StyleShort((EFootieStyle)k)) + (Lv > 1.f ? TEXT("+") : TEXT(""));
			const float W = FD::Measure(L, 12 * U).X + 12 * U;
			FD::Rect(Canvas, ChipX, CY - 24 * U, W, 20 * U, Lv > 1.f ? FD::WithA(Gold, 0.95f) : FLinearColor(0.02f, 0.03f, 0.06f, 0.85f));
			FD::Text(Canvas, L, ChipX + 6 * U, CY - 21 * U, 12 * U, Lv > 1.f ? FLinearColor(0.05f, 0.04f, 0.02f) : Gold);
			ChipX += W + 4 * U;
		}
	}

	// radar (bottom centre) with the pitch markings
	{
		const float RW = 300 * U, RH = RW * (2 * HalfW) / (2 * HalfL), RX = SW / 2 - RW / 2, RY = SH - RH - 30 * U;
		FD::Rect(Canvas, RX - 4 * U, RY - 4 * U, RW + 8 * U, RH + 8 * U, FLinearColor(0.01f, 0.02f, 0.03f, 0.55f));
		FD::Rect(Canvas, RX, RY, RW, RH, FLinearColor(0.05f, 0.22f, 0.08f, 0.55f));
		const FLinearColor LC(1, 1, 1, 0.28f);
		auto PX = [&](float X) { return RX + (X + HalfL) / (2 * HalfL) * RW; };
		auto PY = [&](float Y) { return RY + (HalfW - Y) / (2 * HalfW) * RH; };
		FD::Rect(Canvas, PX(0) - 0.5f, RY, 1.5f, RH, LC);
		for (int32 S = -1; S <= 1; S += 2)
		{
			const float X0 = PX(S * HalfL), X1 = PX(S * (HalfL - BoxDepth));
			FD::Rect(Canvas, FMath::Min(X0, X1), PY(BoxHalfW), FMath::Abs(X1 - X0), 1.5f, LC);
			FD::Rect(Canvas, FMath::Min(X0, X1), PY(-BoxHalfW), FMath::Abs(X1 - X0), 1.5f, LC);
			FD::Rect(Canvas, X1 - 0.5f, PY(BoxHalfW), 1.5f, PY(-BoxHalfW) - PY(BoxHalfW), LC);
		}
		auto Dot = [&](float X, float Y, const FLinearColor& Col, float S) { FD::Rect(Canvas, PX(X) - S / 2, PY(Y) - S / 2, S, S, Col); };
		for (int32 t = 0; t < 2; ++t)
			for (AFootiePlayer* P : Match->Teams[t].Players)
				if (P)
				{
					const bool bMe = P == Match->Controlled;
					if (bMe) Dot(P->Pos.X, P->Pos.Y, FLinearColor(0, 0, 0, 0.8f), 12 * U);
					Dot(P->Pos.X, P->Pos.Y, bMe ? Gold : Match->Teams[t].Def.Shirt, (bMe ? 9 : 7) * U);
				}
		const float Pulse = 5.f + 2.f * FMath::Sin(Now * 8.f);
		Dot(Match->Ball->Pos.X, Match->Ball->Pos.Y, FLinearColor::White, Pulse * U);
	}

	// skill move caption over the player
	if (Match->SkillTextTime > 0 && Match->SkillBy && !Match->IsReplaying())
	{
		const FVector P = Project(Match->SkillBy->GetActorLocation() + FVector(0, 0, 150));
		const float A = FMath::Clamp(Match->SkillTextTime * 2.f, 0.f, 1.f), Rise = (1 - A) * 20 * U;
		if (P.Z > 0) FD::Text(Canvas, Match->SkillText.ToUpper(), P.X, P.Y - 66 * U - Rise, 18 * U, FLinearColor(0.45f, 0.95f, 1.f, A), FD::Centre, true, 2 * U);
	}

	// a playstyle that just made the difference, over the player
	if (Match->StyleTextTime > 0 && Match->StyleBy && !Match->IsReplaying())
	{
		const FVector P = Project(Match->StyleBy->GetActorLocation() + FVector(0, 0, 135));
		const float A = FMath::Clamp(Match->StyleTextTime * 2.f, 0.f, 1.f), S = FD::OutBack(FMath::Clamp((1.6f - Match->StyleTextTime) / 0.25f, 0.f, 1.f));
		if (P.Z > 0)
		{
			const float Px = 15.f * U * S, W = FD::Measure(Match->StyleText, Px).X + 30 * U;
			FD::Slant(Canvas, P.X - W / 2, P.Y - 96 * U, W, 24 * U * S, 6 * U, FD::WithA(Gold, 0.95f * A));
			FD::Rect(Canvas, P.X - W / 2 + 8 * U, P.Y - 88 * U, 8 * U * S, 8 * U * S, FD::WithA(FLinearColor(0.05f, 0.04f, 0.02f), A));
			FD::Text(Canvas, Match->StyleText, P.X + 8 * U, P.Y - 93 * U, Px, FD::WithA(FLinearColor(0.05f, 0.04f, 0.02f), A), FD::Centre);
		}
	}
	// commentary line, above the radar
	if (Match->CaptionTime > 0 && !Match->Caption.IsEmpty())
	{
		const float A = FMath::Clamp(Match->CaptionTime * 2.f, 0.f, 1.f), Px = 18 * U, W = FD::Measure(Match->Caption, Px, false).X + 40 * U;
		const float CY = SH - 300 * U * (2 * HalfW) / (2 * HalfL) - 78 * U;
		FD::Rect(Canvas, SW / 2 - W / 2, CY, W, 32 * U, FLinearColor(0.01f, 0.015f, 0.03f, 0.7f * A));
		FD::Rect(Canvas, SW / 2 - W / 2, CY, 4 * U, 32 * U, FD::WithA(Gold, A));
		FD::Text(Canvas, Match->Caption, SW / 2 + 2 * U, CY + 6 * U, Px, FD::WithA(FLinearColor(0.92f, 0.94f, 1.f), A), FD::Centre, false);
	}
	// penalty shootout tracker
	if (Match->State == EFootieState::Shootout || (Match->ShootRes[0].Num() && Match->State != EFootieState::FullTime))
	{
		const float PW = 440 * U, PX = SW / 2 - PW / 2, PY = 110 * U;
		FD::Rect(Canvas, PX, PY, PW, 86 * U, FLinearColor(0.01f, 0.015f, 0.04f, 0.9f));
		FD::Text(Canvas, TEXT("PENALTIES"), SW / 2, PY - 26 * U, 18 * U, Gold, FD::Centre, true, 2 * U);
		for (int32 t = 0; t < 2; ++t)
		{
			const float RY = PY + 10 * U + t * 38 * U;
			FD::Crest(Canvas, Match->Teams[t].Def.Club, PX + 10 * U, RY, 30 * U);
			FD::Text(Canvas, Match->Teams[t].Def.Short, PX + 48 * U, RY + 4 * U, 20 * U, FLinearColor::White);
			const TArray<int32>& R = Match->ShootRes[t];
			for (int32 k = 0; k < FMath::Max(5, R.Num()); ++k)
			{
				const FLinearColor C = k >= R.Num() ? FLinearColor(1, 1, 1, 0.2f) : R[k] ? FLinearColor(0.15f, 0.85f, 0.3f) : FLinearColor(0.9f, 0.12f, 0.1f);
				FD::Rect(Canvas, PX + 120 * U + k * 30 * U, RY + 6 * U, 20 * U, 20 * U, C);
			}
		}
		if (Match->State == EFootieState::Shootout && Match->Controlled && !Match->bAutoplay)
			FD::Text(Canvas, Match->Controlled->IsGK() ? TEXT("Keeper: hold left or right as the kick is struck to dive") : TEXT("Aim with the stick, hold and release Shoot for height"),
				SW / 2, PY + 96 * U, 15 * U, FLinearColor(0.85f, 0.9f, 1.f), FD::Centre, false, 1.5f * U);
	}

	// replay badge
	if (Match->IsReplaying())
	{
		const float BX = SW - 300 * U, BY = 32 * U;
		FD::Slant(Canvas, BX, BY, 260 * U, 46 * U, 10 * U, FLinearColor(0.72f, 0.03f, 0.06f, 0.95f));
		if (FMath::Fmod(Now, 1.f) < 0.6f) FD::Rect(Canvas, BX + 22 * U, BY + 17 * U, 12 * U, 12 * U, FLinearColor::White);
		FD::Text(Canvas, TEXT("REPLAY"), BX + 140 * U, BY + 8 * U, 28 * U, FLinearColor::White, FD::Centre);
		FD::Text(Canvas, TEXT("Space / A to skip"), BX + 135 * U, BY + 54 * U, 14 * U, FLinearColor(1, 1, 1, 0.8f), FD::Centre, false, 1.5f * U);
	}

	if (Match->State == EFootieState::HalfTime || Match->State == EFootieState::FullTime)
	{
		Stats(SW / 2, SH * 0.25f);
		Options(Match->PanelOptions(), Match->PanelRow, SW / 2, SH * 0.25f + 38 * U * (Match->State == EFootieState::FullTime ? 14.2f : 12.2f));
	}

	if (AFootiePlayerController* PC = Cast<AFootiePlayerController>(PlayerOwner))
		if (PC->bPaused)
		{
			FD::Rect(Canvas, 0, 0, SW, SH, FLinearColor(0, 0, 0, 0.6f));
			FD::Text(Canvas, TEXT("PAUSED"), SW / 2, SH * 0.2f, 54 * U, FLinearColor::White, FD::Centre, true, 3 * U);
			if (Match->IsCompetitionLive()) Options({ TEXT("Resume"), TEXT("Forfeit, play the next match"), TEXT("Forfeit and quit to menu") }, PC->PauseRow, SW / 2, SH * 0.33f);
			else Options({ TEXT("Resume"), TEXT("Restart match"), TEXT("Quit to menu") }, PC->PauseRow, SW / 2, SH * 0.33f);
			Controls(SW / 2, SH * 0.6f, U);
		}
}

void AFootieHUD::Scorebug(float U, float Dt)
{
	const FFootieTeam* T[2] = { &Match->Teams[0], &Match->Teams[1] };
	BugIn = FMath::Min(1.f, BugIn + Dt * 1.6f);
	const float Drop = (1.f - FD::OutCubic(BugIn)) * 90.f * U;
	const float X0 = 40 * U, Y0 = 32 * U - Drop, H = 46 * U;

	// clock
	const float CW = 116 * U;
	FD::Gradient(Canvas, X0, Y0, CW, H, Ink2, Ink, 6);
	const int32 Min = FMath::FloorToInt(Match->Clock), Sec = FMath::FloorToInt(FMath::Fmod(Match->Clock, 1.f) * 60);
	const float Reg = Match->Half == 1 ? 45.f : 90.f;
	const bool bAdded = Match->Clock > Reg;
	const FString Clock = bAdded ? FString::Printf(TEXT("%d:00"), (int32)Reg) : FString::Printf(TEXT("%02d:%02d"), Min, Sec);
	FD::Text(Canvas, Clock, X0 + CW / 2, Y0 + 8 * U, 26 * U, FLinearColor::White, FD::Centre);
	FD::Rect(Canvas, X0 + 10 * U, Y0 + H - 6 * U, (CW - 20 * U) * FMath::Clamp((Match->Clock - (Reg - 45.f)) / 45.f, 0.f, 1.f), 2.f * U, FD::WithA(Gold, 0.85f));

	// team blocks and the score
	const float TW = 152 * U, SWd = 108 * U, Gap = 3 * U;
	const float HX = X0 + CW + Gap, SX = HX + TW + Gap, AX = SX + SWd + Gap;
	for (int32 t = 0; t < 2; ++t)
	{
		const FFootieTeamDef& D = T[t]->Def;
		const float BX = t == 0 ? HX : AX;
		FD::Gradient(Canvas, BX, Y0, TW, H, FLinearColor(0.05f, 0.07f, 0.13f, 0.93f), Ink, 6);
		// kit bar along the bottom: shirt, with the second colour for patterned shirts
		FD::Rect(Canvas, BX, Y0 + H - 6 * U, TW, 6 * U, D.Shirt);
		if (D.Pattern > 0) for (int32 k = 0; k < 6; k += 2) FD::Rect(Canvas, BX + TW * k / 6.f, Y0 + H - 6 * U, TW / 6.f, 6 * U, D.Alt);
		const float CrestX = t == 0 ? BX + 8 * U : BX + TW - 42 * U;
		FD::Crest(Canvas, D.Club, CrestX, Y0 + 3 * U, 34 * U);
		FD::Text(Canvas, D.Short, t == 0 ? BX + 50 * U : BX + TW - 50 * U, Y0 + 9 * U, 25 * U, FLinearColor::White, t == 0 ? FD::Left : FD::Right);
		for (int32 k = 0; k < T[t]->Reds; ++k)
			FD::Rect(Canvas, t == 0 ? BX + TW - 14 * U - k * 9 * U : BX + 8 * U + k * 9 * U, Y0 + 6 * U, 6 * U, 10 * U, FLinearColor(0.85f, 0.05f, 0.05f));
	}
	FD::Rect(Canvas, SX, Y0, SWd, H, FLinearColor(0.94f, 0.95f, 0.97f, 0.97f));
	for (int32 t = 0; t < 2; ++t)
	{
		const float Since = Now - ScoreAt[t];
		const float HalfX = SX + (t == 0 ? 0 : SWd / 2), HalfW_ = SWd / 2;
		FLinearColor Num(0.03f, 0.04f, 0.08f);
		if (Since < 2.4f && FMath::Fmod(Since, 0.4f) < 0.22f)
		{
			FD::Rect(Canvas, HalfX, Y0, HalfW_, H, T[t]->Def.Shirt);
			Num = FD::InkOn(T[t]->Def.Shirt);
		}
		const float Pop = Since < 0.7f ? 1.f + 0.6f * FMath::Sin(PI * Since / 0.7f) : 1.f;
		const float Px = 32.f * U * Pop;
		FD::Text(Canvas, FString::FromInt(T[t]->Score), HalfX + HalfW_ / 2, Y0 + H / 2 - Px * 0.62f, Px, Num, FD::Centre);
	}
	FD::Rect(Canvas, SX + SWd / 2 - 0.75f * U, Y0 + 12 * U, 1.5f * U, H - 24 * U, FLinearColor(0, 0, 0, 0.25f));

	// added time tab slides out of the end of the bug
	AddedIn = FMath::Clamp(AddedIn + (bAdded ? Dt : -Dt) * 3.f, 0.f, 1.f);
	if (AddedIn > 0)
	{
		const float E = FD::OutBack(AddedIn), TX = AX + TW + Gap - (1 - E) * 62 * U;
		FD::Slant(Canvas, TX, Y0, 62 * U, H, 0, FLinearColor(0.08f, 0.6f, 0.25f, 0.97f * AddedIn));
		FD::Text(Canvas, FString::Printf(TEXT("+%d"), FMath::Max(1, FMath::RoundToInt(Match->Added))), TX + 31 * U, Y0 + 8 * U, 26 * U, FD::WithA(FLinearColor::White, AddedIn), FD::Centre);
	}

	// live possession strip under the bug
	const float PT = T[0]->Possession + T[1]->Possession;
	PossShown = FMath::FInterpTo(PossShown, PT > 0.5f ? T[0]->Possession / PT : 0.5f, Dt, 2.f);
	const float PW = AX + TW - HX, PY = Y0 + H + 3 * U;
	FD::Rect(Canvas, HX, PY, PW * PossShown, 4 * U, Lighter(T[0]->Def.Shirt, 0.1f));
	FD::Rect(Canvas, HX + PW * PossShown, PY, PW * (1 - PossShown), 4 * U, Lighter(T[1]->Def.Shirt, 0.1f));
	FD::Rect(Canvas, HX + PW * PossShown - 1 * U, PY - 1 * U, 2 * U, 6 * U, FLinearColor::White);
}

void AFootieHUD::GoalSting(float U)
{
	if (Match->LowerTime <= 0 || Match->IsReplaying()) return;
	const int32 Team = Match->ScorerTeam();
	const FFootieTeamDef& D = Match->Teams[Team].Def;
	const float In = FD::OutCubic((6.f - Match->LowerTime) / 0.35f), Out = FMath::Clamp(Match->LowerTime * 2.f, 0.f, 1.f);
	FString Scorer = Match->Lower, Rest;
	Match->Lower.Split(TEXT("   "), &Scorer, &Rest);
	const float X = 40 * U, Y = 32 * U + 46 * U + 14 * U, W = 560 * U * In, H = 44 * U;
	FD::Slant(Canvas, X, Y, W, H, 0, FD::WithA(D.Shirt, 0.96f * Out));
	FD::Rect(Canvas, X, Y + H - 4 * U, W, 4 * U, FD::WithA(D.Pattern > 0 ? D.Alt : Lighter(D.Shirt, 0.5f), Out));
	if (In > 0.6f)
	{
		const FLinearColor I = FD::WithA(FD::InkOn(D.Shirt), Out * FMath::Clamp((In - 0.6f) / 0.4f, 0.f, 1.f));
		FD::Crest(Canvas, D.Club, X + 8 * U, Y + 5 * U, 34 * U, I.A);
		const float GW = FD::Text(Canvas, TEXT("GOAL"), X + 52 * U, Y + 8 * U, 26 * U, I);
		FD::Text(Canvas, Scorer.ToUpper(), X + 64 * U + GW, Y + 10 * U, 23 * U, I, FD::Left, false);
	}
}

void AFootieHUD::Banner(float U)
{
	if (Match->Banner != PrevBanner) { PrevBanner = Match->Banner; BannerAt = Now; }
	if (Match->BannerTime <= 0 || Match->State == EFootieState::HalfTime || Match->State == EFootieState::FullTime || Match->IsReplaying()) return;
	const float SW = Canvas->SizeX, SH = Canvas->SizeY, T = Now - BannerAt, Alpha = FMath::Clamp(Match->BannerTime * 2.f, 0.f, 1.f);
	const bool bGoal = Match->Banner.StartsWith(TEXT("GOAL"));
	if (bGoal)
	{
		// the goal: a team-colour band wipes across, GOAL! slams in, stripes race through
		const FFootieTeamDef& D = Match->Teams[Match->ScorerTeam()].Def;
		const float BandH = 190 * U, BY = SH * 0.33f, W = SW * FD::OutCubic(T / 0.3f);
		FD::Rect(Canvas, 0, BY, W, BandH, FD::WithA(D.Shirt, 0.9f * Alpha));
		const FLinearColor Stripe = FD::WithA(D.Pattern > 0 ? D.Alt : Lighter(D.Shirt, 0.35f), 0.55f * Alpha);
		for (int32 i = 0; i < 7; ++i)
		{
			const float SX = FMath::Fmod(T * 900 * U + i * 330 * U, SW + 400 * U) - 200 * U;
			FD::Slant(Canvas, SX, BY, 60 * U, BandH, 70 * U, Stripe);
		}
		FD::Rect(Canvas, 0, BY - 6 * U, W, 6 * U, FD::WithA(FLinearColor::White, Alpha));
		FD::Rect(Canvas, SW - W, BY + BandH, W, 6 * U, FD::WithA(FLinearColor::White, Alpha));
		const float S = FMath::Lerp(2.4f, 1.f, FD::OutBack(T / 0.45f));
		FD::Text(Canvas, TEXT("GOAL!"), SW / 2 + 4 * U, BY + BandH / 2 - 75 * U * S + 4 * U, 150 * U * S, FLinearColor(0, 0, 0, 0.35f * Alpha), FD::Centre);
		FD::Text(Canvas, TEXT("GOAL!"), SW / 2, BY + BandH / 2 - 75 * U * S, 150 * U * S, FD::WithA(FD::InkOn(D.Shirt), Alpha), FD::Centre);
		return;
	}
	// everything else: a slim band wipes in from the left with the text sliding after it
	const FLinearColor Tint = Match->BannerTint;
	const bool bYellow = Match->Banner.Contains(TEXT("YELLOW CARD")), bRed = Match->Banner.Contains(TEXT("RED CARD"));
	const float BH = 92 * U, BY = SH * 0.36f, W = SW * FD::OutCubic(T / 0.3f);
	FD::Rect(Canvas, 0, BY, W, BH, FD::WithA(FLinearColor(Tint.R, Tint.G, Tint.B, 1.f), 0.82f * Alpha));
	FD::Rect(Canvas, 0, BY, W, 4 * U, FD::WithA(Gold, Alpha));
	FD::Rect(Canvas, 0, BY + BH - 4 * U, W * 0.6f, 4 * U, FD::WithA(Gold, 0.6f * Alpha));
	const float Slide = (1 - FD::OutCubic((T - 0.12f) / 0.35f)) * 120 * U;
	const float TA = Alpha * FMath::Clamp((T - 0.1f) / 0.25f, 0.f, 1.f);
	float TX = SW / 2 + Slide;
	if (bYellow || bRed)
	{
		// the card itself, tilted
		const FLinearColor CardC = bRed ? FLinearColor(0.85f, 0.03f, 0.03f) : FLinearColor(1.f, 0.82f, 0.05f);
		const float Tw = FD::Measure(Match->Banner, 50 * U).X;
		FD::Slant(Canvas, TX - Tw / 2 - 80 * U, BY + 14 * U, 42 * U, 62 * U, 10 * U, FD::WithA(CardC, TA));
		TX += 30 * U;
	}
	FD::Text(Canvas, Match->Banner, TX, BY + 18 * U, 50 * U, FD::WithA(FLinearColor::White, TA), FD::Centre, true, 3 * U);
}

void AFootieHUD::StepConfetti(float Dt, float U)
{
	for (int32 i = Confetti.Num() - 1; i >= 0; --i)
	{
		FConfetti& C = Confetti[i];
		C.Life -= Dt; if (C.Life <= 0) { Confetti.RemoveAtSwap(i); continue; }
		C.V.Y += 300.f * U * Dt; C.V *= FMath::Exp(-1.2f * Dt); C.V.X += FMath::Sin(Now * 3.f + C.Rot) * 40.f * U * Dt;
		C.P += C.V * Dt; C.Rot += C.Spin * Dt;
		const float W = 12.f * U * FMath::Abs(FMath::Cos(C.Rot)) + 2.f * U, H = 7.f * U;
		FD::Rect(Canvas, C.P.X - W / 2, C.P.Y - H / 2, W, H, FD::WithA(C.C, FMath::Clamp(C.Life, 0.f, 1.f)));
	}
}

void AFootieHUD::Controls(float CX, float Y, float U, float MaxBottom)
{
	// one line per group, shrunk to fit the screen so nothing runs off the edges or into its neighbour
	const FLinearColor C(0.85f, 0.88f, 0.92f), Pad(0.65f, 0.85f, 1.f);
	const TCHAR* L[] = {
		TEXT("Move WASD / left stick    Sprint Shift / RT    Pass J, Space / A (tap = to feet, hold = driven)    Shoot K (hold) / B"),
		TEXT("Through ball L / Y    Lob or cross I (hold) / X    Chip: hold I, tap K    Finesse E + K / RB + B    Jockey E / LT"),
		TEXT("One-two: hold Q / LB and pass    Call a run: tap Q / LB    Receiving: hold RT for a sharp touch, LT to kill it dead"),
		TEXT("Switch player Q / LB    Defending: J / A tackle (hold = match-up), K / B slide, L / Y call press    Camera C / Back    Pause P, Esc / Start"),
		TEXT("Skills: R drag-back, F body feint, double-tap Shift knock-on, G fake shot (pad: flick right stick back / sideways / forward, L3 fake shot)"),
		TEXT("Xbox / PlayStation pads: A = Cross, B = Circle, X = Square, Y = Triangle, LB / RB = L1 / R1, LT / RT = L2 / R2, Back / Start = Share / Options") };
	float Widest = 1.f;
	for (const TCHAR* S : L) Widest = FMath::Max(Widest, (float)FD::Measure(S, 17.f * 0.95f * U).X);
	// short of room (a tall menu, a small window): tighten the lines and the type together
	const int32 N = UE_ARRAY_COUNT(L);
	const float Fit = MaxBottom > Y ? FMath::Clamp((MaxBottom - Y) / (N * 28.f * U), 0.7f, 1.f) : 1.f;
	const float Sc = 0.95f * U * FMath::Min(Fit, Canvas->ClipX * 0.94f / Widest);
	for (int32 i = 0; i < N; ++i) Text(L[i], CX, Y + i * 28.f * U * Fit, i == N - 1 ? Pad : C, Sc, true);
}

void AFootieHUD::Options(const TArray<FString>& Items, int32 Selected, float CX, float Y)
{
	const float U = Canvas->SizeY / 1080.f, W = 420 * U, H = 50 * U;
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		const bool bSel = i == Selected; const float RY = Y + i * (H + 10 * U);
		const float Grow = bSel ? 8 * U * (0.6f + 0.4f * FMath::Sin(Now * 5.f)) : 0.f;
		FD::Slant(Canvas, CX - W / 2 - Grow, RY, W + 2 * Grow, H, 8 * U, bSel ? FLinearColor(1.f, 0.78f, 0.15f, 0.95f) : Ink);
		Text(Items[i], CX + 4 * U, RY + 12 * U, bSel ? FLinearColor(0.05f, 0.05f, 0.05f) : FLinearColor::White, 1.2f * U, true);
	}
}

void AFootieHUD::Menu()
{
	const float SW = Canvas->SizeX, SH = Canvas->SizeY, U = SH / 1080.f;
	FD::Rect(Canvas, 0, 0, SW, SH, FLinearColor(0.f, 0.01f, 0.03f, 0.45f));
	FD::Text(Canvas, TEXT("FOOTie"), SW / 2, 40 * U, 84 * U, FLinearColor::White, FD::Centre, true, 4 * U);
	const TArray<int32> Rows = Match->MenuRows();
	const bool bSide = Match->MenuMode != EFootieMode::Exhibition;
	const float W = 860 * U, RH = 52 * U, X0 = bSide ? 90 * U : SW / 2 - W / 2; float Y = 160 * U;
	const FFootieTeamDef H = FootieTeams::Get(Match->MenuHome), A = FootieTeams::Get(Match->MenuAway);
	UFootieSave* Car = Match->Career;
	for (int32 i = 0; i < Rows.Num(); ++i)
	{
		const int32 Id = Rows[i]; const bool bSel = i == Match->MenuRow;
		if (Id == AFootieMatch::MR_Go) Y += 14 * U;
		FD::Slant(Canvas, X0, Y, W, RH, 10 * U, bSel ? FLinearColor(1.f, 0.78f, 0.15f, 0.95f) : Ink);
		const FLinearColor TC = bSel ? FLinearColor(0.05f, 0.05f, 0.05f) : FLinearColor::White;
		FString Label;
		switch (Id)
		{
		case AFootieMatch::MR_Mode: Label = TEXT("Mode"); break;
		case AFootieMatch::MR_Home: Label = bSide ? TEXT("Your club") : TEXT("Home"); break;
		case AFootieMatch::MR_Away: Label = TEXT("Away"); break;
		case AFootieMatch::MR_Tactic: Label = TEXT("Tactic"); break;
		case AFootieMatch::MR_Diff: Label = TEXT("Difficulty"); break;
		case AFootieMatch::MR_Len: Label = TEXT("Match length"); break;
		case AFootieMatch::MR_Assist: Label = TEXT("Passing"); break;
		case AFootieMatch::MR_Watch: Label = TEXT("Control"); break;
		case AFootieMatch::MR_Squad: Label = TEXT("Squads"); break;
		case AFootieMatch::MR_Graphics: Label = TEXT("Graphics"); break;
		case AFootieMatch::MR_Reset: Label = Match->MenuMode == EFootieMode::League ? TEXT("Start a new season") : TEXT("Start a new cup"); break;
		case AFootieMatch::MR_Quit: Label = TEXT("Quit"); break;
		default: break;
		}
		if (Id == AFootieMatch::MR_Go)
		{
			FString Go = TEXT("KICK OFF");
			if (Car && Match->MenuMode == EFootieMode::League)
			{
				const int32 F = Car->bLeagueActive ? FootieComp::NextUserFixture(Car) : INDEX_NONE;
				if (F != INDEX_NONE) { const FFootieFixture& Fx = Car->Fixtures[F]; Go = FString::Printf(TEXT("MATCHDAY %d:  %s v %s"), Fx.Round + 1, *FootieTeams::Get(Fx.Home).Short, *FootieTeams::Get(Fx.Away).Short); }
				else Go = TEXT("KICK OFF A NEW SEASON");
			}
			else if (Car && Match->MenuMode == EFootieMode::Cup)
			{
				const int32 O = Car->bCupActive ? FootieComp::CupOpponent(Car) : INDEX_NONE;
				Go = O != INDEX_NONE ? FString::Printf(TEXT("CUP %s:  v %s"), *FootieComp::CupStageName(Car).ToUpper(), *FootieTeams::Get(O).Name.ToUpper()) : FString(TEXT("ENTER A NEW CUP"));
			}
			Text(Go, X0 + W / 2, Y + 12 * U, TC, 1.3f * U, true);
		}
		else if (Id == AFootieMatch::MR_Reset || Id == AFootieMatch::MR_Quit) Text(Label, X0 + W / 2, Y + 13 * U, TC, 1.1f * U, true);
		else
		{
			Text(Label, X0 + 26 * U, Y + 13 * U, TC, 1.05f * U);
			if (Id == AFootieMatch::MR_Home || Id == AFootieMatch::MR_Away)
			{
				const FFootieTeamDef& D = Id == AFootieMatch::MR_Home ? H : A;
				FD::Rect(Canvas, X0 + 210 * U, Y + 12 * U, 8 * U, 28 * U, D.Shirt);
				FD::Crest(Canvas, D.Club, X0 + 224 * U, Y + 6 * U, 40 * U);
			}
			Text(FString::Printf(TEXT("<  %s  >"), *Match->MenuValue(Id)), X0 + 276 * U, Y + 13 * U, TC, 1.05f * U);
		}
		Y += RH + 7 * U;
	}
	Text(TEXT("Up / Down to choose, Left / Right to change, Enter / Space / A to confirm"), X0 + W / 2, Y + 12 * U, FLinearColor(0.8f, 0.85f, 0.9f), 0.95f * U, true);
	MenuBottomY = Y + 40 * U;

	// competition panel on the right: league table or cup bracket
	if (bSide && Car)
	{
		const float PX = X0 + W + 60 * U, PW = SW - PX - 90 * U, PY = 160 * U;
		FD::Rect(Canvas, PX, PY, PW, 600 * U, FLinearColor(0.01f, 0.015f, 0.04f, 0.88f));
		if (Match->MenuMode == EFootieMode::League)
		{
			FD::Text(Canvas, FString::Printf(TEXT("LEAGUE  ·  SEASON %d"), FMath::Max(1, Car->Season)), PX + 24 * U, PY + 16 * U, 22 * U, Gold);
			FD::Text(Canvas, FString::Printf(TEXT("Titles %d"), Car->LeagueTitles), PX + PW - 24 * U, PY + 20 * U, 16 * U, FLinearColor(0.7f, 0.75f, 0.85f), FD::Right, false);
			const float CW[] = { 40, 250, 50, 50, 50, 50, 70, 70 };
			const TCHAR* Hd[] = { TEXT("#"), TEXT("CLUB"), TEXT("P"), TEXT("W"), TEXT("D"), TEXT("L"), TEXT("GD"), TEXT("PTS") };
			float CX = PX + 24 * U;
			for (int32 c = 0; c < 8; ++c) { FD::Text(Canvas, Hd[c], CX, PY + 60 * U, 14 * U, FLinearColor(0.6f, 0.65f, 0.75f), FD::Left, false); CX += CW[c] * U; }
			const TArray<FFootieTableRow> Tb = FootieComp::Table(Car->bLeagueActive ? Car : nullptr);
			for (int32 r = 0; r < Tb.Num(); ++r)
			{
				const FFootieTableRow& R = Tb[r]; const FFootieTeamDef D = FootieTeams::Get(R.Club);
				const float RY = PY + 88 * U + r * 44 * U;
				if (Car->bLeagueActive && R.Club == Car->UserClub) FD::Rect(Canvas, PX + 12 * U, RY - 4 * U, PW - 24 * U, 38 * U, FLinearColor(1.f, 0.78f, 0.15f, 0.18f));
				const FString V[] = { FString::FromInt(r + 1), D.Name, FString::FromInt(R.P), FString::FromInt(R.W), FString::FromInt(R.D), FString::FromInt(R.L),
					FString::Printf(TEXT("%+d"), R.GD()), FString::FromInt(R.Pts()) };
				CX = PX + 24 * U;
				for (int32 c = 0; c < 8; ++c)
				{
					if (c == 1) { FD::Crest(Canvas, D.Club, CX, RY - 2 * U, 30 * U); FD::Text(Canvas, V[c], CX + 38 * U, RY + 4 * U, 17 * U, FLinearColor::White); }
					else FD::Text(Canvas, V[c], CX, RY + 4 * U, 17 * U, c == 7 ? Gold : FLinearColor::White, FD::Left, c != 7 ? false : true);
					CX += CW[c] * U;
				}
			}
			const int32 Next = FootieComp::NextUserFixture(Car);
			FD::Text(Canvas, !Car->bLeagueActive ? FString(TEXT("No season in progress: kick off to start one.")) : Next == INDEX_NONE ? FString(TEXT("Season complete."))
				: FString::Printf(TEXT("Matchday %d of %d"), Car->Fixtures[Next].Round + 1, FootieComp::Rounds(Car)), PX + 24 * U, PY + 560 * U, 16 * U, FLinearColor(0.75f, 0.8f, 0.9f), FD::Left, false);
		}
		else
		{
			FD::Text(Canvas, TEXT("CUP"), PX + 24 * U, PY + 16 * U, 22 * U, Gold);
			FD::Text(Canvas, FString::Printf(TEXT("Cups won %d"), Car->CupsWon), PX + PW - 24 * U, PY + 20 * U, 16 * U, FLinearColor(0.7f, 0.75f, 0.85f), FD::Right, false);
			if (!Car->bCupActive || Car->CupClubs.Num() < 4) FD::Text(Canvas, TEXT("Kick off to enter: four clubs, semi-finals and a final, penalties if level."), PX + 24 * U, PY + 70 * U, 16 * U, FLinearColor::White, FD::Left, false);
			else
			{
				auto Club = [&](int32 C, float X, float Yc, bool bWin)
				{
					const FFootieTeamDef D = FootieTeams::Get(C);
					FD::Rect(Canvas, X, Yc, 230 * U, 40 * U, bWin ? FLinearColor(0.1f, 0.45f, 0.2f, 0.9f) : FLinearColor(0.05f, 0.07f, 0.13f, 0.95f));
					FD::Crest(Canvas, D.Club, X + 6 * U, Yc + 5 * U, 30 * U);
					FD::Text(Canvas, D.Name, X + 44 * U, Yc + 10 * U, 16 * U, C == Car->UserClub ? Gold : FLinearColor::White);
				};
				FD::Text(Canvas, TEXT("SEMI-FINALS"), PX + 24 * U, PY + 64 * U, 14 * U, FLinearColor(0.6f, 0.65f, 0.75f), FD::Left, false);
				for (int32 k = 0; k < 4; ++k) Club(Car->CupClubs[k], PX + 24 * U, PY + 90 * U + k * 48 * U + (k >= 2 ? 30 * U : 0), Car->CupFinalists.Contains(Car->CupClubs[k]));
				FD::Text(Canvas, TEXT("FINAL"), PX + 300 * U, PY + 64 * U, 14 * U, FLinearColor(0.6f, 0.65f, 0.75f), FD::Left, false);
				for (int32 k = 0; k < Car->CupFinalists.Num(); ++k) Club(Car->CupFinalists[k], PX + 300 * U, PY + 140 * U + k * 100 * U, Car->CupWinner == Car->CupFinalists[k]);
				if (Car->CupWinner >= 0) FD::Text(Canvas, FString::Printf(TEXT("WINNERS: %s"), *FootieTeams::Get(Car->CupWinner).Name.ToUpper()), PX + 300 * U, PY + 360 * U, 20 * U, Gold);
				for (int32 k = 0; k < Car->CupLog.Num(); ++k) FD::Text(Canvas, Car->CupLog[k], PX + 24 * U, PY + 420 * U + k * 26 * U, 15 * U, FLinearColor(0.8f, 0.85f, 0.95f), FD::Left, false);
			}
		}
	}
	// the controls go under the menu's own hint line, never on top of it
	if (!bSide && !Match->bShowSquad) Controls(SW / 2, FMath::Max(SH - 6 * 28 * U - 12 * U, MenuBottomY + 10 * U), U, SH - 10 * U);

	// squad sheet
	if (Match->bShowSquad)
	{
		const FFootieTeamDef D = Match->SquadSide == 0 ? H : A;
		const float PW = 1500 * U, PX = SW / 2 - PW / 2, PY = 120 * U;
		FD::Rect(Canvas, 0, 0, SW, SH, FLinearColor(0, 0, 0, 0.55f));
		FD::Rect(Canvas, PX, PY, PW, 840 * U, FLinearColor(0.01f, 0.015f, 0.04f, 0.96f));
		FD::Rect(Canvas, PX, PY, PW, 6 * U, D.Shirt);
		FD::Crest(Canvas, D.Club, PX + 24 * U, PY + 20 * U, 56 * U);
		FD::Text(Canvas, D.Name.ToUpper(), PX + 96 * U, PY + 24 * U, 30 * U, FLinearColor::White);
		FD::Text(Canvas, FString::Printf(TEXT("%s  ·  %s  ·  OVR %d"), *D.Formation, Footie::TacticName(D.Tactic), D.Ovr), PX + 96 * U, PY + 60 * U, 16 * U, Gold, FD::Left, false);
		const TCHAR* Hd[] = { TEXT("NO"), TEXT("NAME"), TEXT("POS"), TEXT("OVR"), TEXT("ROLE"), TEXT("FOOT"), TEXT("PLAYSTYLES") };
		const float CW[] = { 50, 230, 60, 60, 250, 90, 700 };
		float CX = PX + 24 * U;
		for (int32 c = 0; c < 7; ++c) { FD::Text(Canvas, Hd[c], CX, PY + 104 * U, 13 * U, FLinearColor(0.6f, 0.65f, 0.75f), FD::Left, false); CX += CW[c] * U; }
		TArray<FFootiePlayerData> All = D.Players; const int32 NStart = All.Num(); All.Append(D.Bench);
		for (int32 r = 0; r < All.Num(); ++r)
		{
			const FFootiePlayerData& P = All[r];
			const float RY = PY + 128 * U + r * 42 * U + (r >= NStart ? 16 * U : 0);
			if (r == NStart) FD::Text(Canvas, TEXT("BENCH"), PX + 24 * U, RY - 20 * U, 12 * U, FLinearColor(0.6f, 0.65f, 0.75f), FD::Left, false);
			CX = PX + 24 * U;
			FString Styles;
			for (int32 k = 0; k < (int32)EFootieStyle::Count; ++k)
			{
				const float Lv = P.Style((EFootieStyle)k);
				if (Lv > 0) Styles += FString(Footie::StyleName((EFootieStyle)k)) + (Lv > 1.f ? TEXT("+") : TEXT("")) + TEXT("    ");
			}
			const FString V[] = { FString::FromInt(P.Number), P.Name, Footie::PosName(P.Role), FString::FromInt(P.Overall()), Footie::RoleName(P.PlayRole),
				FString::Printf(TEXT("%s %d*"), P.bLeftFooted ? TEXT("L") : TEXT("R"), P.WeakFoot), Styles };
			for (int32 c = 0; c < 7; ++c) { FD::Text(Canvas, V[c], CX, RY, 17 * U, c == 3 ? Gold : c == 6 ? FLinearColor(0.75f, 0.9f, 1.f) : FLinearColor::White, FD::Left, c == 1 || c == 3); CX += CW[c] * U; }
		}
		FD::Text(Canvas, TEXT("Left / Right: other club     Enter / Back: close     (+ marks an elite playstyle)"), SW / 2, PY + 850 * U, 15 * U, FLinearColor(0.8f, 0.85f, 0.9f), FD::Centre, false);
	}
}

void AFootieHUD::Stats(float CX, float Y)
{
	const float U = Canvas->SizeY / 1080.f, T = Now - StateAt;
	const FFootieTeam& H = Match->Teams[0]; const FFootieTeam& A = Match->Teams[1];
	const float PT = FMath::Max(0.01f, H.Possession + A.Possession);
	struct FRow { const TCHAR* L; FString HV, AV; float HN, AN; };
	const FRow Rows[] = {
		{ TEXT("Possession"), FString::Printf(TEXT("%d%%"), FMath::RoundToInt(H.Possession / PT * 100)), FString::Printf(TEXT("%d%%"), FMath::RoundToInt(A.Possession / PT * 100)), H.Possession, A.Possession },
		{ TEXT("Shots"), FString::FromInt(H.Shots), FString::FromInt(A.Shots), (float)H.Shots, (float)A.Shots },
		{ TEXT("On target"), FString::FromInt(H.OnTarget), FString::FromInt(A.OnTarget), (float)H.OnTarget, (float)A.OnTarget },
		{ TEXT("Passes completed"), FString::Printf(TEXT("%d/%d"), H.PassesOk, H.Passes), FString::Printf(TEXT("%d/%d"), A.PassesOk, A.Passes), (float)H.PassesOk, (float)A.PassesOk },
		{ TEXT("Corners"), FString::FromInt(H.Corners), FString::FromInt(A.Corners), (float)H.Corners, (float)A.Corners },
		{ TEXT("Fouls"), FString::FromInt(H.Fouls), FString::FromInt(A.Fouls), (float)H.Fouls, (float)A.Fouls },
		{ TEXT("Offsides"), FString::FromInt(H.Offsides), FString::FromInt(A.Offsides), (float)H.Offsides, (float)A.Offsides },
		{ TEXT("Yellow / red cards"), FString::Printf(TEXT("%d / %d"), H.Yellows, H.Reds), FString::Printf(TEXT("%d / %d"), A.Yellows, A.Reds), (float)(H.Yellows + 2 * H.Reds), (float)(A.Yellows + 2 * A.Reds) } };
	const int32 N = UE_ARRAY_COUNT(Rows);
	const float W = 680 * U, RowH = 40 * U, Open = FD::OutCubic(T / 0.4f);
	const float PH = RowH * (N + 2.8f) * Open;
	FD::Rect(Canvas, CX - W / 2, Y, W, PH, FLinearColor(0.012f, 0.018f, 0.04f, 0.92f));
	FD::Rect(Canvas, CX - W / 2, Y, W / 2, 5 * U, H.Def.Shirt); FD::Rect(Canvas, CX, Y, W / 2, 5 * U, A.Def.Shirt);
	FD::Text(Canvas, Match->State == EFootieState::HalfTime ? TEXT("HALF TIME") : TEXT("FULL TIME"), CX, Y - 66 * U, 40 * U, FLinearColor::White, FD::Centre, true, 3 * U);
	if (Open < 0.95f) return;
	FD::Crest(Canvas, H.Def.Club, CX - W / 2 + 18 * U, Y + 14 * U, 44 * U);
	FD::Crest(Canvas, A.Def.Club, CX + W / 2 - 62 * U, Y + 14 * U, 44 * U);
	FD::Text(Canvas, H.Def.Name.ToUpper(), CX - 70 * U, Y + 24 * U, 19 * U, FLinearColor::White, FD::Right);
	FD::Text(Canvas, A.Def.Name.ToUpper(), CX + 70 * U, Y + 24 * U, 19 * U, FLinearColor::White, FD::Left);
	FD::Rect(Canvas, CX - 52 * U, Y + 14 * U, 104 * U, 40 * U, FLinearColor(0.94f, 0.95f, 0.97f));
	FD::Text(Canvas, FString::Printf(TEXT("%d - %d"), H.Score, A.Score), CX, Y + 17 * U, 30 * U, FLinearColor(0.03f, 0.04f, 0.08f), FD::Centre);
	for (int32 i = 0; i < N; ++i)
	{
		const float Ri = FMath::Clamp((T - 0.35f - i * 0.07f) / 0.3f, 0.f, 1.f);
		if (Ri <= 0) continue;
		const float RY = Y + RowH * (i + 1.75f), E = FD::OutCubic(Ri);
		const float Sum = Rows[i].HN + Rows[i].AN, HS = Sum > 0 ? Rows[i].HN / Sum : 0.5f;
		const float BarW = 250 * U * E;
		FD::Rect(Canvas, CX - BarW * HS, RY + 25 * U, BarW * HS, 4 * U, H.Def.Shirt);
		FD::Rect(Canvas, CX, RY + 25 * U, BarW * (1 - HS), 4 * U, A.Def.Shirt);
		const FLinearColor Wt = FD::WithA(FLinearColor::White, Ri);
		FD::Text(Canvas, Rows[i].HV, CX - W / 2 + 30 * U, RY + 4 * U, 19 * U, Wt);
		FD::Text(Canvas, Rows[i].L, CX, RY + 4 * U, 16 * U, FD::WithA(FLinearColor(0.7f, 0.75f, 0.82f), Ri), FD::Centre, false);
		FD::Text(Canvas, Rows[i].AV, CX + W / 2 - 30 * U, RY + 4 * U, 19 * U, Wt, FD::Right);
	}
	if (Match->State == EFootieState::FullTime)
	{
		if (!Match->Potm.IsEmpty()) FD::Text(Canvas, Match->Potm, CX, Y + RowH * (N + 2.9f), 18 * U, Gold, FD::Centre, true, 2 * U);
		if (Match->ShootWinner >= 0) FD::Text(Canvas, FString::Printf(TEXT("%s win on penalties"), *Match->Teams[Match->ShootWinner].Def.Name), CX, Y - 22 * U, 18 * U, FLinearColor::White, FD::Centre, false);
		if (!Match->CompResult.IsEmpty()) FD::Text(Canvas, Match->CompResult, CX, Y + RowH * (N + 3.7f), 20 * U, FLinearColor(0.5f, 0.95f, 0.6f), FD::Centre, true, 2 * U);
	}
	const FString HSc = FString::Join(H.Scorers, TEXT(", ")), ASc = FString::Join(A.Scorers, TEXT(", "));
	if (!HSc.IsEmpty() || !ASc.IsEmpty())
		FD::Text(Canvas, FString::Printf(TEXT("%s %s     %s %s"), *H.Def.Short, HSc.IsEmpty() ? TEXT("-") : *HSc, *A.Def.Short, ASc.IsEmpty() ? TEXT("-") : *ASc),
			CX, Y + RowH * (N + 1.85f), 15 * U, Gold, FD::Centre, false);
}
