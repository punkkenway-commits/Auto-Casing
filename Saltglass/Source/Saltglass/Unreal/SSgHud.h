// Replays the 2D draw list of the core (instruments and menus) with Slate.
#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Widgets/SLeafWidget.h"

namespace sg
{
	class Game;
}

class SSgHud : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SSgHud)
	{
	}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, TSharedPtr<sg::Game> InGame);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

protected:
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;

private:
	static constexpr int32 FontCount = 5; // as in sg::Font

	TSharedPtr<sg::Game> Game;
	FSlateFontInfo Fonts[FontCount];
};
