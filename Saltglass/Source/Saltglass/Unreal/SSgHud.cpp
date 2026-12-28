#include "Unreal/SSgHud.h"

#include "Core/SgGame.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Rendering/RenderingCommon.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Textures/SlateShaderResource.h"

namespace
{
	/**
	 * Gathers shapes into one batch of triangles until text has to go on top of them.
	 * Slate does not smooth the edges of custom triangles, so every shape gets a rim one pixel wide that fades out.
	 */
	class FSgInk
	{
	public:
		FSgInk(FSlateWindowElementList& InElements, const FGeometry& Geometry, float InUnit, int32& InLayer)
			: Elements(InElements)
			, Transform(Geometry.GetAccumulatedRenderTransform())
			, Layer(InLayer)
			, Unit(InUnit)
			, Pixel(1.0f / FMath::Max(InUnit * Geometry.Scale, 0.01f))
		{
			const FSlateBrush* Brush = FCoreStyle::Get().GetBrush("GenericWhiteBox");
			Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*Brush);
			if (const FSlateShaderResourceProxy* Proxy = Handle.GetResourceProxy())
			{
				// The middle of the white square, wherever it ended up in the atlas.
				White = FVector2f(Proxy->StartUV) + FVector2f(Proxy->SizeUV) * 0.5f;
			}
		}

		void Lines(const sg::Vec2* Points, int32 Num, float Thickness, const FLinearColor& Colour)
		{
			if (Num < 2)
			{
				return;
			}
			const bool bClosed = Num > 3 && Points[0].x == Points[Num - 1].x && Points[0].y == Points[Num - 1].y;
			const float Inner = FMath::Max((Thickness - Pixel) * 0.5f, 0.0f);
			const float Outer = (Thickness + Pixel) * 0.5f;
			const float Strength = FMath::Min(Thickness / Pixel, 1.0f); // thinner than a pixel: fainter instead

			const uint32 First = Begin(Num * 4);
			for (int32 Index = 0; Index < Num; ++Index)
			{
				const sg::Vec2 Here = Points[Index];
				sg::Vec2 Before = Index > 0 ? Here - Points[Index - 1] : (bClosed ? Here - Points[Num - 2] : Points[1] - Here);
				sg::Vec2 After = Index < Num - 1 ? Points[Index + 1] - Here : (bClosed ? Points[1] - Here : Here - Points[Num - 2]);
				Before = sg::normalize(Before);
				After = sg::normalize(After);
				const sg::Vec2 Side = Mitre(Before, After);
				Vertex(Here + Side * Outer, Colour, 0.0f);
				Vertex(Here + Side * Inner, Colour, Strength);
				Vertex(Here - Side * Inner, Colour, Strength);
				Vertex(Here - Side * Outer, Colour, 0.0f);
			}
			for (int32 Index = 0; Index < Num - 1; ++Index)
			{
				for (uint32 Strip = 0; Strip < 3; ++Strip)
				{
					const uint32 A = First + static_cast<uint32>(Index) * 4 + Strip;
					Quad(A, A + 1, A + 5, A + 4);
				}
			}
		}

		void Triangles(const sg::Vec2* Points, int32 Num, sg::Outline Outline, const FLinearColor& Colour)
		{
			const uint32 First = Begin(Num * 3);
			for (int32 Index = 0; Index < Num; ++Index)
			{
				Vertex(Points[Index], Colour, 1.0f);
				Indices.Add(static_cast<SlateIndex>(First + static_cast<uint32>(Index)));
			}
			if (Outline == sg::Outline::Fan)
			{
				Rim.Reset();
				Rim.Add(Points[0]);
				Rim.Add(Points[1]);
				for (int32 Index = 2; Index < Num; Index += 3)
				{
					Rim.Add(Points[Index]);
				}
				SoftenRim(Colour);
			}
			else if (Outline == sg::Outline::Band)
			{
				for (int32 Index = 0; Index + 5 < Num; Index += 6)
				{
					const sg::Vec2 InA = Points[Index];
					const sg::Vec2 OutA = Points[Index + 1];
					const sg::Vec2 OutB = Points[Index + 2];
					const sg::Vec2 InB = Points[Index + 5];
					const sg::Vec2 AwayA = sg::normalize(OutA - InA) * Pixel;
					const sg::Vec2 AwayB = sg::normalize(OutB - InB) * Pixel;
					SoftEdge(OutA, OutB, OutB + AwayB, OutA + AwayA, Colour);
					SoftEdge(InA, InB, InB - AwayB, InA - AwayA, Colour);
				}
			}
		}

