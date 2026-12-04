#pragma once
#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "FootieCompetition.generated.h"

UENUM()
enum class EFootieMode : uint8 { Exhibition, League, Cup, Count };

USTRUCT()
struct FFootieFixture
{
	GENERATED_BODY()
	UPROPERTY() int32 Round = 0;
	UPROPERTY() int32 Home = 0;
	UPROPERTY() int32 Away = 0;
	UPROPERTY() int32 HG = -1;
	UPROPERTY() int32 AG = -1;
	bool Played() const { return HG >= 0; }
};

struct FFootieTableRow
{
	int32 Club = 0, P = 0, W = 0, D = 0, L = 0, GF = 0, GA = 0;
	int32 Pts() const { return W * 3 + D; }
	int32 GD() const { return GF - GA; }
};

// The career save: a league season (every club plays every other home and away) and a four-club cup
// (semi-finals and a final, level games settled on penalties). Slot "FootieCareer".
UCLASS()
class FOOTIEGAME_API UFootieSave : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() int32 UserClub = 0;
	UPROPERTY() int32 Season = 1;
	UPROPERTY() bool bLeagueActive = false;
	UPROPERTY() TArray<FFootieFixture> Fixtures;
	UPROPERTY() int32 LeagueTitles = 0;
	UPROPERTY() bool bCupActive = false;
	UPROPERTY() TArray<int32> CupClubs;     // [0] v [1] and [2] v [3] in the semis; the user's club is one of them
	UPROPERTY() int32 CupStage = 0;         // 0 semi-finals, 1 final, 2 decided
	UPROPERTY() TArray<int32> CupFinalists;
	UPROPERTY() int32 CupWinner = -1;
	UPROPERTY() TArray<FString> CupLog;
	UPROPERTY() int32 CupsWon = 0;
};

namespace FootieComp
{
	FOOTIEGAME_API UFootieSave* Load();
	FOOTIEGAME_API void Save(UFootieSave* S);
	FOOTIEGAME_API void NewLeague(UFootieSave* S, int32 UserClub);
	// index of the user's next league fixture, or INDEX_NONE when the season is over
	FOOTIEGAME_API int32 NextUserFixture(const UFootieSave* S);
	FOOTIEGAME_API int32 Rounds(const UFootieSave* S);
	// the user's result, then the rest of that round is simulated
	FOOTIEGAME_API void RecordLeague(UFootieSave* S, int32 Fixture, int32 HG, int32 AG);
	FOOTIEGAME_API TArray<FFootieTableRow> Table(const UFootieSave* S);
	FOOTIEGAME_API void NewCup(UFootieSave* S, int32 UserClub);
	// the user's next cup opponent, or INDEX_NONE (knocked out or the cup is decided)
	FOOTIEGAME_API int32 CupOpponent(const UFootieSave* S);
	FOOTIEGAME_API FString CupStageName(const UFootieSave* S);
	// the user's cup tie is over: bWon after 90 minutes or penalties; the other tie is simulated
	FOOTIEGAME_API void RecordCup(UFootieSave* S, bool bUserWon, const FString& Line);
	// a plausible scoreline between two clubs of these ratings
	FOOTIEGAME_API void SimScore(int32 HomeOvr, int32 AwayOvr, int32& HG, int32& AG);
}
