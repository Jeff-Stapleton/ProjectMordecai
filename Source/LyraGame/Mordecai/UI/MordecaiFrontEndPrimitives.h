// Project Mordecai — Shared Tin Tally Front-End Primitives (US-112)

#pragma once

#include "CoreMinimal.h"
#include "CommonButtonBase.h"
#include "Components/Widget.h"

#include "MordecaiFrontEndPrimitives.generated.h"

class SMordecaiDashedLine;

/**
 * Fully transparent UCommonButtonStyle with zero padding so custom Tin Tally buttons
 * (UMordecaiMenuTagButton, UMordecaiExpeditionCard) never inherit Slate's grey default button slab.
 */
UCLASS()
class LYRAGAME_API UMordecaiTransparentButtonStyle : public UCommonButtonStyle
{
	GENERATED_BODY()

public:
	UMordecaiTransparentButtonStyle();
};

UENUM(BlueprintType)
enum class EMordecaiDashShape : uint8
{
	HorizontalLine,
	VerticalLine,
	BoxBorder
};

/**
 * Lightweight Slate-drawn dashed line or 4-sided dashed border for Tin Tally tag perforations
 * and locked-slot dashed lip frames (ExpeditionSelect/TitleScreen README).
 */
UCLASS()
class LYRAGAME_API UMordecaiDashedLineWidget : public UWidget
{
	GENERATED_BODY()

public:
	void ConfigureDash(
		EMordecaiDashShape InShape,
		const FLinearColor& InColor,
		float InThickness = 2.f,
		float InDashLength = 6.f,
		float InGapLength = 5.f,
		float InCornerInset = 0.f);

	void SetDashColor(const FLinearColor& InColor);

	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	EMordecaiDashShape Shape = EMordecaiDashShape::HorizontalLine;
	FLinearColor DashColor = FLinearColor::White;
	float Thickness = 2.f;
	float DashLength = 6.f;
	float GapLength = 5.f;
	float CornerInset = 0.f;

	TSharedPtr<SMordecaiDashedLine> MyDashedSlate;
};
