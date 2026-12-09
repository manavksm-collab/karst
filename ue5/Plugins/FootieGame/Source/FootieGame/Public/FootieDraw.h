#pragma once
#include "CoreMinimal.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "CanvasItem.h"
#include "Fonts/SlateFontInfo.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"

// Broadcast-graphics drawing on a UCanvas (the HUD and the stadium big screen): Roboto text that can be
// measured and aligned, flat and slanted panels, gradients and the club crests from the kit atlas.
namespace FootieDraw
{
	enum EAlign { Left, Centre, Right };

	inline UFont* Roboto()
	{
		static TWeakObjectPtr<UFont> F;
		if (!F.IsValid()) F = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto"));
		return F.Get();
	}
	inline FSlateFontInfo Font(float Px, bool bBold = true)
	{
		// Slate sizes are points at 96 dpi: 1 pt = 4/3 px; ask for the pixel height we want
		return FSlateFontInfo(Roboto(), FMath::Max(1, FMath::RoundToInt(Px * 0.75f)), bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")));
	}
	inline FVector2D Measure(const FString& S, float Px, bool bBold = true)
	{
		if (!FSlateApplication::IsInitialized() || !Roboto()) return FVector2D(S.Len() * Px * 0.55f, Px);
		return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(S, Font(Px, bBold));
	}
	// Y is the top of the text
	inline float Text(UCanvas* C, const FString& S, float X, float Y, float Px, const FLinearColor& Col, EAlign A = Left, bool bBold = true, float Shadow = 0.f)
	{
		if (!C || S.IsEmpty() || Col.A <= 0.f) return 0.f;
		const FVector2D Sz = Measure(S, Px, bBold);
		// whole pixels keep the glyphs sharp; a drop shadow only helps light text (under dark text on a bright panel it smears)
		const float X0 = FMath::RoundToFloat(A == Left ? X : A == Centre ? X - Sz.X * 0.5f : X - Sz.X);
		FCanvasTextItem T(FVector2D(X0, FMath::RoundToFloat(Y)), FText::FromString(S), Font(Px, bBold), Col);
		if (Shadow > 0 && Col.GetLuminance() > 0.45f) T.EnableShadow(FLinearColor(0, 0, 0, 0.6f * Col.A), FVector2D(FMath::RoundToFloat(FMath::Max(1.f, Shadow)), FMath::RoundToFloat(FMath::Max(1.f, Shadow))));
		C->DrawItem(T);
		return Sz.X;
	}
	inline void Rect(UCanvas* C, float X, float Y, float W, float H, const FLinearColor& Col)
	{
		if (!C || W <= 0 || H <= 0 || Col.A <= 0) return;
		FCanvasTileItem T(FVector2D(X, Y), FVector2D(W, H), Col);
		T.BlendMode = Col.A < 1.f ? SE_BLEND_Translucent : SE_BLEND_Opaque;
		C->DrawItem(T);
	}
	// vertical gradient, top colour to bottom colour, in bands
	inline void Gradient(UCanvas* C, float X, float Y, float W, float H, const FLinearColor& Top, const FLinearColor& Bottom, int32 Bands = 8)
	{
		for (int32 i = 0; i < Bands; ++i) Rect(C, X, Y + H * i / Bands, W, H / Bands + 0.5f, FLinearColor::LerpUsingHSV(Top, Bottom, (i + 0.5f) / Bands));
	}
	// parallelogram: the top edge shifted right by Skew (negative leans left)
	inline void Slant(UCanvas* C, float X, float Y, float W, float H, float Skew, const FLinearColor& Col)
	{
		if (!C || W <= 0 || H <= 0 || Col.A <= 0) return;
		const FVector2D A(X + Skew, Y), B(X + W + Skew, Y), Cc(X + W, Y + H), D(X, Y + H);
		FCanvasTriangleItem T(A, B, Cc, GWhiteTexture); T.SetColor(Col); T.BlendMode = SE_BLEND_Translucent; C->DrawItem(T);
		FCanvasTriangleItem T2(A, Cc, D, GWhiteTexture); T2.SetColor(Col); T2.BlendMode = SE_BLEND_Translucent; C->DrawItem(T2);
	}
	inline UTexture2D* Crests()
	{
		static TWeakObjectPtr<UTexture2D> T;
		if (!T.IsValid()) T = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Footie/Kits/T_KitCrests.T_KitCrests"));
		return T.Get();
	}
	// club crest from the 4 x 2 atlas (same art as on the shirts)
	inline void Crest(UCanvas* C, int32 Club, float X, float Y, float Size, float Alpha = 1.f)
	{
		UTexture2D* T = Crests();
		if (!C || !T || Club < 0 || Alpha <= 0) return;
		const FVector2D UV0((Club % 4) / 4.f, (Club / 4) / 2.f);
		FCanvasTileItem I(FVector2D(X, Y), T->GetResource(), FVector2D(Size, Size), UV0, UV0 + FVector2D(0.25f, 0.5f), FLinearColor(1, 1, 1, Alpha));
		I.BlendMode = SE_BLEND_Translucent;
		C->DrawItem(I);
	}
	// easing
	inline float OutBack(float T) { T = FMath::Clamp(T, 0.f, 1.f) - 1.f; return 1.f + 2.7f * T * T * T + 1.7f * T * T; }
	inline float OutCubic(float T) { T = 1.f - FMath::Clamp(T, 0.f, 1.f); return 1.f - T * T * T; }
	inline FLinearColor WithA(FLinearColor C, float A) { C.A *= A; return C; }
	// readable text on a colour
	inline FLinearColor InkOn(const FLinearColor& Bg) { return Bg.GetLuminance() > 0.35f ? FLinearColor(0.02f, 0.02f, 0.03f) : FLinearColor::White; }
}
