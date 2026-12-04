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
	TSet<int32> Used;
	for (int32 i = 0; i < 11; ++i)
	{
		const FString Pos = Slots[i].Pos;
		FFootiePlayerData D;
		D.Role = RoleOf(Pos); D.Anchor = FVector2D(Slots[i].X, Slots[i].Y); D.Number = NumberFor(Pos, Used, i);
		D.Name = Last[R.RandRange(0, UE_ARRAY_COUNT(Last) - 1)];
		const int32 Base = C.Ovr + FMath::RoundToInt((R.FRand() - 0.5f) * 8);
		const bool Att = D.Role == EFootieRole::ST || D.Role == EFootieRole::W || D.Role == EFootieRole::AM;
		const bool Def = D.Role == EFootieRole::CB || D.Role == EFootieRole::FB || D.Role == EFootieRole::DM;
		auto A = [&](int32 K) { return FMath::Clamp(FMath::RoundToInt(Base + K + (R.FRand() - 0.5f) * 10), 45, 97); };
		D.Pace = A(Att ? 6 : Def ? -4 : 0); D.Shooting = A(Att ? 6 : Def ? -16 : -4); D.Passing = A(Pos.Contains(TEXT("M")) ? 6 : 0);
		D.Dribbling = A(Att ? 6 : Def ? -10 : 2); D.Defending = A(Def ? 8 : Att ? -22 : -4); D.Keeping = D.Role == EFootieRole::GK ? A(4) : 20;
		T.Players.Add(D);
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
