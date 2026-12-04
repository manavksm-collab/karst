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
		Options(Match->PanelOptions(), Match->PanelRow, SW / 2, SH * 0.25f + 38 * U * 12.2f);
	}

	if (AFootiePlayerController* PC = Cast<AFootiePlayerController>(PlayerOwner))
		if (PC->bPaused)
		{
			FD::Rect(Canvas, 0, 0, SW, SH, FLinearColor(0, 0, 0, 0.6f));
			FD::Text(Canvas, TEXT("PAUSED"), SW / 2, SH * 0.2f, 54 * U, FLinearColor::White, FD::Centre, true, 3 * U);
			Options({ TEXT("Resume"), TEXT("Restart match"), TEXT("Quit to menu") }, PC->PauseRow, SW / 2, SH * 0.33f);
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

void AFootieHUD::Controls(float CX, float Y, float U)
{
	const FLinearColor C(0.85f, 0.88f, 0.92f);
	Text(TEXT("Move WASD / left stick    Sprint Shift / RT    Pass J, Space / A (tap = to feet, hold = driven)    Shoot K (hold) / B"), CX, Y, C, 0.95f * U, true);
	Text(TEXT("Through ball L / Y    Lob or cross I (hold) / X    Chip: hold I, tap K    Finesse E + K / RB + B    Jockey E / LT"), CX, Y + 32 * U, C, 0.95f * U, true);
	Text(TEXT("Switch player Q / LB    Defending: J / A stand tackle, K / B slide tackle, L / Y call press    Camera C / Back    Pause P, Esc / Start"), CX, Y + 64 * U, C, 0.95f * U, true);
	Text(TEXT("Skills: R drag-back, F body feint, double-tap Shift knock-on, G fake shot (pad: flick right stick back / sideways / forward, L3 fake shot)"), CX, Y + 96 * U, C, 0.95f * U, true);
	Text(TEXT("Xbox / PlayStation pads: A = Cross, B = Circle, X = Square, Y = Triangle, LB / RB = L1 / R1, LT / RT = L2 / R2, Back / Start = Share / Options"), CX, Y + 128 * U, FLinearColor(0.65f, 0.85f, 1.f), 0.95f * U, true);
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
	FD::Text(Canvas, TEXT("FOOTie"), SW / 2, 50 * U, 84 * U, FLinearColor::White, FD::Centre, true, 4 * U);
	FD::Text(Canvas, TEXT("MATCH SETUP"), SW / 2, 160 * U, 22 * U, Gold, FD::Centre);
	const FFootieTeamDef H = FootieTeams::Get(Match->MenuHome); FFootieTeamDef A = FootieTeams::Get(Match->MenuAway);
	FootieTeams::ResolveKitClash(H, A);
	struct FRow { FString L, V; FLinearColor C; bool bValue; int32 Club; };
	const TArray<FRow> Rows = {
		{ TEXT("Home"), FString::Printf(TEXT("%s   (%s, OVR %d)"), *H.Name, *H.Formation, H.Ovr), H.Shirt, true, H.Club },
		{ TEXT("Away"), FString::Printf(TEXT("%s   (%s, OVR %d)"), *A.Name, *A.Formation, A.Ovr), A.Shirt, true, A.Club },
		{ TEXT("Difficulty"), AFootieMatch::DiffName(Match->MenuDiff), FLinearColor::Transparent, true, -1 },
		{ TEXT("Match length"), FString::Printf(TEXT("%d min"), AFootieMatch::LenMinutes(Match->MenuLen)), FLinearColor::Transparent, true, -1 },
		{ TEXT("Mode"), Match->bMenuWatch ? TEXT("Watch: CPU vs CPU") : TEXT("Play: you are the home team"), FLinearColor::Transparent, true, -1 },
		{ TEXT("KICK OFF"), TEXT(""), FLinearColor::Transparent, false, -1 },
		{ TEXT("Quit"), TEXT(""), FLinearColor::Transparent, false, -1 } };
	const float W = 900 * U, RH = 58 * U, X0 = SW / 2 - W / 2; float Y = 230 * U;
	for (int32 i = 0; i < Rows.Num(); ++i)
	{
		const bool bSel = i == Match->MenuRow; const FRow& R = Rows[i];
		if (i == 5) Y += 18 * U;
		FD::Slant(Canvas, X0, Y, W, RH, 10 * U, bSel ? FLinearColor(1.f, 0.78f, 0.15f, 0.95f) : Ink);
		const FLinearColor TC = bSel ? FLinearColor(0.05f, 0.05f, 0.05f) : FLinearColor::White;
		if (R.bValue)
		{
			Text(R.L, X0 + 28 * U, Y + 15 * U, TC, 1.15f * U);
			if (R.C.A > 0) FD::Rect(Canvas, X0 + 240 * U, Y + 14 * U, 8 * U, 30 * U, R.C);
			if (R.Club >= 0) FD::Crest(Canvas, R.Club, X0 + 254 * U, Y + 8 * U, 42 * U);
			Text(FString::Printf(TEXT("<  %s  >"), *R.V), X0 + 304 * U, Y + 15 * U, TC, 1.15f * U);
		}
		else Text(R.L, SW / 2, Y + 13 * U, TC, 1.35f * U, true);
		Y += RH + 8 * U;
	}
	Text(TEXT("Up / Down to choose, Left / Right to change, Enter / Space / A to confirm"), SW / 2, Y + 20 * U, FLinearColor(0.8f, 0.85f, 0.9f), 1.f * U, true);
	Controls(SW / 2, SH - 190 * U, U);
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
	const FString HSc = FString::Join(H.Scorers, TEXT(", ")), ASc = FString::Join(A.Scorers, TEXT(", "));
	if (!HSc.IsEmpty() || !ASc.IsEmpty())
		FD::Text(Canvas, FString::Printf(TEXT("%s %s     %s %s"), *H.Def.Short, HSc.IsEmpty() ? TEXT("-") : *HSc, *A.Def.Short, ASc.IsEmpty() ? TEXT("-") : *ASc),
			CX, Y + RowH * (N + 1.85f), 15 * U, Gold, FD::Centre, false);
}
