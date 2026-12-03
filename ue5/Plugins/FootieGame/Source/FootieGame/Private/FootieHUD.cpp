#include "FootieHUD.h"
#include "FootieMatch.h"
#include "FootieBall.h"
#include "FootiePlayer.h"
#include "FootiePlayerController.h"
#include "EngineUtils.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "FootieTeams.h"

using namespace Footie;

void AFootieHUD::Text(const FString& S, float X, float Y, const FLinearColor& C, float Scale, bool bCenter)
{
	UFont* F = GEngine->GetMediumFont();
	if (bCenter) { float W, H; GetTextSize(S, W, H, F, Scale); X -= W / 2; }
	DrawText(S, FLinearColor(0, 0, 0, 0.7f), X + 2, Y + 2, F, Scale);
	DrawText(S, C, X, Y, F, Scale);
}

void AFootieHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Match) for (TActorIterator<AFootieMatch> It(GetWorld()); It; ++It) { Match = *It; break; }
	if (!Match || !Canvas || !Match->Ball) return;
	const float SW = Canvas->SizeX, SH = Canvas->SizeY, U = SH / 1080.f;
	if (Match->State == EFootieState::Menu) { Menu(); return; }
	const FFootieTeam& H = Match->Teams[0]; const FFootieTeam& A = Match->Teams[1];

	// scorebug
	const float BX = 40 * U, BY = 34 * U, BW = 420 * U, BH = 46 * U;
	DrawRect(FLinearColor(0.02f, 0.03f, 0.06f, 0.85f), BX, BY, BW, BH);
	DrawRect(H.Def.Shirt, BX, BY, 8 * U, BH);
	DrawRect(A.Def.Shirt, BX + BW - 8 * U, BY, 8 * U, BH);
	Text(H.Def.Short, BX + 22 * U, BY + 10 * U, FLinearColor::White, 1.3f * U);
	Text(FString::Printf(TEXT("%d - %d"), H.Score, A.Score), BX + 160 * U, BY + 10 * U, FLinearColor::White, 1.3f * U, true);
	Text(A.Def.Short, BX + 230 * U, BY + 10 * U, FLinearColor::White, 1.3f * U);
	// red cards
	for (int32 k = 0; k < H.Reds; ++k) DrawRect(FLinearColor(0.85f, 0.05f, 0.05f), BX + 80 * U + k * 9 * U, BY + 8 * U, 6 * U, 10 * U);
	for (int32 k = 0; k < A.Reds; ++k) DrawRect(FLinearColor(0.85f, 0.05f, 0.05f), BX + 290 * U - k * 9 * U, BY + 8 * U, 6 * U, 10 * U);
	const int32 Min = FMath::FloorToInt(Match->Clock), Sec = FMath::FloorToInt(FMath::Fmod(Match->Clock, 1.f) * 60);
	const float Reg = Match->Half == 1 ? 45.f : 90.f;
	FString Clock = Match->Clock > Reg ? FString::Printf(TEXT("%d+%d'"), (int32)Reg, FMath::Max(1, Min - (int32)Reg + 1)) : FString::Printf(TEXT("%02d:%02d"), Min, Sec);
	Text(Clock, BX + 320 * U, BY + 10 * U, FLinearColor(1, 0.85f, 0.3f), 1.3f * U);

	// banner
	if (Match->BannerTime > 0 && Match->State != EFootieState::HalfTime && Match->State != EFootieState::FullTime && !Match->IsReplaying())
	{
		const float Alpha = FMath::Clamp(Match->BannerTime * 2, 0.f, 1.f);
		FLinearColor Tint = Match->BannerTint; Tint.A = 0.78f * Alpha;
		DrawRect(Tint, 0, SH * 0.36f, SW, 110 * U);
		Text(Match->Banner, SW / 2, SH * 0.36f + 22 * U, FLinearColor(1, 1, 1, Alpha), 3.2f * U, true);
	}

	// controlled player marker + name + power bar
	if (AFootiePlayer* C = Match->Controlled)
	{
		const FVector Head = C->GetActorLocation() + FVector(0, 0, 120);
		const FVector P = Project(Head);
		if (P.Z > 0)
		{
			Text(FString::Printf(TEXT("%d %s"), C->Data.Number, *C->Data.Name), P.X, P.Y - 34 * U, FLinearColor(1, 0.85f, 0.2f), 0.9f * U, true);
			if (Match->Charging > 0)
			{
				DrawRect(FLinearColor(0, 0, 0, 0.7f), P.X - 40 * U, P.Y - 8 * U, 80 * U, 9 * U);
				DrawRect(FLinearColor::LerpUsingHSV(FLinearColor(0.2f, 0.9f, 0.2f), FLinearColor(1, 0.15f, 0.1f), Match->Charging), P.X - 39 * U, P.Y - 7 * U, 78 * U * Match->Charging, 7 * U);
			}
		}
		DrawRect(FLinearColor(0.02f, 0.03f, 0.06f, 0.75f), 40 * U, SH - 84 * U, 360 * U, 46 * U);
		Text(FString::Printf(TEXT("%d  %s"), C->Data.Number, *C->Data.Name), 54 * U, SH - 76 * U, FLinearColor::White, 1.1f * U);
		DrawRect(FLinearColor(0.2f, 0.2f, 0.2f), 260 * U, SH - 66 * U, 120 * U, 8 * U);
		DrawRect(FLinearColor(0.3f, 0.8f, 1.f), 260 * U, SH - 66 * U, 120 * U * C->Stamina, 8 * U);
	}

	// radar (bottom centre)
	const float RW = 300 * U, RH = RW * (2 * HalfW) / (2 * HalfL), RX = SW / 2 - RW / 2, RY = SH - RH - 30 * U;
	DrawRect(FLinearColor(0.05f, 0.2f, 0.07f, 0.6f), RX, RY, RW, RH);
	DrawRect(FLinearColor(1, 1, 1, 0.3f), RX + RW / 2 - 1, RY, 2, RH);
	auto Dot = [&](float X, float Y, const FLinearColor& Col, float S)
	{
		const float PX = RX + (X + HalfL) / (2 * HalfL) * RW, PY = RY + (HalfW - Y) / (2 * HalfW) * RH; // +Y drawn up
		DrawRect(Col, PX - S / 2, PY - S / 2, S, S);
	};
	for (int32 t = 0; t < 2; ++t)
		for (AFootiePlayer* P : Match->Teams[t].Players)
			if (P) Dot(P->Pos.X, P->Pos.Y, P == Match->Controlled ? FLinearColor(1, 0.85f, 0.1f) : Match->Teams[t].Def.Shirt, (P == Match->Controlled ? 9 : 7) * U);
	Dot(Match->Ball->Pos.X, Match->Ball->Pos.Y, FLinearColor::White, 6 * U);

	// skill move caption over the player
	if (Match->SkillTextTime > 0 && Match->SkillBy && !Match->IsReplaying())
	{
		const FVector P = Project(Match->SkillBy->GetActorLocation() + FVector(0, 0, 150));
		if (P.Z > 0) Text(Match->SkillText, P.X, P.Y - 60 * U, FLinearColor(0.45f, 0.95f, 1.f, FMath::Clamp(Match->SkillTextTime * 2.f, 0.f, 1.f)), 1.0f * U, true);
	}

	// goal scorer lower third
	if (Match->LowerTime > 0 && !Match->IsReplaying())
	{
		const float Fade = FMath::Clamp(Match->LowerTime * 2, 0.f, 1.f), LW = 760 * U, LX = SW / 2 - LW / 2, LY = SH * 0.7f;
		DrawRect(FLinearColor(0.02f, 0.03f, 0.06f, 0.85f * Fade), LX, LY, LW, 54 * U);
		DrawRect(FLinearColor(1, 0.8f, 0.2f, Fade), LX, LY, 8 * U, 54 * U);
		Text(Match->Lower, SW / 2, LY + 12 * U, FLinearColor(1, 1, 1, Fade), 1.35f * U, true);
	}

	// replay badge
	if (Match->IsReplaying())
	{
		DrawRect(FLinearColor(0.75f, 0.05f, 0.08f, 0.9f), SW - 300 * U, 34 * U, 260 * U, 46 * U);
		Text(TEXT("REPLAY"), SW - 170 * U, 42 * U, FLinearColor::White, 1.5f * U, true);
		Text(TEXT("Space / A to skip"), SW - 170 * U, 88 * U, FLinearColor(1, 1, 1, 0.8f), 0.85f * U, true);
	}

	if (Match->State == EFootieState::HalfTime || Match->State == EFootieState::FullTime)
	{
		Stats(SW / 2, SH * 0.27f);
		Options(Match->PanelOptions(), Match->PanelRow, SW / 2, SH * 0.27f + 38 * U * 11.4f);
	}

	if (AFootiePlayerController* PC = Cast<AFootiePlayerController>(PlayerOwner))
		if (PC->bPaused)
		{
			DrawRect(FLinearColor(0, 0, 0, 0.6f), 0, 0, SW, SH);
			Text(TEXT("PAUSED"), SW / 2, SH * 0.2f, FLinearColor::White, 3 * U, true);
			Options({ TEXT("Resume"), TEXT("Restart match"), TEXT("Quit to menu") }, PC->PauseRow, SW / 2, SH * 0.33f);
			Controls(SW / 2, SH * 0.6f, U);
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
		DrawRect(bSel ? FLinearColor(1.f, 0.78f, 0.15f, 0.95f) : FLinearColor(0.02f, 0.03f, 0.06f, 0.85f), CX - W / 2, RY, W, H);
		Text(Items[i], CX, RY + 12 * U, bSel ? FLinearColor(0.05f, 0.05f, 0.05f) : FLinearColor::White, 1.2f * U, true);
	}
}

