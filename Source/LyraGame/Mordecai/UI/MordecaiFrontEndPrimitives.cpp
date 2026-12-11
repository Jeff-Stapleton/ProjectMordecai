// Project Mordecai — Shared Tin Tally Front-End Primitives (US-112)

#include "Mordecai/UI/MordecaiFrontEndPrimitives.h"

#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiFrontEndPrimitives)

UMordecaiTransparentButtonStyle::UMordecaiTransparentButtonStyle()
{
	FSlateBrush Empty;
	Empty.DrawAs = ESlateBrushDrawType::NoDrawType;
	Empty.TintColor = FSlateColor(FLinearColor::Transparent);

	bSingleMaterial = false;
	NormalBase = Empty;
	NormalHovered = Empty;
	NormalPressed = Empty;
	SelectedBase = Empty;
	SelectedHovered = Empty;
	SelectedPressed = Empty;
	Disabled = Empty;
	ButtonPadding = FMargin(0.f);
	CustomPadding = FMargin(0.f);
	MinWidth = 0;
	MinHeight = 0;
}

class SMordecaiDashedLine : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SMordecaiDashedLine)
		: _Shape(EMordecaiDashShape::HorizontalLine)
		, _Color(FLinearColor::White)
		, _Thickness(2.f)
		, _DashLength(6.f)
		, _GapLength(5.f)
		, _CornerInset(0.f)
	{}
		SLATE_ARGUMENT(EMordecaiDashShape, Shape)
		SLATE_ARGUMENT(FLinearColor, Color)
		SLATE_ARGUMENT(float, Thickness)
		SLATE_ARGUMENT(float, DashLength)
		SLATE_ARGUMENT(float, GapLength)
		SLATE_ARGUMENT(float, CornerInset)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		Shape = InArgs._Shape;
		Color = InArgs._Color;
		Thickness = FMath::Max(1.f, InArgs._Thickness);
		DashLength = FMath::Max(1.f, InArgs._DashLength);
		GapLength = FMath::Max(1.f, InArgs._GapLength);
		CornerInset = FMath::Max(0.f, InArgs._CornerInset);
		SetVisibility(EVisibility::HitTestInvisible);
	}

	void UpdateParams(
		EMordecaiDashShape InShape,
		const FLinearColor& InColor,
		float InThickness,
		float InDashLength,
		float InGapLength,
		float InCornerInset)
	{
		Shape = InShape;
		Color = InColor;
		Thickness = FMath::Max(1.f, InThickness);
		DashLength = FMath::Max(1.f, InDashLength);
		GapLength = FMath::Max(1.f, InGapLength);
		CornerInset = FMath::Max(0.f, InCornerInset);
		Invalidate(EInvalidateWidgetReason::Paint);
	}

	void SetColor(const FLinearColor& InColor)
	{
		Color = InColor;
		Invalidate(EInvalidateWidgetReason::Paint);
	}

	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override
	{
		switch (Shape)
		{
		case EMordecaiDashShape::VerticalLine:
			return FVector2D(Thickness, 48.f);
		case EMordecaiDashShape::BoxBorder:
			return FVector2D(32.f, 32.f);
		case EMordecaiDashShape::HorizontalLine:
		default:
			return FVector2D(48.f, Thickness);
		}
	}

	virtual int32 OnPaint(
		const FPaintArgs& Args,
		const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled) const override
	{
		const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
		if (!WhiteBrush || Color.A <= 0.f)
		{
			return LayerId;
		}

		const FVector2f LocalSize = AllottedGeometry.GetLocalSize();
		const float Step = DashLength + GapLength;
		const FLinearColor DrawTint = Color * InWidgetStyle.GetColorAndOpacityTint();

		auto DrawHorizontalSpan = [&](float X0, float X1, float Y)
		{
			for (float X = X0; X < X1; X += Step)
			{
				const float SegW = FMath::Min(DashLength, X1 - X);
				if (SegW <= 0.5f)
				{
					break;
				}
				FSlateDrawElement::MakeBox(
					OutDrawElements,
					LayerId,
					AllottedGeometry.ToPaintGeometry(FVector2f(SegW, Thickness), FSlateLayoutTransform(FVector2f(X, Y))),
					WhiteBrush,
					ESlateDrawEffect::None,
					DrawTint);
			}
		};

		auto DrawVerticalSpan = [&](float X, float Y0, float Y1)
		{
			for (float Y = Y0; Y < Y1; Y += Step)
			{
				const float SegH = FMath::Min(DashLength, Y1 - Y);
				if (SegH <= 0.5f)
				{
					break;
				}
				FSlateDrawElement::MakeBox(
					OutDrawElements,
					LayerId,
					AllottedGeometry.ToPaintGeometry(FVector2f(Thickness, SegH), FSlateLayoutTransform(FVector2f(X, Y))),
					WhiteBrush,
					ESlateDrawEffect::None,
					DrawTint);
			}
		};

		switch (Shape)
		{
		case EMordecaiDashShape::HorizontalLine:
		{
			const float Y = FMath::Max(0.f, (LocalSize.Y - Thickness) * 0.5f);
			DrawHorizontalSpan(CornerInset, FMath::Max(CornerInset, LocalSize.X - CornerInset), Y);
			break;
		}
		case EMordecaiDashShape::VerticalLine:
		{
			const float X = FMath::Max(0.f, (LocalSize.X - Thickness) * 0.5f);
			DrawVerticalSpan(X, CornerInset, FMath::Max(CornerInset, LocalSize.Y - CornerInset));
			break;
		}
		case EMordecaiDashShape::BoxBorder:
		{
			const float Inset = CornerInset;
			const float XMax = FMath::Max(Inset, LocalSize.X - Inset);
			const float YMax = FMath::Max(Inset, LocalSize.Y - Inset);
			DrawHorizontalSpan(Inset, XMax, 0.f);
			DrawHorizontalSpan(Inset, XMax, FMath::Max(0.f, LocalSize.Y - Thickness));
			DrawVerticalSpan(0.f, Inset, YMax);
			DrawVerticalSpan(FMath::Max(0.f, LocalSize.X - Thickness), Inset, YMax);
			break;
		}
		}

		return LayerId + 1;
	}