		void Fade(const sg::Vec2& Min, const sg::Vec2& Max, sg::FadeTo To, const FLinearColor& Colour)
		{
			constexpr int32 Steps = 8;
			if (To == sg::FadeTo::Edge)
			{
				constexpr int32 Sides = 40;
				const sg::Vec2 Centre = (Min + Max) * 0.5f;
				const sg::Vec2 Radius = (Max - Min) * 0.5f;
				const uint32 First = Begin((Steps + 1) * (Sides + 1));
				for (int32 Step = 0; Step <= Steps; ++Step)
				{
					const float T = static_cast<float>(Step) / Steps;
					for (int32 SideIndex = 0; SideIndex <= Sides; ++SideIndex)
					{
						const sg::Vec2 Out = sg::dirFromAngle(sg::kTau * static_cast<float>(SideIndex) / Sides);
						Vertex(sg::Vec2(Centre.x + Out.x * Radius.x * T, Centre.y + Out.y * Radius.y * T), Colour, 1.0f - sg::smooth01(T));
					}
				}
				Grid(First, Steps, Sides);
				return;
			}
			const uint32 First = Begin((Steps + 1) * 2);
			for (int32 Step = 0; Step <= Steps; ++Step)
			{
				const float T = static_cast<float>(Step) / Steps;
				const float Weight = 1.0f - sg::smooth01(T);
				const bool bSideways = To == sg::FadeTo::Right || To == sg::FadeTo::Left;
				const float Along = To == sg::FadeTo::Right || To == sg::FadeTo::Down ? T : 1.0f - T;
				if (bSideways)
				{
					const float X = sg::lerpf(Min.x, Max.x, Along);
					Vertex(sg::Vec2(X, Min.y), Colour, Weight);
					Vertex(sg::Vec2(X, Max.y), Colour, Weight);
				}
				else
				{
					const float Y = sg::lerpf(Min.y, Max.y, Along);
					Vertex(sg::Vec2(Min.x, Y), Colour, Weight);
					Vertex(sg::Vec2(Max.x, Y), Colour, Weight);
				}
			}
			Grid(First, Steps, 1);
		}

		/** Hands everything gathered so far to Slate. */
		void Flush()
		{
			if (Indices.Num() > 0)
			{
				FSlateDrawElement::MakeCustomVerts(Elements, Layer, Handle, Vertices, Indices, nullptr, 0, 0);
				++Layer;
			}
			Vertices.Reset();
			Indices.Reset();
		}

	private:
		FSlateWindowElementList& Elements;
		FSlateRenderTransform Transform;
		FSlateResourceHandle Handle;
		FVector2f White = FVector2f(0.5f, 0.5f);
		TArray<FSlateVertex> Vertices;
		TArray<SlateIndex> Indices;
		TArray<sg::Vec2> Rim;
		int32& Layer;
		float Unit;  // one canvas unit in local units
		float Pixel; // one screen pixel in canvas units

		/** Makes room and returns the number of the next vertex. Some platforms count vertices with 16 bits. */
		uint32 Begin(int32 Room)
		{
			if (Vertices.Num() + Room > 60000)
			{
				Flush();
			}
			return static_cast<uint32>(Vertices.Num());
		}

