#include "FootieCompetition.h"
#include "FootieTeams.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	const TCHAR* CareerSlot = TEXT("FootieCareer");

	int32 Poisson(float Lambda)
	{
		const float L = FMath::Exp(-Lambda); float P = 1.f; int32 K = 0;
		do { ++K; P *= FMath::FRand(); } while (P > L && K < 12);
		return K - 1;
	}
}

UFootieSave* FootieComp::Load()
{
	if (UGameplayStatics::DoesSaveGameExist(CareerSlot, 0))
		if (UFootieSave* S = Cast<UFootieSave>(UGameplayStatics::LoadGameFromSlot(CareerSlot, 0))) return S;
	return Cast<UFootieSave>(UGameplayStatics::CreateSaveGameObject(UFootieSave::StaticClass()));
}

void FootieComp::Save(UFootieSave* S) { if (S) UGameplayStatics::SaveGameToSlot(S, CareerSlot, 0); }

void FootieComp::SimScore(int32 HomeOvr, int32 AwayOvr, int32& HG, int32& AG)
{
	const float D = (HomeOvr - AwayOvr) / 11.f;
	HG = Poisson(1.45f * FMath::Exp(D * 0.5f) * 1.08f);
	AG = Poisson(1.2f * FMath::Exp(-D * 0.5f));
}

void FootieComp::NewLeague(UFootieSave* S, int32 UserClub)
{
	if (!S) return;
	S->UserClub = UserClub; S->bLeagueActive = true; S->Fixtures.Reset();
	// circle method: one club stays put, the rest rotate; the second half of the season swaps venues
	const int32 N = FootieTeams::Num();
	TArray<int32> T; for (int32 i = 0; i < N; ++i) T.Add(i);
	const int32 Half = N - 1;
	for (int32 R = 0; R < Half; ++R)
	{
		for (int32 i = 0; i < N / 2; ++i)
		{
			int32 A = T[i], B = T[N - 1 - i];
			if ((R + i) % 2) Swap(A, B);
			FFootieFixture F; F.Round = R; F.Home = A; F.Away = B; S->Fixtures.Add(F);
		}
		const int32 Last = T.Pop(); T.Insert(Last, 1);
	}
	const int32 First = S->Fixtures.Num();
	for (int32 i = 0; i < First; ++i) { FFootieFixture F = S->Fixtures[i]; F.Round += Half; Swap(F.Home, F.Away); S->Fixtures.Add(F); }
}

int32 FootieComp::Rounds(const UFootieSave* S)
{
	int32 R = 0; if (S) for (const FFootieFixture& F : S->Fixtures) R = FMath::Max(R, F.Round + 1); return R;
}

int32 FootieComp::NextUserFixture(const UFootieSave* S)
{
	if (!S || !S->bLeagueActive) return INDEX_NONE;
	int32 Best = INDEX_NONE;
	for (int32 i = 0; i < S->Fixtures.Num(); ++i)
	{
		const FFootieFixture& F = S->Fixtures[i];
		if (F.Played() || (F.Home != S->UserClub && F.Away != S->UserClub)) continue;
		if (Best == INDEX_NONE || F.Round < S->Fixtures[Best].Round) Best = i;
	}
	return Best;
}

void FootieComp::RecordLeague(UFootieSave* S, int32 Fixture, int32 HG, int32 AG)
{
	if (!S || !S->Fixtures.IsValidIndex(Fixture)) return;
	S->Fixtures[Fixture].HG = HG; S->Fixtures[Fixture].AG = AG;
	const int32 Round = S->Fixtures[Fixture].Round;
	for (FFootieFixture& F : S->Fixtures)
		if (F.Round == Round && !F.Played()) SimScore(FootieTeams::Get(F.Home).Ovr, FootieTeams::Get(F.Away).Ovr, F.HG, F.AG);
	if (NextUserFixture(S) == INDEX_NONE)
	{
		const TArray<FFootieTableRow> Tb = Table(S);
		if (Tb.Num() && Tb[0].Club == S->UserClub) S->LeagueTitles++;
	}
}

