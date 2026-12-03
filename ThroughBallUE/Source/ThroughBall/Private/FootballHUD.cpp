#include "FootballHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "EngineUtils.h"
#include "FootballMatch.h"

namespace
{
const FLinearColor Ink(FColor(238, 242, 248));
const FLinearColor Muted(FColor(154, 168, 186));
const FLinearColor Gold(FColor(244, 197, 66));
const FLinearColor Coral(FColor(255, 107, 74));
const FLinearColor Sky(FColor(127, 211, 255));
const FLinearColor Mint(FColor(127, 211, 138));
const FLinearColor Night(FColor(6, 11, 18));
FString Upper(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())).ToUpper(); }
} // namespace

// ---------------------------------------------------------------- primitives
void AFootballHUD::Slab(float X, float Y, float W, float H, float A) { Box(X, Y, W, H, FLinearColor(Night.R, Night.G, Night.B, A)); }
void AFootballHUD::Box(float X, float Y, float W, float H, const FLinearColor& C) { DrawRect(C, X, Y, W, H); }

float AFootballHUD::TextW(const FString& T, float Size)
{
	float W = 0, H = 0;
	GetTextSize(T, W, H, Font, Size * S / 24.f);
	return W;
}

void AFootballHUD::Text(const FString& T, float X, float Y, float Size, const FLinearColor& C, int Align)
{
	float W = 0, H = 0;
	const float Scale = Size * S / 24.f; // the engine's large font is about 24 px tall
	GetTextSize(T, W, H, Font, Scale);
	const float Left = Align < 0 ? X : Align == 0 ? X - W / 2 : X - W;
	DrawText(T, C, Left, Y - H / 2, Font, Scale);
}

// ---------------------------------------------------------------- frame
void AFootballHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Match.IsValid())
		for (TActorIterator<AFootballMatch> It(GetWorld()); It; ++It) { Match = *It; break; }
	if (!Match.IsValid() || !Match->HasSim() || !Canvas) return;
	Font = GEngine->GetLargeFont();
	S = FMath::Max(.75f, Canvas->ClipY / 720.f);
	const TB::Sim& Sim = Match->GetSim();

	if (Match->IsInMenu()) { DrawMenu(); return; }
	DrawScoreBug();
	DrawToasts();
	if (Sim.state == TB::State::Intro)
	{
		const float A = FMath::Min3(1.f, Sim.stateT * 2.f, (4.2f - Sim.stateT) * 2.f);
		if (A > 0) DrawCentreCard(TEXT("FLOODLIT LEAGUE · MATCHDAY"), TEXT("HARBOR FC  v  RIDGE ATHLETIC"), TEXT("PRESS PASS TO SKIP"));
		return;
	}
	DrawRadar();
	DrawBanner();
	if (Sim.state == TB::State::HalfTime) DrawStats(TEXT("Half time"), TEXT("ENTER / A  ·  SECOND HALF"));
	else if (Sim.state == TB::State::FullTime)
	{
		const int A = Sim.teams[0].score, B = Sim.teams[1].score;
		DrawStats(A > B ? TEXT("Full time · Harbor FC win") : A < B ? TEXT("Full time · Ridge Athletic win") : TEXT("Full time · Draw"), TEXT("ENTER / A  ·  BACK TO MENU"));
	}
	else if (Sim.state == TB::State::Play) DrawControlled();
	if (Match->IsPaused()) DrawCentreCard(TEXT("PAUSED"), TEXT("P / START TO RESUME"), FString::Printf(TEXT("CAMERA: %s  (C)"), Match->GetCameraName()));
}

