#pragma once
#include "CoreMinimal.h"
#include "FootieTypes.h"

// The fictional clubs, kits and formations of the web game (../soccer/src/teams.js),
// with squads generated from a per-club seed so every club always has the same players.
namespace FootieTeams
{
	// Number of clubs in the catalogue.
	FOOTIEGAME_API int32 Num();
	// Club I (wrapped), with its full squad in its own formation.
	FOOTIEGAME_API FFootieTeamDef Get(int32 I);
	// Swap Away into its change kit when its home shirt is too close to Home's.
	FOOTIEGAME_API void ResolveKitClash(const FFootieTeamDef& Home, FFootieTeamDef& Away);
	// Slot of a surname in the shirt-name atlas (T_KitNames, drawn by Tools/make_kit_textures.ps1), or -1.
	FOOTIEGAME_API int32 NameSlot(const FString& Name);
}
