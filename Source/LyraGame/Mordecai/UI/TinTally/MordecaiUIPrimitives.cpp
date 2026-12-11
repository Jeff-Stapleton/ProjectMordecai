// Project Mordecai — shared Tin Tally RoundedBox primitives (US-102)

#include "Mordecai/UI/TinTally/MordecaiUIPrimitives.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiUIPrimitives)

namespace
{
	FSlateBrush Rounded(
		const FLinearColor& Fill,
		const FVector4& Radius,
		const FLinearColor& Outline = FLinearColor::Transparent,
		float OutlineWidth = 0.f,
		bool bHalfHeight = false)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Fill);
		Brush.OutlineSettings = bHalfHeight
			? FSlateBrushOutlineSettings(FSlateColor(Outline), OutlineWidth)
			: FSlateBrushOutlineSettings(Radius, FSlateColor(Outline), OutlineWidth);
		return Brush;
	}

	FMordecaiUIPrimitiveLayer Layer(
		FName Name,
		const FSlateBrush& Brush,
		const FMargin& Padding = FMargin(0.f),
		const FVector2D& Translation = FVector2D::ZeroVector)
	{
		FMordecaiUIPrimitiveLayer Result;
		Result.Name = Name;
		Result.Brush = Brush;
		Result.Padding = Padding;
		Result.Translation = Translation;
		return Result;
	}

	float PrintOffset(EMordecaiUIPrintDepth Depth)
	{
		return Depth == EMordecaiUIPrintDepth::Menu ? 6.f : 4.f;
	}

	FLinearColor PrintColor(const FMordecaiUIThemeColors& Colors, EMordecaiUITheme Theme)
	{
		FLinearColor Result = Colors.Ink;
		Result.A = Theme == EMordecaiUITheme::HighContrast ? 1.f : 0.55f;
		return Result;
	}

	void MakeHalfHeight(FMordecaiUIPrimitiveSpec& Spec)
	{
		for (FMordecaiUIPrimitiveLayer& PrimitiveLayer : Spec.Layers)
		{
			PrimitiveLayer.Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
			PrimitiveLayer.Brush.OutlineSettings.CornerRadii = FVector4::Zero();
		}
	}

	FMargin ResolveSlotPadding(const FMordecaiUIPrimitiveLayer& PrimitiveLayer)
	{
		FMargin SlotPadding = PrimitiveLayer.Padding;
		if (PrimitiveLayer.HorizontalAlignment == HAlign_Left && PrimitiveLayer.DesiredSize.X > 0.f)
		{
			SlotPadding.Left += PrimitiveLayer.Center.X - PrimitiveLayer.DesiredSize.X * 0.5f;
		}
		if (PrimitiveLayer.VerticalAlignment == VAlign_Top && PrimitiveLayer.DesiredSize.Y > 0.f)
		{
			SlotPadding.Top += PrimitiveLayer.Center.Y - PrimitiveLayer.DesiredSize.Y * 0.5f;
		}
		return SlotPadding;
	}

	UBorder* FindNamedLayerBorder(UOverlay* Overlay, FName LayerName, UWidget*& OutOverlayChild)
	{
		OutOverlayChild = nullptr;
		if (!Overlay)
		{
			return nullptr;
		}

		const FString NameSuffix = FString::Printf(TEXT("_%s"), *LayerName.ToString());
		for (int32 Index = 0; Index < Overlay->GetChildrenCount(); ++Index)
		{
			UWidget* OverlayChild = Overlay->GetChildAt(Index);
			UBorder* Border = Cast<UBorder>(OverlayChild);
			if (USizeBox* SizeBox = Cast<USizeBox>(OverlayChild))
			{
				Border = SizeBox->GetChildrenCount() > 0 ? Cast<UBorder>(SizeBox->GetChildAt(0)) : nullptr;
			}
			if (Border && Border->GetName().EndsWith(NameSuffix))
			{
				OutOverlayChild = OverlayChild;
				return Border;
			}
		}
		return nullptr;
	}
}

