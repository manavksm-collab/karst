#include "FootieTeams.h"

namespace
{
	struct FSlot { const TCHAR* Pos; float X, Y; };
	struct FClub { const TCHAR* Id; const TCHAR* Name; const TCHAR* Short; int32 Ovr; const TCHAR* Formation; const TCHAR* Shirt; const TCHAR* Shorts; const TCHAR* AwayShirt; const TCHAR* AwayShorts; const TCHAR* Alt; const TCHAR* AwayAlt; int32 Pattern; };

	const FSlot F442[11] = { {TEXT("GK"), .02f, 0}, {TEXT("RB"), .24f, .72f}, {TEXT("CB"), .19f, .24f}, {TEXT("CB"), .19f, -.24f}, {TEXT("LB"), .24f, -.72f},
		{TEXT("RM"), .46f, .74f}, {TEXT("CM"), .41f, .2f}, {TEXT("CM"), .41f, -.2f}, {TEXT("LM"), .46f, -.74f}, {TEXT("ST"), .62f, .16f}, {TEXT("ST"), .63f, -.16f} };
	const FSlot F433[11] = { {TEXT("GK"), .02f, 0}, {TEXT("RB"), .24f, .72f}, {TEXT("CB"), .19f, .24f}, {TEXT("CB"), .19f, -.24f}, {TEXT("LB"), .24f, -.72f},
		{TEXT("DM"), .37f, 0}, {TEXT("CM"), .45f, .34f}, {TEXT("CM"), .45f, -.34f}, {TEXT("RW"), .64f, .72f}, {TEXT("ST"), .68f, 0}, {TEXT("LW"), .64f, -.72f} };
	const FSlot F4231[11] = { {TEXT("GK"), .02f, 0}, {TEXT("RB"), .24f, .72f}, {TEXT("CB"), .19f, .24f}, {TEXT("CB"), .19f, -.24f}, {TEXT("LB"), .24f, -.72f},
		{TEXT("DM"), .36f, .2f}, {TEXT("DM"), .36f, -.2f}, {TEXT("RW"), .56f, .7f}, {TEXT("AM"), .55f, 0}, {TEXT("LW"), .56f, -.7f}, {TEXT("ST"), .68f, 0} };

	const FClub Clubs[] = {
		{ TEXT("kar"), TEXT("Karst City"), TEXT("KAR"), 84, TEXT("4-3-3"), TEXT("c8102e"), TEXT("f4f4f4"), TEXT("1a1a1a"), TEXT("1a1a1a"), TEXT("f4f4f4"), TEXT("c8102e"), 1 },
		{ TEXT("riv"), TEXT("Riverside Athletic"), TEXT("RIV"), 82, TEXT("4-2-3-1"), TEXT("6cabdd"), TEXT("ffffff"), TEXT("1c2c5b"), TEXT("1c2c5b"), TEXT("ffffff"), TEXT("6cabdd"), 0 },
		{ TEXT("npu"), TEXT("Northport United"), TEXT("NPU"), 80, TEXT("4-4-2"), TEXT("f2b705"), TEXT("111111"), TEXT("ffffff"), TEXT("ffffff"), TEXT("111111"), TEXT("f2b705"), 2 },
		{ TEXT("gra"), TEXT("Granite Rovers"), TEXT("GRA"), 78, TEXT("4-4-2"), TEXT("16803c"), TEXT("ffffff"), TEXT("f0e6c8"), TEXT("16803c"), TEXT("ffffff"), TEXT("16803c"), 3 },
		{ TEXT("har"), TEXT("Harbour Wanderers"), TEXT("HAR"), 81, TEXT("4-3-3"), TEXT("14285a"), TEXT("14285a"), TEXT("e85d2a"), TEXT("e85d2a"), TEXT("e8e8e8"), TEXT("14285a"), 4 },
		{ TEXT("ash"), TEXT("Ashford Royal"), TEXT("ASH"), 79, TEXT("4-2-3-1"), TEXT("5b2a86"), TEXT("5b2a86"), TEXT("d9d9d9"), TEXT("5b2a86"), TEXT("d4af37"), TEXT("5b2a86"), 0 },
	};