TArray<FFootieTableRow> FootieComp::Table(const UFootieSave* S)
{
	TArray<FFootieTableRow> Rows;
	for (int32 i = 0; i < FootieTeams::Num(); ++i) { FFootieTableRow R; R.Club = i; Rows.Add(R); }
	if (S)
		for (const FFootieFixture& F : S->Fixtures)
		{
			if (!F.Played()) continue;
			FFootieTableRow& H = Rows[F.Home]; FFootieTableRow& A = Rows[F.Away];
			H.P++; A.P++; H.GF += F.HG; H.GA += F.AG; A.GF += F.AG; A.GA += F.HG;
			if (F.HG > F.AG) { H.W++; A.L++; } else if (F.HG < F.AG) { A.W++; H.L++; } else { H.D++; A.D++; }
		}
	Rows.Sort([](const FFootieTableRow& A, const FFootieTableRow& B)
	{
		if (A.Pts() != B.Pts()) return A.Pts() > B.Pts();
		if (A.GD() != B.GD()) return A.GD() > B.GD();
		return A.GF > B.GF;
	});
	return Rows;
}

void FootieComp::NewCup(UFootieSave* S, int32 UserClub)
{
	if (!S) return;
	S->UserClub = UserClub; S->bCupActive = true; S->CupStage = 0; S->CupWinner = -1; S->CupFinalists.Reset(); S->CupLog.Reset();
	TArray<int32> Others; for (int32 i = 0; i < FootieTeams::Num(); ++i) if (i != UserClub) Others.Add(i);
	for (int32 i = Others.Num() - 1; i > 0; --i) Others.Swap(i, FMath::RandRange(0, i));
	S->CupClubs = { UserClub, Others[0], Others[1], Others[2] };
	S->CupLog.Add(FString::Printf(TEXT("Draw: %s v %s, %s v %s"), *FootieTeams::Get(S->CupClubs[0]).Short, *FootieTeams::Get(S->CupClubs[1]).Short,
		*FootieTeams::Get(S->CupClubs[2]).Short, *FootieTeams::Get(S->CupClubs[3]).Short));
}

int32 FootieComp::CupOpponent(const UFootieSave* S)
{
	if (!S || !S->bCupActive || S->CupClubs.Num() < 4) return INDEX_NONE;
	if (S->CupStage == 0) return S->CupClubs[1];
	if (S->CupStage == 1 && S->CupFinalists.Num() == 2 && S->CupFinalists.Contains(S->UserClub))
		return S->CupFinalists[0] == S->UserClub ? S->CupFinalists[1] : S->CupFinalists[0];
	return INDEX_NONE;
}

FString FootieComp::CupStageName(const UFootieSave* S)
{
	if (!S || !S->bCupActive) return TEXT("");
	return S->CupStage == 0 ? TEXT("Semi-final") : S->CupStage == 1 ? TEXT("Final") : TEXT("Decided");
}

void FootieComp::RecordCup(UFootieSave* S, bool bUserWon, const FString& Line)
{
	if (!S || !S->bCupActive) return;
	S->CupLog.Add(Line);
	auto SimTie = [&](int32 A, int32 B)
	{
		int32 HG, AG; SimScore(FootieTeams::Get(A).Ovr, FootieTeams::Get(B).Ovr, HG, AG);
		const bool bA = HG > AG || (HG == AG && FMath::RandBool());
		S->CupLog.Add(FString::Printf(TEXT("%s %d - %d %s%s"), *FootieTeams::Get(A).Short, HG, AG, *FootieTeams::Get(B).Short, HG == AG ? TEXT(" (pens)") : TEXT("")));
		return bA ? A : B;
	};
	if (S->CupStage == 0)
	{
		const int32 Other = SimTie(S->CupClubs[2], S->CupClubs[3]);
		S->CupFinalists = { bUserWon ? S->CupClubs[0] : S->CupClubs[1], Other };
		S->CupStage = 1;
		if (!bUserWon)
		{
			// knocked out: the final is played without us
			S->CupWinner = SimTie(S->CupFinalists[0], S->CupFinalists[1]); S->CupStage = 2;
		}
	}
	else if (S->CupStage == 1)
	{
		const int32 Opp = CupOpponent(S);
		S->CupWinner = bUserWon ? S->UserClub : Opp; S->CupStage = 2;
		if (bUserWon) S->CupsWon++;
	}
}