void AFootieHUD::Menu()
{
	const float SW = Canvas->SizeX, SH = Canvas->SizeY, U = SH / 1080.f;
	DrawRect(FLinearColor(0.f, 0.01f, 0.03f, 0.45f), 0, 0, SW, SH);
	Text(TEXT("FOOTie"), SW / 2, 70 * U, FLinearColor::White, 4.f * U, true);
	Text(TEXT("Match setup"), SW / 2, 160 * U, FLinearColor(1, 0.85f, 0.3f), 1.3f * U, true);
	const FFootieTeamDef H = FootieTeams::Get(Match->MenuHome); FFootieTeamDef A = FootieTeams::Get(Match->MenuAway);
	FootieTeams::ResolveKitClash(H, A);
	struct FRow { FString L, V; FLinearColor C; bool bValue; };
	const TArray<FRow> Rows = {
		{ TEXT("Home"), FString::Printf(TEXT("%s   (%s, OVR %d)"), *H.Name, *H.Formation, H.Ovr), H.Shirt, true },
		{ TEXT("Away"), FString::Printf(TEXT("%s   (%s, OVR %d)"), *A.Name, *A.Formation, A.Ovr), A.Shirt, true },
		{ TEXT("Difficulty"), AFootieMatch::DiffName(Match->MenuDiff), FLinearColor::Transparent, true },
		{ TEXT("Match length"), FString::Printf(TEXT("%d min"), AFootieMatch::LenMinutes(Match->MenuLen)), FLinearColor::Transparent, true },
		{ TEXT("Mode"), Match->bMenuWatch ? TEXT("Watch: CPU vs CPU") : TEXT("Play: you are the home team"), FLinearColor::Transparent, true },
		{ TEXT("KICK OFF"), TEXT(""), FLinearColor::Transparent, false },
		{ TEXT("Quit"), TEXT(""), FLinearColor::Transparent, false } };
	const float W = 900 * U, RH = 58 * U, X0 = SW / 2 - W / 2; float Y = 230 * U;
	for (int32 i = 0; i < Rows.Num(); ++i)
	{
		const bool bSel = i == Match->MenuRow; const FRow& R = Rows[i];
		if (i == 5) Y += 18 * U;
		DrawRect(bSel ? FLinearColor(1.f, 0.78f, 0.15f, 0.95f) : FLinearColor(0.02f, 0.03f, 0.06f, 0.85f), X0, Y, W, RH);
		const FLinearColor TC = bSel ? FLinearColor(0.05f, 0.05f, 0.05f) : FLinearColor::White;
		if (R.bValue)
		{
			Text(R.L, X0 + 28 * U, Y + 15 * U, TC, 1.15f * U);
			if (R.C.A > 0) DrawRect(R.C, X0 + 250 * U, Y + 14 * U, 30 * U, 30 * U);
			Text(FString::Printf(TEXT("<  %s  >"), *R.V), X0 + 300 * U, Y + 15 * U, TC, 1.15f * U);
		}
		else Text(R.L, SW / 2, Y + 13 * U, TC, 1.35f * U, true);
		Y += RH + 8 * U;
	}
	Text(TEXT("Up / Down to choose, Left / Right to change, Enter / Space / A to confirm"), SW / 2, Y + 20 * U, FLinearColor(0.8f, 0.85f, 0.9f), 1.f * U, true);
	Controls(SW / 2, SH - 190 * U, U);
}