FMordecaiUIPrimitiveSpec FMordecaiUIPrimitiveBuilder::Plate(
	const FMordecaiUIThemeColors& Colors,
	EMordecaiUIPrintDepth PrintDepth)
{
	return Plate(Colors, PrintDepth, EMordecaiUITheme::Diorama);
}

FMordecaiUIPrimitiveSpec FMordecaiUIPrimitiveBuilder::Plate(
	const FMordecaiUIThemeColors& Colors,
	EMordecaiUIPrintDepth PrintDepth,
	EMordecaiUITheme Theme)
{
	const bool bHighContrast = Theme == EMordecaiUITheme::HighContrast;
	const float GeometryShift = bHighContrast ? 1.f : 0.f;
	FMordecaiUIPrimitiveSpec Spec;
	Spec.OuterOutlineWidth = bHighContrast ? 4.f : 3.f;
	Spec.InnerStrokeWidth = 2.f;
	Spec.Layers = {
		Layer(TEXT("Print"), Rounded(PrintColor(Colors, Theme), FVector4(15.f + GeometryShift)), FMargin(0.f),
			FVector2D(0.f, PrintOffset(PrintDepth))),
		Layer(TEXT("Outline"), Rounded(Colors.Ink, FVector4(15.f + GeometryShift))),
		Layer(TEXT("RimShade"), Rounded(Colors.RimShade, FVector4(12.f)), FMargin(3.f + GeometryShift)),
		Layer(TEXT("Rim"), Rounded(Colors.Rim, FVector4(12.f)),
			FMargin(3.f + GeometryShift, 3.f + GeometryShift, 5.f + GeometryShift, 5.f + GeometryShift)),
		Layer(TEXT("Fill"), Rounded(Colors.Plate, FVector4(10.f)), FMargin(5.f + GeometryShift))
	};
	return Spec;
}

FMordecaiUIPrimitiveSpec FMordecaiUIPrimitiveBuilder::Pill(
	const FMordecaiUIThemeColors& Colors,
	EMordecaiUIPrintDepth PrintDepth)
{
	return Pill(Colors, PrintDepth, EMordecaiUITheme::Diorama);
}

FMordecaiUIPrimitiveSpec FMordecaiUIPrimitiveBuilder::Pill(
	const FMordecaiUIThemeColors& Colors,
	EMordecaiUIPrintDepth PrintDepth,
	EMordecaiUITheme Theme)
{
	FMordecaiUIPrimitiveSpec Spec = Plate(Colors, PrintDepth, Theme);
	MakeHalfHeight(Spec);
	return Spec;
}

FMordecaiUIPrimitiveSpec FMordecaiUIPrimitiveBuilder::Tag(
	const FMordecaiUIThemeColors& Colors,
	EMordecaiUIPrintDepth PrintDepth)
{
	return Tag(Colors, PrintDepth, EMordecaiUITheme::Diorama);
}

