// Project Mordecai — Tin Tally Dialog Button (US-109)

#include "Mordecai/UI/MordecaiDialogButton.h"
#include "Blueprint/WidgetTree.h"
#include "CommonTextBlock.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "InputCoreTypes.h"
#include "Mordecai/UI/TinTally/MordecaiKeycapWidget.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeBinding.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeSubsystem.h"
#include "Mordecai/UI/TinTally/MordecaiUITypography.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiDialogButton)

namespace
{
	FSlateBrush MakeDialogButtonBrush(
		const FLinearColor& Fill,
		float Radius,
		const FLinearColor& Outline,
		float OutlineWidth)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Fill);
		Brush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(Radius), FSlateColor(Outline), OutlineWidth);
		return Brush;
	}
}

UMordecaiDialogButton::UMordecaiDialogButton(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
}

void UMordecaiDialogButton::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}

	MordecaiUIThemeBinding::Bind(
		this,
		BoundThemeSubsystem,
		ThemeChangedHandle,
		this,
		&ThisClass::ApplyTheme);
}

void UMordecaiDialogButton::NativeConstruct()
{
	Super::NativeConstruct();
	MordecaiUIThemeBinding::Bind(
		this,
		BoundThemeSubsystem,
		ThemeChangedHandle,
		this,
		&ThisClass::ApplyTheme);
	RefreshVisualState();
}

void UMordecaiDialogButton::NativeDestruct()
{
	MordecaiUIThemeBinding::Unbind(BoundThemeSubsystem, ThemeChangedHandle);
	Super::NativeDestruct();
}

void UMordecaiDialogButton::NativeOnHovered()
{
	Super::NativeOnHovered();
	RefreshVisualState();
}

void UMordecaiDialogButton::NativeOnUnhovered()
{
	Super::NativeOnUnhovered();
	RefreshVisualState();
}

void UMordecaiDialogButton::NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnAddedToFocusPath(InFocusEvent);
	bHasKeyboardFocus = true;
	RefreshVisualState();
}

void UMordecaiDialogButton::NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnRemovedFromFocusPath(InFocusEvent);
	bHasKeyboardFocus = false;
	RefreshVisualState();
}

void UMordecaiDialogButton::BuildDefaultLayout()
{
	FocusRingBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("FocusRingBorder"));
	FocusRingBorder->SetPadding(FMargin(3.f));
	WidgetTree->RootWidget = FocusRingBorder;

	USizeBox* MinSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ButtonMinSize"));
	MinSize->SetMinDesiredWidth(132.f);
	MinSize->SetMinDesiredHeight(48.f);
	FocusRingBorder->SetContent(MinSize);

	ButtonFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ButtonFrame"));
	ButtonFrame->SetPadding(FMargin(20.f, 10.f, 20.f, 10.f));
	ButtonFrame->SetHorizontalAlignment(HAlign_Center);
	ButtonFrame->SetVerticalAlignment(VAlign_Center);
	MinSize->SetContent(ButtonFrame);

	ContentRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ContentRow"));
	ButtonFrame->SetContent(ContentRow);

	LeadingKeycap = WidgetTree->ConstructWidget<UMordecaiKeycapWidget>(UMordecaiKeycapWidget::StaticClass(), TEXT("LeadingKeycap"));
	LeadingKeycap->SetKeyBindings(EKeys::Escape, EKeys::Gamepad_FaceButton_Right);
	LeadingKeycap->SetVisibility(bShowLeadingBackKeycap ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (UHorizontalBoxSlot* CapSlot = ContentRow->AddChildToHorizontalBox(LeadingKeycap))
	{
		CapSlot->SetVerticalAlignment(VAlign_Center);
		CapSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
	}

	ButtonLabel = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("ButtonLabel"));
	ButtonLabel->SetJustification(ETextJustify::Center);
	MordecaiUITypography::Apply(ButtonLabel, TEXT("ui_label"));
	ButtonLabel->SetText(CachedLabelText);
	if (UHorizontalBoxSlot* LabelSlot = ContentRow->AddChildToHorizontalBox(ButtonLabel))
	{
		LabelSlot->SetVerticalAlignment(VAlign_Center);
	}

	RefreshVisualState();
}

void UMordecaiDialogButton::SetButtonText(const FText& InText)
{
	CachedLabelText = InText;
	if (ButtonLabel)
	{
		ButtonLabel->SetText(InText);
	}
}

FText UMordecaiDialogButton::GetButtonText() const
{
	if (ButtonLabel)
	{
		return ButtonLabel->GetText();
	}
	return CachedLabelText;
}

void UMordecaiDialogButton::SetPrimaryStyle(bool bInIsPrimary)
{
	bIsPrimaryStyle = bInIsPrimary;
	RefreshVisualState();
}

void UMordecaiDialogButton::SetLeadingBackKeycapVisible(bool bVisible)
{
	bShowLeadingBackKeycap = bVisible;
	if (LeadingKeycap)
	{
		LeadingKeycap->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UMordecaiDialogButton::ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	ApplyTheme(Theme, Colors);
}

void UMordecaiDialogButton::ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	CurrentTheme = Theme;
	CurrentThemeColors = Colors;
	if (LeadingKeycap)
	{
		LeadingKeycap->ApplyExplicitTheme(Theme, Colors);
	}
	RefreshVisualState();
}

void UMordecaiDialogButton::RefreshVisualState()
{
	const float OutlineW = CurrentTheme == EMordecaiUITheme::HighContrast ? 3.f : 2.f;

	if (FocusRingBorder)
	{
		const bool bShowFocus = bHasKeyboardFocus || IsHovered();
		FocusRingBorder->SetBrush(MakeDialogButtonBrush(
			FLinearColor::Transparent,
			11.f,
			bShowFocus ? CurrentThemeColors.Focus : FLinearColor::Transparent,
			bShowFocus ? 3.f : 0.f));
	}

	if (ButtonFrame)
	{
		const FLinearColor Fill = bIsPrimaryStyle
			? CurrentThemeColors.Enamel
			: CurrentThemeColors.PlateRaised;
		const FLinearColor Outline = bIsPrimaryStyle
			? CurrentThemeColors.Ink
			: CurrentThemeColors.Lip;
		ButtonFrame->SetBrush(MakeDialogButtonBrush(Fill, 8.f, Outline, bIsPrimaryStyle ? (OutlineW + 1.f) : OutlineW));
	}

	if (ButtonLabel)
	{
		const FLinearColor LabelColor = bIsPrimaryStyle
			? CurrentThemeColors.Ink
			: CurrentThemeColors.Text;
		ButtonLabel->SetColorAndOpacity(FSlateColor(LabelColor));
	}
}