void AFootballHUD::DrawScoreBug()
{
	const TB::Sim& Sim = Match->GetSim();
	const float Top = 12 * S, X0 = 12 * S, H = 34 * S, Sz = 20, Cell = 30 * S;
	const FString S0 = UTF8_TO_TCHAR(Sim.teams[0].shortName), S1 = UTF8_TO_TCHAR(Sim.teams[1].shortName);
	const float W0 = TextW(S0, Sz), W1 = TextW(S1, Sz);
	float X = X0;
	Slab(X, Top, 22 * S + W0, H); Box(X, Top, 5 * S, H, AFootballMatch::HexColor(Sim.teams[0].shirt));
	Text(S0, X + 12 * S, Top + H / 2, Sz, Ink); X += 22 * S + W0;
	Box(X, Top, Cell * 2 + 2 * S, H, Ink);
	Text(FString::FromInt(Sim.teams[0].score), X + Cell / 2, Top + H / 2, Sz, Night, 0);
	Text(FString::FromInt(Sim.teams[1].score), X + Cell * 1.5f + 2 * S, Top + H / 2, Sz, Night, 0);
	Box(X + Cell, Top + 8 * S, 2 * S, H - 16 * S, Muted); X += Cell * 2 + 2 * S;
	Slab(X, Top, 22 * S + W1, H); Text(S1, X + 8 * S, Top + H / 2, Sz, Ink);
	Box(X + 17 * S + W1, Top, 5 * S, H, AFootballMatch::HexColor(Sim.teams[1].shirt)); X += 22 * S + W1;
	Box(X, Top, 60 * S, H, Gold);
	Text(Sim.autoplay ? FString(TEXT("LIVE")) : Upper(Sim.ClockText()), X + 30 * S, Top + H / 2, Sz, FLinearColor(FColor(27, 21, 3)), 0);
	if (Sim.state == TB::State::Replay)
	{
		const float RX = Canvas->ClipX - 132 * S, RY = Top + 44 * S;
		Slab(RX, RY, 120 * S, 30 * S); Box(RX, RY, 5 * S, 30 * S, Gold);
		Text(TEXT("REPLAY"), RX + 14 * S, RY + 15 * S, 18, Ink);
	}
}

void AFootballHUD::DrawToasts()
{
	const TB::Sim& Sim = Match->GetSim();
	const float Top = 54 * S, X0 = 12 * S;
	for (size_t i = 0; i < Sim.toasts.size(); i++)
	{
		const TB::Toast& T = Sim.toasts[i];
		const float A = FMath::Clamp(FMath::Min((2.6f - T.t) * 2.f, T.t * 6.f), 0.f, 1.f);
		const FString Txt = Upper(T.text);
		const float Y = Top + i * 26 * S;
		Slab(X0, Y, TextW(Txt, 15) + 18 * S, 22 * S, .85f * A);
		Text(Txt, X0 + 9 * S, Y + 11 * S, 15, FLinearColor(Ink.R, Ink.G, Ink.B, A));
	}
}

void AFootballHUD::DrawRadar()
{
	const TB::Sim& Sim = Match->GetSim();
	const float W = FMath::Min(240 * S, Canvas->ClipX * .3f), H = W * TB::PH / TB::PW;
	const float RX = Canvas->ClipX / 2 - W / 2, RY = Canvas->ClipY - H - 14 * S, K = W / TB::PW;
	Slab(RX - 4 * S, RY - 4 * S, W + 8 * S, H + 8 * S, .6f);
	const FLinearColor Line(1, 1, 1, .3f);
	auto Rect = [&](float X, float Y, float RW, float RH)
	{
		Box(X, Y, RW, 1, Line); Box(X, Y + RH - 1, RW, 1, Line); Box(X, Y, 1, RH, Line); Box(X + RW - 1, Y, 1, RH, Line);
	};
	Rect(RX, RY, W, H);
	Box(RX + W / 2, RY, 1, H, Line);
	Rect(RX, RY + H / 2 - 20.16f * K, 16.5f * K, 40.32f * K);
	Rect(RX + W - 16.5f * K, RY + H / 2 - 20.16f * K, 16.5f * K, 40.32f * K);
	TB::View V;
	Sim.GetView(V);
	for (int i = 0; i < 22; i++)
	{
		const TB::Player& P = Sim.players[i];
		const bool IsC = &P == Sim.ctrl && !Sim.autoplay;
		const float R = (IsC ? 4.f : 3.f) * S, X = RX + V.p[i].x * K, Y = RY + V.p[i].y * K;
		if (IsC) Box(X - R - 2 * S, Y - R - 2 * S, (R + 2 * S) * 2, (R + 2 * S) * 2, Gold);
		Box(X - R, Y - R, R * 2, R * 2, AFootballMatch::HexColor(P.idx == 0 ? Sim.teams[P.team].gk : Sim.teams[P.team].shirt));
	}
	const float BX = RX + FMath::Clamp(V.bx, 0.f, TB::PW) * K, BY = RY + FMath::Clamp(V.by, 0.f, TB::PH) * K;
	Box(BX - 2.5f * S, BY - 2.5f * S, 5 * S, 5 * S, FLinearColor::White);
}