FMordecaiUIPrimitiveSpec FMordecaiUIPrimitiveBuilder::Tag(
	const FMordecaiUIThemeColors& Colors,
	EMordecaiUIPrintDepth PrintDepth,
	EMordecaiUITheme Theme)
{
	const bool bHighContrast = Theme == EMordecaiUITheme::HighContrast;
	const float GeometryShift = bHighContrast ? 1.f : 0.f;
	const FVector4 OuterRadius(
		7.f + GeometryShift,
		13.f + GeometryShift,
		13.f + GeometryShift,
		7.f + GeometryShift);
	const FVector4 FaceRadius(4.f, 10.f, 10.f, 4.f);
	FMordecaiUIPrimitiveSpec Spec;
	Spec.OuterOutlineWidth = bHighContrast ? 4.f : 3.f;
	Spec.Layers = {
		Layer(TEXT("Print"), Rounded(PrintColor(Colors, Theme), OuterRadius), FMargin(0.f),
			FVector2D(0.f, PrintOffset(PrintDepth))),
		Layer(TEXT("Outline"), Rounded(Colors.Ink, OuterRadius)),
		Layer(TEXT("Face"), Rounded(Colors.Enamel, FaceRadius), FMargin(3.f + GeometryShift))
	};

	auto AddGrommet = [&Spec, GeometryShift](FName Name, float Size, const FLinearColor& Color)
	{
		FMordecaiUIPrimitiveLayer Grommet =
			Layer(Name, Rounded(Color, FVector4::Zero(), FLinearColor::Transparent, 0.f, true));
		Grommet.DesiredSize = FVector2D(Size);
		Grommet.Center = FVector2D(25.f + GeometryShift, 0.f);
		Grommet.HorizontalAlignment = HAlign_Left;
		Grommet.VerticalAlignment = VAlign_Center;
		Spec.Layers.Add(Grommet);
	};
	AddGrommet(TEXT("GrommetInk"), 22.f, Colors.Ink);
	AddGrommet(TEXT("GrommetShade"), 18.f, Colors.EnamelShade);
	AddGrommet(TEXT("GrommetWell"), 12.f, Colors.Well);
	return Spec;
}

FMordecaiUIPrimitiveSpec FMordecaiUIPrimitiveBuilder::Well(
	const FMordecaiUIThemeColors& Colors,
	bool bBar)
{
	FMordecaiUIPrimitiveSpec Spec;
	Spec.InnerStrokeWidth = 2.f;
	const float Radius = bBar ? 6.f : 8.f;
	Spec.Layers = {
		Layer(TEXT("Well"), Rounded(Colors.Well, FVector4(Radius), Colors.Lip, 2.f))
	};
	return Spec;
}

FMordecaiUIPrimitiveSpec FMordecaiUIPrimitiveBuilder::InsetCardWell(
	const FMordecaiUIThemeColors& Colors)
{
	FMordecaiUIPrimitiveSpec Spec;
	Spec.InnerStrokeWidth = 2.f;
	Spec.Layers = {
		Layer(TEXT("InsetCard"), Rounded(Colors.PlateRaised, FVector4(12.f), Colors.Lip, 2.f))
	};
	return Spec;
}

FMordecaiUIPrimitiveSpec FMordecaiUIPrimitiveBuilder::Keycap(
	const FMordecaiUIThemeColors& Colors,
	EMordecaiKeycapShape Shape)
{
	return Keycap(Colors, Shape, EMordecaiKeycapState::Normal, EMordecaiUITheme::Diorama);
}