	const TCHAR* Last[] = { TEXT("Almeida"), TEXT("Brandt"), TEXT("Castell"), TEXT("Duarte"), TEXT("Eriksen"), TEXT("Ferro"), TEXT("Galvan"), TEXT("Holm"), TEXT("Ibarra"), TEXT("Jansen"),
		TEXT("Kovac"), TEXT("Lindqvist"), TEXT("Moreau"), TEXT("Novak"), TEXT("Okafor"), TEXT("Pires"), TEXT("Quinlan"), TEXT("Rocha"), TEXT("Silva"), TEXT("Toure"), TEXT("Ulrich"),
		TEXT("Varga"), TEXT("Weber"), TEXT("Yildiz"), TEXT("Zeller"), TEXT("Abreu"), TEXT("Bakker"), TEXT("Colombo"), TEXT("Dekker"), TEXT("Esposito"), TEXT("Fontaine"), TEXT("Gruber"),
		TEXT("Hartley"), TEXT("Ivanov"), TEXT("Jovic"), TEXT("Keane"), TEXT("Lemaire"), TEXT("Marin"), TEXT("Navarro"), TEXT("Oduya"), TEXT("Petrov"), TEXT("Romero"), TEXT("Sorensen"),
		TEXT("Tanaka"), TEXT("Vidal"), TEXT("Wallace"), TEXT("Zubiri") };

	const EFootieTactic ClubTactic[] = { EFootieTactic::HighPress, EFootieTactic::Possession, EFootieTactic::Direct, EFootieTactic::Counter, EFootieTactic::WingPlay, EFootieTactic::Balanced };

	using S = EFootieStyle;
	// playstyle pools per position: who tends to have which signature abilities
	TArray<EFootieStyle> StylePool(EFootieRole R)
	{
		switch (R)
		{
		case EFootieRole::GK: return { S::Reflexes, S::Claimer, S::Pinger };
		case EFootieRole::CB: return { S::Anticipate, S::Bruiser, S::Aerial, S::Slider, S::Interceptor, S::Pinger };
		case EFootieRole::FB: return { S::Burst, S::Whip, S::Engine, S::Interceptor, S::Slider };
		case EFootieRole::DM: return { S::Interceptor, S::Anticipate, S::Pinger, S::Engine, S::Bruiser, S::PressProof };
		case EFootieRole::CM: return { S::Maestro, S::Pinger, S::Velvet, S::PressProof, S::Engine, S::Curler };
		case EFootieRole::AM: return { S::Maestro, S::Velvet, S::Trickster, S::Curler, S::PressProof };
		case EFootieRole::ST: return { S::Poacher, S::Rocket, S::Aerial, S::Burst, S::Velvet, S::Curler, S::Bruiser };
		default: return { S::Burst, S::Trickster, S::Whip, S::Curler, S::Velvet };
		}
	}
	TArray<EFootiePlayRole> RolePool(EFootieRole R)
	{
		using P = EFootiePlayRole;
		switch (R)
		{
		case EFootieRole::GK: return { P::SweeperKeeper, P::LineKeeper };
		case EFootieRole::CB: return { P::Stopper, P::BallPlayingDefender };
		case EFootieRole::FB: return { P::OverlappingBack, P::HoldingBack };
		case EFootieRole::DM: return { P::Anchor, P::Playmaker };
		case EFootieRole::CM: return { P::BoxToBox, P::Playmaker };
		case EFootieRole::AM: return { P::Playmaker, P::BoxToBox };
		case EFootieRole::ST: return { P::Poacher, P::TargetForward, P::FalseNine };
		default: return { P::WideRunner, P::InsideForward };
		}
	}

	FLinearColor Hex(const TCHAR* H) { return FLinearColor(FColor::FromHex(H)); } // sRGB -> linear