private:
	EMordecaiDashShape Shape = EMordecaiDashShape::HorizontalLine;
	FLinearColor Color = FLinearColor::White;
	float Thickness = 2.f;
	float DashLength = 6.f;
	float GapLength = 5.f;
	float CornerInset = 0.f;
};

void UMordecaiDashedLineWidget::ConfigureDash(
	EMordecaiDashShape InShape,
	const FLinearColor& InColor,
	float InThickness,
	float InDashLength,
	float InGapLength,
	float InCornerInset)
{
	Shape = InShape;
	DashColor = InColor;
	Thickness = InThickness;
	DashLength = InDashLength;
	GapLength = InGapLength;
	CornerInset = InCornerInset;
	if (MyDashedSlate.IsValid())
	{
		MyDashedSlate->UpdateParams(Shape, DashColor, Thickness, DashLength, GapLength, CornerInset);
	}
}

void UMordecaiDashedLineWidget::SetDashColor(const FLinearColor& InColor)
{
	DashColor = InColor;
	if (MyDashedSlate.IsValid())
	{
		MyDashedSlate->SetColor(DashColor);
	}
}

void UMordecaiDashedLineWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	MyDashedSlate.Reset();
}

TSharedRef<SWidget> UMordecaiDashedLineWidget::RebuildWidget()
{
	MyDashedSlate = SNew(SMordecaiDashedLine)
		.Shape(Shape)
		.Color(DashColor)
		.Thickness(Thickness)
		.DashLength(DashLength)
		.GapLength(GapLength)
		.CornerInset(CornerInset);
	return MyDashedSlate.ToSharedRef();
}