void AFootballHUD::DrawBanner()
{
	const TB::Sim& Sim = Match->GetSim();
	const TB::Banner& B = Sim.banner;
	if (!B.active || (Sim.state != TB::State::Goal && Sim.state != TB::State::Replay)) return;
	const bool Replay = Sim.state == TB::State::Replay;
	const float A = FMath::Min(1.f, B.t * 4.f), BH = (Replay ? 56 : 120) * S, W = Canvas->ClipX;
	const float Radar = FMath::Min(240 * S, W * .3f) * TB::PH / TB::PW;
	const float Y = Replay ? Canvas->ClipY - BH - Radar - 30 * S : Canvas->ClipY / 2 - BH / 2;
	const FLinearColor Team = AFootballMatch::HexColor(Sim.teams[B.team].shirt);
	Slab(0, Y, W, BH, .88f * A);
	Box(0, Y, W, 5 * S, Team); Box(0, Y + BH - 5 * S, W, 5 * S, Team);
	if (Replay) Text(TEXT("GOAL · ") + Upper(B.small), W / 2, Y + BH / 2, 24, Ink, 0);
	else
	{
		const float Pop = 1 + FMath::Max(0.f, .25f - B.t) * 1.2f;
		Text(UTF8_TO_TCHAR(B.big.c_str()), W / 2, Y + 50 * S, 72 * Pop, Ink, 0);
		Text(Upper(B.small), W / 2, Y + 98 * S, 18, Gold, 0);
	}
}

void AFootballHUD::DrawControlled()
{
	const TB::Sim& Sim = Match->GetSim();
	if (Sim.autoplay) return;
	if (const TB::Player* C = Sim.ctrl)
	{
		const FVector P = Project(AFootballMatch::ToWorld(C->x, C->y, 2.55f), false);
		if (P.Z > 0)
		{
			const float SX = (float)P.X, SY = (float)P.Y;
			const FString Label = UTF8_TO_TCHAR(C->name);
			const float TW = FMath::Max(64 * S, TextW(Label.ToUpper(), 13) + 12 * S);
			Slab(SX - TW / 2, SY - 26 * S, TW, 22 * S, .82f);
			Box(SX - TW / 2, SY - 26 * S, 3 * S, 22 * S, Gold);
			Text(Label.ToUpper(), SX + 1, SY - 15 * S, 13, Ink, 0);
			Box(SX - TW / 2, SY - 4 * S, TW, 3 * S, FLinearColor(1, 1, 1, .2f));
			Box(SX - TW / 2, SY - 4 * S, TW * C->stam, 3 * S, C->stam > .3f ? Mint : Coral);
			Box(SX - 3 * S, SY + 1 * S, 6 * S, 6 * S, Gold);
			if (Sim.gauge.active)
			{
				const float GW = 70 * S, GX = SX - GW / 2, GY = SY - 42 * S;
				const bool Shot = Sim.gauge.kind == TB::Act::Shoot;
				Slab(GX - 2 * S, GY - 2 * S, GW + 4 * S, 11 * S, .85f);
				Box(GX, GY, GW * Sim.gauge.power, 7 * S, Shot ? (Sim.gauge.power > .85f ? Coral : Gold) : Sky);
				if (Shot) Box(GX + GW * .85f, GY - 2 * S, 1.5f * S, 11 * S, FLinearColor(1, 1, 1, .6f));
			}
		}
	}
	const TB::Player* PT = Sim.passTarget;
	if (PT && !Sim.ball.owner && PT->team == 0 && PT != Sim.ctrl)
	{
		const FVector P = Project(AFootballMatch::ToWorld(PT->x, PT->y, 2.4f), false);
		if (P.Z > 0) Box((float)P.X - 4 * S, (float)P.Y - 4 * S, 8 * S, 8 * S, FLinearColor(1, 1, 1, .9f));
	}
}