	EFootieRole RoleOf(const FString& P)
	{
		if (P == TEXT("GK")) return EFootieRole::GK;
		if (P == TEXT("CB")) return EFootieRole::CB;
		if (P == TEXT("RB") || P == TEXT("LB")) return EFootieRole::FB;
		if (P == TEXT("DM")) return EFootieRole::DM;
		if (P == TEXT("CM")) return EFootieRole::CM;
		if (P == TEXT("RM") || P == TEXT("LM")) return EFootieRole::WM;
		if (P == TEXT("AM")) return EFootieRole::AM;
		if (P == TEXT("RW") || P == TEXT("LW")) return EFootieRole::W;
		return EFootieRole::ST;
	}

	int32 NumberFor(const FString& P, TSet<int32>& Used, int32 Index)
	{
		TArray<int32> Want;
		if (P == TEXT("GK")) Want = { 1 }; else if (P == TEXT("RB")) Want = { 2 }; else if (P == TEXT("LB")) Want = { 3 };
		else if (P == TEXT("CB")) Want = { 4, 5 }; else if (P == TEXT("DM")) Want = { 6, 8 }; else if (P == TEXT("CM")) Want = { 8, 10 };
		else if (P == TEXT("RM") || P == TEXT("RW")) Want = { 7 }; else if (P == TEXT("LM") || P == TEXT("LW")) Want = { 11 };
		else if (P == TEXT("AM")) Want = { 10 }; else Want = { 9, 19 };
		for (int32 N : Want) if (!Used.Contains(N)) { Used.Add(N); return N; }
		const int32 N = 12 + Index; Used.Add(N); return N;
	}
}

int32 FootieTeams::Num() { return UE_ARRAY_COUNT(Clubs); }