FMordecaiUIPrimitiveSpec FMordecaiUIPrimitiveBuilder::Keycap(
	const FMordecaiUIThemeColors& Colors,
	EMordecaiKeycapShape Shape,
	EMordecaiKeycapState State,
	EMordecaiUITheme Theme)
{
	const bool bHighContrast = Theme == EMordecaiUITheme::HighContrast;
	const float OutlineWidth = bHighContrast ? 3.f : 2.f;

	if (State == EMordecaiKeycapState::Unbound)
	{
		FMordecaiUIPrimitiveSpec Spec;
		Spec.OuterOutlineWidth = OutlineWidth;
		FLinearColor WellTint = Colors.Well;
		WellTint.A = bHighContrast ? 0.55f : 0.35f;
		const FLinearColor DashColor = bHighContrast ? Colors.Text : Colors.TextMuted;
		const float DashThickness = bHighContrast ? 3.f : 2.f;

		Spec.Layers.Add(Layer(TEXT("UnboundWell"), Rounded(WellTint, FVector4(8.f))));

		auto AddDash = [&Spec, DashColor](
			FName Name,
			FVector2D Size,
			EHorizontalAlignment HAlign,
			EVerticalAlignment VAlign,
			FMargin Padding)
		{
			FMordecaiUIPrimitiveLayer Dash = Layer(
				Name,
				Rounded(DashColor, FVector4(1.f)),
				Padding);
			Dash.DesiredSize = Size;
			Dash.HorizontalAlignment = HAlign;
			Dash.VerticalAlignment = VAlign;
			Spec.Layers.Add(Dash);
		};

		// Eight perimeter dash segments render an explicit dashed outline so
		// unbound slots can never be mistaken for a usable keycap.
		const FVector2D HDash(8.f, DashThickness);
		const FVector2D VDash(DashThickness, 8.f);
		AddDash(TEXT("DashTopLeft"), HDash, HAlign_Left, VAlign_Top, FMargin(4.f, 1.f, 0.f, 0.f));
		AddDash(TEXT("DashTopRight"), HDash, HAlign_Right, VAlign_Top, FMargin(0.f, 1.f, 4.f, 0.f));
		AddDash(TEXT("DashBottomLeft"), HDash, HAlign_Left, VAlign_Bottom, FMargin(4.f, 0.f, 0.f, 1.f));
		AddDash(TEXT("DashBottomRight"), HDash, HAlign_Right, VAlign_Bottom, FMargin(0.f, 0.f, 4.f, 1.f));
		AddDash(TEXT("DashLeftTop"), VDash, HAlign_Left, VAlign_Top, FMargin(1.f, 5.f, 0.f, 0.f));
		AddDash(TEXT("DashLeftBottom"), VDash, HAlign_Left, VAlign_Bottom, FMargin(1.f, 0.f, 0.f, 5.f));
		AddDash(TEXT("DashRightTop"), VDash, HAlign_Right, VAlign_Top, FMargin(0.f, 5.f, 1.f, 0.f));
		AddDash(TEXT("DashRightBottom"), VDash, HAlign_Right, VAlign_Bottom, FMargin(0.f, 0.f, 1.f, 5.f));
		return Spec;
	}

	const bool bHalfHeight = (Shape == EMordecaiKeycapShape::Round || Shape == EMordecaiKeycapShape::Pill);
	// Mouse keycap is a rounded square (radius 8 outer / 6 inner per Keycap/README.md:16), not a near-circle.
	// Keep Square on FVector4(8.f)/FVector4(6.f) so ST_Tally_Keycap.uasset and US-102 primitive tests remain bit-identical.
	const FVector4 OuterRadius = (Shape == EMordecaiKeycapShape::Mouse)
		? FVector4(8.f, 8.f, 8.f, 8.f)
		: FVector4(8.f);
	const FVector4 InnerRadius = (Shape == EMordecaiKeycapShape::Mouse)
		? FVector4(6.f, 6.f, 6.f, 6.f)
		: FVector4(6.f);

	FLinearColor LipFill = Colors.EnamelShade;
	FLinearColor OutlineColor = Colors.Ink;
	FLinearColor FaceFill = Colors.Enamel;
	FMargin FacePadding(OutlineWidth, OutlineWidth, OutlineWidth, OutlineWidth + 4.f);

	if (State == EMordecaiKeycapState::Pressed)
	{
		// Pressing drops the cap face 2 px toward the base and shrinks the lip.
		FacePadding = FMargin(OutlineWidth, OutlineWidth + 2.f, OutlineWidth, OutlineWidth + 2.f);
	}
	else if (State == EMordecaiKeycapState::Disabled)
	{
		LipFill = Colors.Well;
		OutlineColor = Colors.TextMuted;
		FaceFill = Colors.PlateRaised;
		FacePadding = FMargin(OutlineWidth, OutlineWidth, OutlineWidth, OutlineWidth + 3.f);
	}

	FMordecaiUIPrimitiveSpec Spec;
	Spec.OuterOutlineWidth = OutlineWidth;
	Spec.Layers = {
		Layer(TEXT("Lip"), Rounded(LipFill, OuterRadius, OutlineColor, OutlineWidth, bHalfHeight)),
		Layer(TEXT("Face"), Rounded(FaceFill, InnerRadius, FLinearColor::Transparent, 0.f, bHalfHeight),
			FacePadding)
	};
	return Spec;
}