void AFootballHUD::DrawCentreCard(const FString& Eyebrow, const FString& Big, const FString& Small)
{
	const TB::Sim& Sim = Match->GetSim();
	const float W = FMath::Min(560 * S, Canvas->ClipX - 32 * S), X = Canvas->ClipX / 2 - W / 2, Y = Canvas->ClipY - 150 * S, H = 96 * S;
	Slab(X, Y, W, H);
	Box(X, Y, 6 * S, H, AFootballMatch::HexColor(Sim.teams[0].shirt));
	Box(X + W - 6 * S, Y, 6 * S, H, AFootballMatch::HexColor(Sim.teams[1].shirt));
	Text(Eyebrow, Canvas->ClipX / 2, Y + 20 * S, 14, Gold, 0);
	Text(Big, Canvas->ClipX / 2, Y + 52 * S, 30, Ink, 0);
	Text(Small, Canvas->ClipX / 2, Y + 80 * S, 13, Muted, 0);
}

void AFootballHUD::DrawMenu()
{
	const float CX = Canvas->ClipX / 2, W = FMath::Min(620 * S, Canvas->ClipX - 32 * S), X = CX - W / 2;
	const float H = 430 * S, Y = Canvas->ClipY / 2 - H / 2;
	Slab(X, Y, W, H, .9f);
	Box(X, Y, W, 5 * S, Gold);
	Text(TEXT("FLOODLIT LEAGUE"), CX, Y + 30 * S, 14, Gold, 0);
	Text(TEXT("THROUGH BALL"), CX, Y + 70 * S, 52, Ink, 0);
	Text(TEXT("Harbor FC v Ridge Athletic"), CX, Y + 108 * S, 16, Muted, 0);
	const TCHAR* Diffs[3] = { TEXT("EASY"), TEXT("NORMAL"), TEXT("HARD") };
	const int Lens[3] = { 4, 6, 10 };
	auto Row = [&](float RY, const TCHAR* Label, int Sel, TFunctionRef<FString(int)> Name, const TCHAR* Keys)
	{
		Text(Label, X + 28 * S, RY, 14, Muted);
		const float CellW = 110 * S;
		for (int i = 0; i < 3; i++)
		{
			const float BX = X + 170 * S + i * (CellW + 6 * S);
			Box(BX, RY - 15 * S, CellW, 30 * S, i == Sel ? Gold : FLinearColor(1, 1, 1, .08f));
			Text(Name(i), BX + CellW / 2, RY, 15, i == Sel ? Night : Ink, 0);
		}
		Text(Keys, X + W - 20 * S, RY, 11, Muted, 1);
	};
	Row(Y + 160 * S, TEXT("DIFFICULTY"), Match->GetDifficulty(), [&](int i) { return FString(Diffs[i]); }, TEXT("LEFT / RIGHT"));
	const int LenSel = Match->GetLengthMinutes() == 4 ? 0 : Match->GetLengthMinutes() == 6 ? 1 : 2;
	Row(Y + 200 * S, TEXT("MATCH"), LenSel, [&](int i) { return FString::Printf(TEXT("%d MIN"), Lens[i]); }, TEXT("UP / DOWN"));
	Text(FString::Printf(TEXT("CAMERA  %s  (C)"), Match->GetCameraName()), X + 28 * S, Y + 240 * S, 14, Muted);
	Box(CX - 130 * S, Y + 268 * S, 260 * S, 40 * S, Gold);
	Text(TEXT("KICK OFF  ·  ENTER / A"), CX, Y + 288 * S, 18, Night, 0);
	const TCHAR* Lines[4] = {
		TEXT("Move WASD / stick  ·  Sprint Shift / RB  ·  Shield E / RT"),
		TEXT("Pass J / A  ·  Through L / Y  ·  Lob I / B  ·  Shoot K / X (hold to power)"),
		TEXT("Defend: hold J match-up  ·  hold K press  ·  hold L team press  ·  I slide"),
		TEXT("Switch Space / LB  ·  Tap J while charging a shot to feint  ·  Pause P"),
	};
	for (int i = 0; i < 4; i++) Text(Lines[i], CX, Y + (336 + i * 22) * S, 12, Muted, 0);
}