FFootieTeamDef FootieTeams::Get(int32 I)
{
	const FClub& C = Clubs[((I % Num()) + Num()) % Num()];
	FFootieTeamDef T;
	T.Name = C.Name; T.Short = C.Short; T.Formation = C.Formation; T.Ovr = C.Ovr;
	T.Shirt = Hex(C.Shirt); T.Shorts = Hex(C.Shorts); T.AwayShirt = Hex(C.AwayShirt); T.AwayShorts = Hex(C.AwayShorts);
	T.Alt = Hex(C.Alt); T.AwayAlt = Hex(C.AwayAlt); T.Pattern = C.Pattern; T.Club = ((I % Num()) + Num()) % Num();
	const FString Form = C.Formation;
	const FSlot* Slots = Form == TEXT("4-4-2") ? F442 : Form == TEXT("4-2-3-1") ? F4231 : F433;
	FRandomStream R(C.Id[0] * 7919 + C.Id[2] * 31);
	TSet<int32> Used; TSet<FString> Taken;
	T.Tactic = ClubTactic[((I % Num()) + Num()) % Num()];
	auto Make = [&](const FString& Pos, const FVector2D& Anchor, int32 Number)
	{
		FFootiePlayerData D;
		D.Role = RoleOf(Pos); D.Anchor = Anchor; D.Number = Number;
		do D.Name = Last[R.RandRange(0, UE_ARRAY_COUNT(Last) - 1)]; while (Taken.Contains(D.Name)); // no two players share a surname
		Taken.Add(D.Name);
		const int32 Base = C.Ovr + FMath::RoundToInt((R.FRand() - 0.5f) * 8);
		const bool Att = D.Role == EFootieRole::ST || D.Role == EFootieRole::W || D.Role == EFootieRole::AM;
		const bool Def = D.Role == EFootieRole::CB || D.Role == EFootieRole::FB || D.Role == EFootieRole::DM;
		auto A = [&](int32 K) { return FMath::Clamp(FMath::RoundToInt(Base + K + (R.FRand() - 0.5f) * 10), 45, 97); };
		D.Pace = A(Att ? 6 : Def ? -4 : 0); D.Shooting = A(Att ? 6 : Def ? -16 : -4); D.Passing = A(Pos.Contains(TEXT("M")) ? 6 : 0);
		D.Dribbling = A(Att ? 6 : Def ? -10 : 2); D.Defending = A(Def ? 8 : Att ? -22 : -4); D.Keeping = D.Role == EFootieRole::GK ? A(4) : 20;
		D.Physical = A(D.Role == EFootieRole::CB || D.Role == EFootieRole::ST || D.Role == EFootieRole::DM ? 6 : D.Role == EFootieRole::W ? -8 : -2);
		D.Agility = A(Att || D.Role == EFootieRole::WM ? 6 : D.Role == EFootieRole::CB ? -10 : 0);
		D.WeakFoot = FMath::Clamp(2 + R.RandRange(0, 3) - (R.FRand() < 0.2f ? 1 : 0), 1, 5);
		D.bLeftFooted = R.FRand() < 0.27f || Pos.StartsWith(TEXT("L"));
		const TArray<EFootiePlayRole> Roles = RolePool(D.Role);
		D.PlayRole = Roles[R.RandRange(0, Roles.Num() - 1)];
		// two playstyles, a third for good players, a fourth for stars; one of them elite for the best
		TArray<EFootieStyle> Pool = StylePool(D.Role);
		const int32 Ovr = D.Overall();
		const int32 N = FMath::Min(Pool.Num(), 2 + (Ovr >= 80 ? 1 : 0) + (Ovr >= 87 ? 1 : 0));
		for (int32 k = 0; k < N; ++k)
		{
			const int32 Pick = R.RandRange(0, Pool.Num() - 1);
			D.Styles |= 1 << (int32)Pool[Pick];
			if (k == 0 && Ovr >= 84 && R.FRand() < 0.75f) D.Elite |= 1 << (int32)Pool[Pick];
			Pool.RemoveAt(Pick);
		}
		return D;
	};
	for (int32 i = 0; i < 11; ++i)
	{
		const FString Pos = Slots[i].Pos;
		T.Players.Add(Make(Pos, FVector2D(Slots[i].X, Slots[i].Y), NumberFor(Pos, Used, i)));
	}
	// the bench: a keeper, a defender, two midfielders and a forward
	const TCHAR* BenchPos[] = { TEXT("GK"), TEXT("CB"), TEXT("CM"), TEXT("RW"), TEXT("ST") };
	for (int32 b = 0; b < 5; ++b)
	{
		int32 N = 12 + b; while (Used.Contains(N)) ++N; Used.Add(N);
		FFootiePlayerData D = Make(BenchPos[b], FVector2D(0.4f, 0.f), N);
		auto Drop = [](int32& V) { V = FMath::Max(45, V - 3); };
		Drop(D.Pace); Drop(D.Shooting); Drop(D.Passing); Drop(D.Dribbling); Drop(D.Defending); if (D.Role == EFootieRole::GK) Drop(D.Keeping);
		T.Bench.Add(D);
	}
	return T;
}

int32 FootieTeams::NameSlot(const FString& Name)
{
	for (int32 i = 0; i < UE_ARRAY_COUNT(Last); ++i) if (Name.Equals(Last[i], ESearchCase::IgnoreCase)) return i;
	return INDEX_NONE;
}

void FootieTeams::ResolveKitClash(const FFootieTeamDef& Home, FFootieTeamDef& Away)
{
	const FLinearColor A = Home.Shirt, B = Away.Shirt;
	const float Dist = FMath::Abs(A.R - B.R) + FMath::Abs(A.G - B.G) + FMath::Abs(A.B - B.B);
	const float LumA = A.GetLuminance(), LumB = B.GetLuminance();
	if (Dist < 0.35f || FMath::Abs(LumA - LumB) < 0.04f && Dist < 0.6f)
	{
		Away.Shirt = Away.AwayShirt; Away.Shorts = Away.AwayShorts; Away.Alt = Away.AwayAlt; Away.Pattern = 0; // change kits are plain
	}
}