void AFootieHUD::Stats(float CX, float Y)
{
	const float U = Canvas->SizeY / 1080.f;
	const FFootieTeam& H = Match->Teams[0]; const FFootieTeam& A = Match->Teams[1];
	const float PT = FMath::Max(0.01f, H.Possession + A.Possession);
	struct FRow { const TCHAR* L; FString HV, AV; };
	const FRow Rows[] = {
		{ TEXT("Possession"), FString::Printf(TEXT("%d%%"), FMath::RoundToInt(H.Possession / PT * 100)), FString::Printf(TEXT("%d%%"), FMath::RoundToInt(A.Possession / PT * 100)) },
		{ TEXT("Shots"), FString::FromInt(H.Shots), FString::FromInt(A.Shots) },
		{ TEXT("On target"), FString::FromInt(H.OnTarget), FString::FromInt(A.OnTarget) },
		{ TEXT("Passes completed"), FString::Printf(TEXT("%d/%d"), H.PassesOk, H.Passes), FString::Printf(TEXT("%d/%d"), A.PassesOk, A.Passes) },
		{ TEXT("Corners"), FString::FromInt(H.Corners), FString::FromInt(A.Corners) },
		{ TEXT("Fouls"), FString::FromInt(H.Fouls), FString::FromInt(A.Fouls) },
		{ TEXT("Offsides"), FString::FromInt(H.Offsides), FString::FromInt(A.Offsides) },
		{ TEXT("Yellow / red cards"), FString::Printf(TEXT("%d / %d"), H.Yellows, H.Reds), FString::Printf(TEXT("%d / %d"), A.Yellows, A.Reds) } };
	const float W = 620 * U, RowH = 38 * U, N = UE_ARRAY_COUNT(Rows);
	DrawRect(FLinearColor(0.02f, 0.03f, 0.06f, 0.88f), CX - W / 2, Y, W, RowH * (N + 2.6f));
	Text(FString::Printf(TEXT("%s  %d - %d  %s"), *H.Def.Name, H.Score, A.Score, *A.Def.Name), CX, Y + 12 * U, FLinearColor::White, 1.3f * U, true);
	for (int32 i = 0; i < N; ++i)
	{
		const float RY = Y + RowH * (i + 1.5f);
		Text(Rows[i].HV, CX - W / 2 + 30 * U, RY, FLinearColor::White, 1.f * U);
		Text(Rows[i].L, CX, RY, FLinearColor(0.7f, 0.75f, 0.8f), 1.f * U, true);
		Text(Rows[i].AV, CX + W / 2 - 90 * U, RY, FLinearColor::White, 1.f * U);
	}
	const FString HS = FString::Join(H.Scorers, TEXT(", ")), AS = FString::Join(A.Scorers, TEXT(", "));
	if (!HS.IsEmpty() || !AS.IsEmpty())
		Text(FString::Printf(TEXT("%s %s     %s %s"), *H.Def.Short, HS.IsEmpty() ? TEXT("-") : *HS, *A.Def.Short, AS.IsEmpty() ? TEXT("-") : *AS), CX, Y + RowH * (N + 1.6f), FLinearColor(1, 0.85f, 0.3f), 0.85f * U, true);
	// title of the panel
	Text(Match->State == EFootieState::HalfTime ? TEXT("HALF TIME") : TEXT("FULL TIME"), CX, Y - 56 * U, FLinearColor::White, 2.2f * U, true);
}
