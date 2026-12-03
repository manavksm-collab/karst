#include "FootieHUD.h"
#include "FootieMatch.h"
#include "FootieBall.h"
#include "FootiePlayer.h"
#include "FootiePlayerController.h"
#include "EngineUtils.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"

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
	const FFootieTeam& H = Match->Teams[0]; const FFootieTeam& A = Match->Teams[1];

	// scorebug
	const float BX = 40 * U, BY = 34 * U, BW = 420 * U, BH = 46 * U;
	DrawRect(FLinearColor(0.02f, 0.03f, 0.06f, 0.85f), BX, BY, BW, BH);
	DrawRect(H.Def.Shirt, BX, BY, 8 * U, BH);
	DrawRect(A.Def.Shirt, BX + BW - 8 * U, BY, 8 * U, BH);
	Text(H.Def.Short, BX + 22 * U, BY + 10 * U, FLinearColor::White, 1.3f * U);
	Text(FString::Printf(TEXT("%d - %d"), H.Score, A.Score), BX + 160 * U, BY + 10 * U, FLinearColor::White, 1.3f * U, true);
	Text(A.Def.Short, BX + 230 * U, BY + 10 * U, FLinearColor::White, 1.3f * U);
	const int32 Min = FMath::FloorToInt(Match->Clock), Sec = FMath::FloorToInt(FMath::Fmod(Match->Clock, 1.f) * 60);
	const float Reg = Match->Half == 1 ? 45.f : 90.f;
	FString Clock = Match->Clock > Reg ? FString::Printf(TEXT("%d+%d'"), (int32)Reg, FMath::Max(1, Min - (int32)Reg + 1)) : FString::Printf(TEXT("%02d:%02d"), Min, Sec);
	Text(Clock, BX + 320 * U, BY + 10 * U, FLinearColor(1, 0.85f, 0.3f), 1.3f * U);

	// banner
	if (Match->BannerTime > 0)
	{
		const float Alpha = FMath::Clamp(Match->BannerTime * 2, 0.f, 1.f);
		DrawRect(FLinearColor(0.02f, 0.03f, 0.06f, 0.7f * Alpha), 0, SH * 0.36f, SW, 110 * U);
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

	if (Match->State == EFootieState::HalfTime || Match->State == EFootieState::FullTime) Stats(SW / 2, SH * 0.48f);

	if (AFootiePlayerController* PC = Cast<AFootiePlayerController>(PlayerOwner))
		if (PC->bPaused)
		{
			DrawRect(FLinearColor(0, 0, 0, 0.55f), 0, 0, SW, SH);
			Text(TEXT("PAUSED"), SW / 2, SH * 0.3f, FLinearColor::White, 3 * U, true);
			Text(TEXT("Move WASD/stick  Sprint Shift/RT  Pass J/A  Shoot K/B (hold)  Through L/Y  Lob I/X (hold)"), SW / 2, SH * 0.42f, FLinearColor::White, 1.f * U, true);
			Text(TEXT("Finesse E/RB  Jockey E/LT  Switch Q/LB  Camera C/Back  Pause Esc/Start"), SW / 2, SH * 0.46f, FLinearColor::White, 1.f * U, true);
		}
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
		{ TEXT("Offsides"), FString::FromInt(H.Offsides), FString::FromInt(A.Offsides) } };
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
	if (!HS.IsEmpty() || !AS.IsEmpty()) Text(HS + TEXT("   |   ") + AS, CX, Y + RowH * (N + 1.6f), FLinearColor(1, 0.85f, 0.3f), 0.85f * U, true);
}