FMordecaiUIPrimitiveSpec FMordecaiUIPrimitiveBuilder::Focus(
	const FMordecaiUIThemeColors& Colors,
	float PieceRadius,
	EMordecaiUITheme Theme)
{
	return Focus(Colors, PieceRadius, Theme, EMordecaiUIFocusVariant::Default);
}

FMordecaiUIPrimitiveSpec FMordecaiUIPrimitiveBuilder::Focus(
	const FMordecaiUIThemeColors& Colors,
	float PieceRadius,
	EMordecaiUITheme Theme,
	EMordecaiUIFocusVariant Variant)
{
	FMordecaiUIPrimitiveSpec Spec;
	Spec.FocusStrokeWidth = 3.f;
	Spec.FocusKeylineWidth = 2.f;
	const float PieceOutline = Theme == EMordecaiUITheme::HighContrast ? 4.f : 3.f;
	Spec.FocusOffset = Variant == EMordecaiUIFocusVariant::Border ? 0.f : PieceOutline;
	const float RingRadius = PieceRadius + Spec.FocusOffset + Spec.FocusStrokeWidth;
	const float KeylineRadius = RingRadius + Spec.FocusKeylineWidth;

	if (Variant == EMordecaiUIFocusVariant::FillGap)
	{
		Spec.Layers = {
			Layer(TEXT("Gap"), Rounded(FLinearColor::Transparent,
				FVector4(PieceRadius + Spec.FocusOffset), Colors.Ink, PieceOutline),
				FMargin(Spec.FocusStrokeWidth)),
			Layer(TEXT("Focus"), Rounded(FLinearColor::Transparent,
				FVector4(RingRadius), Colors.Focus, Spec.FocusStrokeWidth))
		};
	}
	else
	{
		Spec.Layers = {
			Layer(TEXT("Keyline"), Rounded(FLinearColor::Transparent,
				FVector4(KeylineRadius), Colors.Ink, Spec.FocusKeylineWidth)),
			Layer(TEXT("Focus"), Rounded(FLinearColor::Transparent,
				FVector4(RingRadius), Colors.Focus, Spec.FocusStrokeWidth),
				FMargin(Spec.FocusKeylineWidth))
		};
	}
	return Spec;
}

UOverlay* FMordecaiUIPrimitiveBuilder::Build(
	UWidgetTree* WidgetTree,
	const FMordecaiUIPrimitiveSpec& Spec,
	FName RootName)
{
	if (!WidgetTree)
	{
		return nullptr;
	}

	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), RootName);
	for (const FMordecaiUIPrimitiveLayer& PrimitiveLayer : Spec.Layers)
	{
		const FName LayerName(*FString::Printf(TEXT("%s_%s"), *RootName.ToString(), *PrimitiveLayer.Name.ToString()));
		UBorder* Border = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), LayerName);
		Border->SetBrush(PrimitiveLayer.Brush);
		Border->SetPadding(FMargin(0.f));
		Border->SetRenderTranslation(PrimitiveLayer.Translation);
		Border->SetVisibility(ESlateVisibility::HitTestInvisible);

		if (!PrimitiveLayer.DesiredSize.IsNearlyZero())
		{
			const FName BoxName(*FString::Printf(TEXT("%s_Box"), *LayerName.ToString()));
			USizeBox* SizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), BoxName);
			if (PrimitiveLayer.DesiredSize.X > 0.f)
			{
				SizeBox->SetWidthOverride(PrimitiveLayer.DesiredSize.X);
			}
			if (PrimitiveLayer.DesiredSize.Y > 0.f)
			{
				SizeBox->SetHeightOverride(PrimitiveLayer.DesiredSize.Y);
			}
			SizeBox->SetVisibility(ESlateVisibility::HitTestInvisible);
			SizeBox->AddChild(Border);
			if (UOverlaySlot* Slot = Root->AddChildToOverlay(SizeBox))
			{
				Slot->SetHorizontalAlignment(PrimitiveLayer.HorizontalAlignment);
				Slot->SetVerticalAlignment(PrimitiveLayer.VerticalAlignment);
				Slot->SetPadding(ResolveSlotPadding(PrimitiveLayer));
			}
		}
		else if (UOverlaySlot* Slot = Root->AddChildToOverlay(Border))
		{
			Slot->SetHorizontalAlignment(PrimitiveLayer.HorizontalAlignment);
			Slot->SetVerticalAlignment(PrimitiveLayer.VerticalAlignment);
			Slot->SetPadding(PrimitiveLayer.Padding);
		}
	}
	return Root;
}