// ---------------------------------------------------------------- names
const TCHAR* Footie::StyleName(EFootieStyle S)
{
	static const TCHAR* N[] = { TEXT("Curler"), TEXT("Rocket"), TEXT("Poacher's Instinct"), TEXT("Trickster"), TEXT("Burst"), TEXT("Velvet Touch"),
		TEXT("Press Proof"), TEXT("Maestro"), TEXT("Pinger"), TEXT("Whipped Delivery"), TEXT("Reader"), TEXT("Clean Slide"), TEXT("Interceptor"),
		TEXT("Bruiser"), TEXT("Engine"), TEXT("Aerial Threat"), TEXT("Cat Reflexes"), TEXT("Commands the Box") };
	return N[FMath::Clamp((int32)S, 0, (int32)EFootieStyle::Count - 1)];
}
const TCHAR* Footie::StyleShort(EFootieStyle S)
{
	static const TCHAR* N[] = { TEXT("CRL"), TEXT("RKT"), TEXT("PCH"), TEXT("TRK"), TEXT("BST"), TEXT("VLV"), TEXT("PRF"), TEXT("MST"), TEXT("PNG"),
		TEXT("WHP"), TEXT("RDR"), TEXT("SLD"), TEXT("INT"), TEXT("BRU"), TEXT("ENG"), TEXT("AIR"), TEXT("CAT"), TEXT("CMD") };
	return N[FMath::Clamp((int32)S, 0, (int32)EFootieStyle::Count - 1)];
}
const TCHAR* Footie::StyleDesc(EFootieStyle S)
{
	static const TCHAR* N[] = { TEXT("Finesse shots curl more and stay on target"), TEXT("Driven shots fly faster and rarely balloon"),
		TEXT("Calmer finishes inside the box, first time too"), TEXT("Quicker, sharper skill moves that fool defenders"), TEXT("Explosive acceleration"),
		TEXT("Kills the ball dead and takes it in stride"), TEXT("Pressure barely affects touches, passes and shots"), TEXT("Crisp, accurate passing, even first time"),
		TEXT("Long and lofted passes land on the spot"), TEXT("Fast, curling crosses"), TEXT("Standing tackles win the ball cleanly"),
		TEXT("Slide tackles win the ball with fewer fouls"), TEXT("Reads passes and reaches further to cut them out"), TEXT("Wins shoulder-to-shoulder duels"),
		TEXT("Tires much more slowly"), TEXT("Wins headers and directs them powerfully"), TEXT("Reacts faster and reaches further on saves"),
		TEXT("Claims crosses and holds shots") };
	return N[FMath::Clamp((int32)S, 0, (int32)EFootieStyle::Count - 1)];
}
const TCHAR* Footie::RoleName(EFootiePlayRole R)
{
	static const TCHAR* N[] = { TEXT(""), TEXT("Poacher"), TEXT("Target Forward"), TEXT("False Nine"), TEXT("Inside Forward"), TEXT("Wide Runner"),
		TEXT("Playmaker"), TEXT("Box-to-Box"), TEXT("Anchor"), TEXT("Stopper"), TEXT("Ball-Playing Defender"), TEXT("Overlapping Back"),
		TEXT("Holding Back"), TEXT("Sweeper Keeper"), TEXT("Line Keeper") };
	return N[FMath::Clamp((int32)R, 0, (int32)EFootiePlayRole::Count - 1)];
}
const TCHAR* Footie::TacticName(EFootieTactic T)
{
	static const TCHAR* N[] = { TEXT("Balanced"), TEXT("Possession"), TEXT("Counter-attack"), TEXT("Direct"), TEXT("Wing play"), TEXT("High press") };
	return N[FMath::Clamp((int32)T, 0, (int32)EFootieTactic::Count - 1)];
}
const TCHAR* Footie::PosName(EFootieRole R)
{
	static const TCHAR* N[] = { TEXT("GK"), TEXT("CB"), TEXT("FB"), TEXT("DM"), TEXT("CM"), TEXT("WM"), TEXT("AM"), TEXT("W"), TEXT("ST") };
	return N[FMath::Clamp((int32)R, 0, 8)];
}