		uint32 Vertex(const sg::Vec2& At, const FLinearColor& Colour, float Strength)
		{
			FLinearColor Shade = Colour;
			Shade.A *= Strength;
			Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(At.x * Unit, At.y * Unit), White, Shade.ToFColor(true)));
			return static_cast<uint32>(Vertices.Num() - 1);
		}

		void Quad(uint32 A, uint32 B, uint32 C, uint32 D)
		{
			for (const uint32 Index : { A, B, C, A, C, D })
			{
				Indices.Add(static_cast<SlateIndex>(Index));
			}
		}

		void Grid(uint32 First, int32 Rows, int32 Columns)
		{
			const uint32 Stride = static_cast<uint32>(Columns) + 1;
			for (uint32 Row = 0; Row < static_cast<uint32>(Rows); ++Row)
			{
				for (uint32 Column = 0; Column < static_cast<uint32>(Columns); ++Column)
				{
					const uint32 A = First + Row * Stride + Column;
					Quad(A, A + 1, A + Stride + 1, A + Stride);
				}
			}
		}

		void SoftEdge(const sg::Vec2& A, const sg::Vec2& B, const sg::Vec2& OutB, const sg::Vec2& OutA, const FLinearColor& Colour)
		{
			const uint32 First = Vertex(A, Colour, 1.0f);
			Vertex(B, Colour, 1.0f);
			Vertex(OutB, Colour, 0.0f);
			Vertex(OutA, Colour, 0.0f);
			Quad(First, First + 1, First + 2, First + 3);
		}

		/** Which way to push a corner so that both of its edges move by one unit. Very sharp corners are cut short. */
		static sg::Vec2 Mitre(const sg::Vec2& Before, const sg::Vec2& After)
		{
			const sg::Vec2 NormalBefore(-Before.y, Before.x);
			const sg::Vec2 NormalAfter(-After.y, After.x);
			const sg::Vec2 Sum = NormalBefore + NormalAfter;
			if (sg::length(Sum) < 0.01f)
			{
				return NormalBefore;
			}
			const sg::Vec2 Middle = sg::normalize(Sum);
			return Middle * (1.0f / FMath::Max(sg::dot(Middle, NormalBefore), 0.5f));
		}

		/** Fades out around the convex outline in Rim. */
		void SoftenRim(const FLinearColor& Colour)
		{
			const int32 Num = Rim.Num();
			float Area = 0.0f;
			for (int32 Index = 0; Index < Num; ++Index)
			{
				const sg::Vec2 A = Rim[Index];
				const sg::Vec2 B = Rim[(Index + 1) % Num];
				Area += A.x * B.y - A.y * B.x;
			}
			const float Outwards = Area > 0.0f ? -Pixel : Pixel;
			const uint32 First = static_cast<uint32>(Vertices.Num());
			for (int32 Index = 0; Index < Num; ++Index)
			{
				const sg::Vec2 Here = Rim[Index];
				const sg::Vec2 Before = sg::normalize(Here - Rim[(Index + Num - 1) % Num]);
				const sg::Vec2 After = sg::normalize(Rim[(Index + 1) % Num] - Here);
				Vertex(Here, Colour, 1.0f);
				Vertex(Here + Mitre(Before, After) * Outwards, Colour, 0.0f);
			}
			for (uint32 Index = 0; Index < static_cast<uint32>(Num); ++Index)
			{
				const uint32 A = First + Index * 2;
				const uint32 B = First + (Index + 1) % static_cast<uint32>(Num) * 2;
				Quad(A, B, B + 1, A + 1);
			}
		}
	};

	/** From the anchor of a text, the middle of its em square, down to the baseline: a share of the font size. */
	constexpr float BaselineDrop[] = { 0.2942f, 0.2942f, 0.2942f, 0.2769f, 0.3f };
}

void SSgHud::Construct(const FArguments& InArgs, TSharedPtr<sg::Game> InGame)
{
	Game = MoveTemp(InGame);
	const FString Folder = FPaths::ProjectContentDir() / TEXT("Fonts");
	const TCHAR* const Files[FontCount] =
	{
		TEXT("B612-Regular.ttf"),
		TEXT("B612-Bold.ttf"),
		TEXT("B612Mono-Regular.ttf"),
		TEXT("Marcellus-Regular.ttf"),
		TEXT("AlegreyaSans-Medium.ttf")
	};
	for (int32 Index = 0; Index < FontCount; ++Index)
	{
		Fonts[Index] = FSlateFontInfo(MakeShared<FStandaloneCompositeFont>(NAME_None, Folder / Files[Index], EFontHinting::Default, EFontLoadingPolicy::LazyLoad), 16.0f);
	}
	// The picture changes every frame.
	ForceVolatile(true);
}

FVector2D SSgHud::ComputeDesiredSize(float LayoutScaleMultiplier) const
{
	return FVector2D(1920.0, 1080.0);
}