void AFootballHUD::DrawStats(const FString& Title, const FString& Prompt)
{
	const TB::Sim& Sim = Match->GetSim();
	const float CX = Canvas->ClipX / 2, W = FMath::Min(520 * S, Canvas->ClipX - 32 * S), X = CX - W / 2, H = 420 * S, Y = Canvas->ClipY / 2 - H / 2;
	Slab(X, Y, W, H, .92f);
	Box(X, Y, W, 5 * S, Gold);
	Text(Title.ToUpper(), CX, Y + 28 * S, 14, Gold, 0);
	Text(FString::Printf(TEXT("%s %d – %d %s"), UTF8_TO_TCHAR(Sim.teams[0].shortName), Sim.teams[0].score, Sim.teams[1].score,
		UTF8_TO_TCHAR(Sim.teams[1].shortName)), CX, Y + 66 * S, 40, Ink, 0);
	Text(UTF8_TO_TCHAR(Sim.ScorersLine().c_str()), CX, Y + 102 * S, 12, Muted, 0);
	const TB::TeamStats& A = Sim.st[0]; const TB::TeamStats& B = Sim.st[1];
	const float TP = FMath::Max(1e-3f, A.poss + B.poss);
	struct FRow { FString L, Name, R; };
	const FRow Rows[7] = {
		{ FString::Printf(TEXT("%d%%"), FMath::RoundToInt(A.poss / TP * 100)), TEXT("Possession"), FString::Printf(TEXT("%d%%"), FMath::RoundToInt(B.poss / TP * 100)) },
		{ FString::FromInt(A.shots), TEXT("Shots"), FString::FromInt(B.shots) },
		{ FString::FromInt(A.onT), TEXT("On target"), FString::FromInt(B.onT) },
		{ FString::FromInt(A.passes), TEXT("Passes"), FString::FromInt(B.passes) },
		{ FString::FromInt(A.corners), TEXT("Corners"), FString::FromInt(B.corners) },
		{ FString::FromInt(A.fouls), TEXT("Fouls"), FString::FromInt(B.fouls) },
		{ FString::FromInt(A.offsides), TEXT("Offsides"), FString::FromInt(B.offsides) },
	};
	for (int i = 0; i < 7; i++)
	{
		const float RY = Y + (140 + i * 30) * S;
		if (i % 2 == 0) Box(X + 20 * S, RY - 14 * S, W - 40 * S, 28 * S, FLinearColor(1, 1, 1, .04f));
		Text(Rows[i].L, X + 70 * S, RY, 17, Ink, 0);
		Text(Rows[i].Name.ToUpper(), CX, RY, 13, Muted, 0);
		Text(Rows[i].R, X + W - 70 * S, RY, 17, Ink, 0);
	}
	Box(CX - 150 * S, Y + H - 62 * S, 300 * S, 40 * S, Gold);
	Text(Prompt, CX, Y + H - 42 * S, 16, Night, 0);
}