bool FMordecaiUIPrimitiveBuilder::Apply(
	UOverlay* Overlay,
	const FMordecaiUIPrimitiveSpec& Spec)
{
	if (!Overlay)
	{
		return false;
	}

	const FString LayerPrefix = Overlay->GetName() + TEXT("_");
	int32 ExistingPrimitiveLayerCount = 0;
	for (int32 Index = 0; Index < Overlay->GetChildrenCount(); ++Index)
	{
		if (const UWidget* Child = Overlay->GetChildAt(Index);
			Child && Child->GetName().StartsWith(LayerPrefix))
		{
			++ExistingPrimitiveLayerCount;
		}
	}
	if (ExistingPrimitiveLayerCount != Spec.Layers.Num())
	{
		UE_LOG(LogTemp, Warning,
			TEXT("Tin Tally primitive Apply layer mismatch: overlay has %d primitive layers, spec has %d"),
			ExistingPrimitiveLayerCount, Spec.Layers.Num());
		return false;
	}
	for (const FMordecaiUIPrimitiveLayer& PrimitiveLayer : Spec.Layers)
	{
		UWidget* OverlayChild = nullptr;
		if (!FindNamedLayerBorder(Overlay, PrimitiveLayer.Name, OverlayChild))
		{
			UE_LOG(LogTemp, Warning,
				TEXT("Tin Tally primitive Apply layer mismatch: missing named layer %s"),
				*PrimitiveLayer.Name.ToString());
			return false;
		}
	}

	for (const FMordecaiUIPrimitiveLayer& PrimitiveLayer : Spec.Layers)
	{
		UWidget* OverlayChild = nullptr;
		UBorder* Border = FindNamedLayerBorder(Overlay, PrimitiveLayer.Name, OverlayChild);

		Border->SetBrush(PrimitiveLayer.Brush);
		Border->SetPadding(FMargin(0.f));
		Border->SetRenderTranslation(PrimitiveLayer.Translation);
		Border->SetVisibility(ESlateVisibility::HitTestInvisible);

		if (USizeBox* SizeBox = Cast<USizeBox>(OverlayChild))
		{
			if (PrimitiveLayer.DesiredSize.X > 0.f)
			{
				SizeBox->SetWidthOverride(PrimitiveLayer.DesiredSize.X);
			}
			else
			{
				SizeBox->ClearWidthOverride();
			}
			if (PrimitiveLayer.DesiredSize.Y > 0.f)
			{
				SizeBox->SetHeightOverride(PrimitiveLayer.DesiredSize.Y);
			}
			else
			{
				SizeBox->ClearHeightOverride();
			}
		}
		if (UOverlaySlot* Slot = Cast<UOverlaySlot>(OverlayChild->Slot))
		{
			Slot->SetHorizontalAlignment(PrimitiveLayer.HorizontalAlignment);
			Slot->SetVerticalAlignment(PrimitiveLayer.VerticalAlignment);
			Slot->SetPadding(ResolveSlotPadding(PrimitiveLayer));
		}
	}
	return true;
}