int32 SSgHud::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	if (!Game.IsValid())
	{
		return LayerId;
	}
	const sg::DrawList& List = Game->ui;
	const float Unit = static_cast<float>(AllottedGeometry.GetLocalSize().X) / FMath::Max(List.width, 1.0f);
	const float Scale = AllottedGeometry.Scale;
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();

	int32 Layer = LayerId;
	bool bTextOnTop = false; // the current layer holds text, which later shapes have to cover
	FSgInk Ink(OutDrawElements, AllottedGeometry, Unit, Layer);

	for (const sg::DrawCmd& Command : List.cmds)
	{
		const FLinearColor Colour(Command.r, Command.g, Command.b, Command.a);
		const sg::DrawType Type = static_cast<sg::DrawType>(Command.type);

		if (Type != sg::DrawType::Text)
		{
			if (bTextOnTop)
			{
				Layer += 2; // an outline and its text take one layer each
				bTextOnTop = false;
			}
			const sg::Vec2* Points = List.points.data() + Command.first;
			const int32 Num = static_cast<int32>(Command.count);
			switch (Type)
			{
			case sg::DrawType::Lines:
				Ink.Lines(Points, Num, Command.size, Colour);
				break;
			case sg::DrawType::Triangles:
				Ink.Triangles(Points, Num, static_cast<sg::Outline>(Command.style), Colour);
				break;
			case sg::DrawType::Fade:
				Ink.Fade(Points[0], Points[1], static_cast<sg::FadeTo>(Command.style), Colour);
				break;
			default:
				break;
			}
			continue;
		}

		Ink.Flush();
		bTextOnTop = true;

		const int32 FontIndex = FMath::Clamp(static_cast<int32>(Command.style & 255), 0, FontCount - 1);
		const sg::Align Alignment = static_cast<sg::Align>((Command.style >> 8) & 255);
		const sg::Halo Halo = static_cast<sg::Halo>((Command.style >> 16) & 255);
		const float Em = Command.size * Unit;
		const std::string Text = List.textPool.substr(Command.first, Command.count);
		const FString Words(ANSI_TO_TCHAR(Text.c_str()));

		// Slate sizes fonts in points at 96 dots per inch. Steps of a quarter keep the glyph cache small.
		FSlateFontInfo Font = Fonts[FontIndex];
		Font.Size = FMath::Max(FMath::RoundToFloat(Em * 0.75f * 4.0f) / 4.0f, 1.0f);
		if (Halo != sg::Halo::None)
		{
			const bool bDark = Halo == sg::Halo::Dark;
			const FLinearColor Shade = bDark ? FLinearColor(FColor(11, 24, 30)) : FLinearColor(FColor(236, 224, 200));
			Font.OutlineSettings.OutlineSize = FMath::Max(FMath::RoundToInt(FMath::Max(2.4f, Command.size * 0.15f) * 0.5f * Unit), 1);
			Font.OutlineSettings.OutlineColor = FLinearColor(Shade.R, Shade.G, Shade.B, Command.a * (bDark ? 0.5f * Command.a : 0.8f));
		}

		const auto Measured = Measure->Measure(Words, Font, Scale);
		const FVector2f Size(static_cast<float>(Measured.X) / FMath::Max(Scale, 0.01f), static_cast<float>(Measured.Y) / FMath::Max(Scale, 0.01f));
		const float Ascent = (static_cast<float>(Measure->GetMaxCharacterHeight(Font, Scale)) - FMath::Abs(static_cast<float>(Measure->GetBaseline(Font, Scale)))) / FMath::Max(Scale, 0.01f);
		float X = Command.x * Unit;
		if (Alignment == sg::Align::Center)
		{
			X -= Size.X * 0.5f;
		}
		else if (Alignment == sg::Align::Right)
		{
			X -= Size.X;
		}
		const float Y = Command.y * Unit + BaselineDrop[FontIndex] * Em - Ascent;
		const FPaintGeometry Place = AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(1.0f, FVector2f(X, Y)));
		FSlateDrawElement::MakeText(OutDrawElements, Layer, Place, Words, Font, ESlateDrawEffect::None, Colour);
	}
	Ink.Flush();
	return Layer + 2;
}
