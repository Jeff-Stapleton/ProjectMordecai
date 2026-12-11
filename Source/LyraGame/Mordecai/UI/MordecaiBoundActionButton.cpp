// Project Mordecai — Tin Tally Bound Action Bar Button (US-118 / P6)

#include "Mordecai/UI/MordecaiBoundActionButton.h"

#include "Blueprint/WidgetTree.h"
#include "CommonTextBlock.h"
#include "CommonUITypes.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Engine/DataTable.h"
#include "Input/UIActionBinding.h"
#include "Mordecai/UI/MordecaiFrontEndPrimitives.h"
#include "Mordecai/UI/TinTally/MordecaiKeycapWidget.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeBinding.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeSubsystem.h"
#include "Mordecai/UI/TinTally/MordecaiUITypography.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiBoundActionButton)

namespace
{
	void ResolvePairedSecondaryKeys(
		FName ActionName,
		const FKey& PrimaryKbm,
		const FKey& PrimaryPad,
		FKey& OutSecondaryKbm,
		FKey& OutSecondaryPad)
	{
		OutSecondaryKbm = FKey();
		OutSecondaryPad = FKey();

		if (ActionName == TEXT("FrontEnd_MoveVertical") || PrimaryKbm == EKeys::Up)
		{
			OutSecondaryKbm = EKeys::Down;
			OutSecondaryPad = EKeys::Gamepad_DPad_Down;
		}
		else if (ActionName == TEXT("FrontEnd_MoveHorizontal") || PrimaryKbm == EKeys::Left)
		{
			OutSecondaryKbm = EKeys::Right;
			OutSecondaryPad = EKeys::Gamepad_DPad_Right;
		}
		(void)PrimaryPad;
	}
}

UMordecaiBoundActionButton::UMordecaiBoundActionButton(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(false);
	Style = UMordecaiTransparentButtonStyle::StaticClass();
}

bool UMordecaiBoundActionButton::Initialize()
{
	const bool bInitializedNow = Super::Initialize();
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	ApplyTheme(CurrentTheme, CurrentThemeColors);
	return bInitializedNow;
}

void UMordecaiBoundActionButton::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	ApplyTheme(CurrentTheme, CurrentThemeColors);
}

void UMordecaiBoundActionButton::NativeConstruct()
{
	Super::NativeConstruct();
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
	if (CachedBindingHandle.IsValid())
	{
		RefreshFromBinding(CachedBindingHandle);
	}
}

void UMordecaiBoundActionButton::NativeDestruct()
{
	MordecaiUIThemeBinding::Unbind(BoundThemeSubsystem, ThemeChangedHandle);
	Super::NativeDestruct();
}

void UMordecaiBoundActionButton::SetRepresentedAction(FUIActionBindingHandle InBindingHandle)
{
	CachedBindingHandle = InBindingHandle;
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	Super::SetRepresentedAction(InBindingHandle);
	RefreshFromBinding(InBindingHandle);
}

void UMordecaiBoundActionButton::UpdateInputActionWidget()
{
	Super::UpdateInputActionWidget();
	if (CachedBindingHandle.IsValid())
	{
		RefreshFromBinding(CachedBindingHandle);
	}
}

void UMordecaiBoundActionButton::ConfigureDirectHint(
	FName InActionName,
	const FText& InDisplayLabel,
	FKey InKbmPrimary,
	FKey InPadPrimary,
	FKey InKbmSecondary,
	FKey InPadSecondary)
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}

	RepresentedActionName = InActionName;
	CachedLabel = InDisplayLabel;
	CachedKbmPrimary = InKbmPrimary;
	CachedPadPrimary = InPadPrimary;
	CachedKbmSecondary = InKbmSecondary;
	CachedPadSecondary = InPadSecondary;
	bHasSecondaryKey = InKbmSecondary.IsValid() || InPadSecondary.IsValid();

	if (PrimaryKeycap)
	{
		PrimaryKeycap->SetUseCenteredFrontEndPadding(true);
		PrimaryKeycap->SetKeyBindings(InKbmPrimary, InPadPrimary);
		PrimaryKeycap->ApplyExplicitTheme(CurrentTheme, CurrentThemeColors);
	}

	if (PrimaryKeyBox)
	{
		if (UHorizontalBoxSlot* SlotP = Cast<UHorizontalBoxSlot>(PrimaryKeyBox->Slot))
		{
			// D12: 8px gap between paired directional caps; 10px gap before action label
			SlotP->SetPadding(FMargin(0.f, 0.f, bHasSecondaryKey ? 8.f : 10.f, 0.f));
		}
	}

	if (SecondaryKeyBox && SecondaryKeycap)
	{
		if (bHasSecondaryKey)
		{
			SecondaryKeycap->SetUseCenteredFrontEndPadding(true);
			SecondaryKeycap->SetKeyBindings(InKbmSecondary, InPadSecondary);
			SecondaryKeycap->ApplyExplicitTheme(CurrentTheme, CurrentThemeColors);
			SecondaryKeyBox->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		}
		else
		{
			SecondaryKeyBox->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	if (Text_ActionName)
	{
		Text_ActionName->SetText(InDisplayLabel);
		Text_ActionName->SetColorAndOpacity(FSlateColor(CurrentThemeColors.Text));
	}
}

void UMordecaiBoundActionButton::ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	ApplyTheme(Theme, Colors);
}

void UMordecaiBoundActionButton::BuildDefaultLayout()
{
	if (!WidgetTree)
	{
		return;
	}

	EntryRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("BoundActionEntryRow"));
	WidgetTree->RootWidget = EntryRow;

	PrimaryKeycap = WidgetTree->ConstructWidget<UMordecaiKeycapWidget>(
		UMordecaiKeycapWidget::StaticClass(), TEXT("PrimaryKeycap"));
	PrimaryKeycap->SetUseCenteredFrontEndPadding(true);

	PrimaryKeyBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PrimaryKeyBox"));
	PrimaryKeyBox->SetMinDesiredWidth(32.f);
	PrimaryKeyBox->SetHeightOverride(32.f);
	PrimaryKeyBox->AddChild(PrimaryKeycap);
	if (UHorizontalBoxSlot* SlotP = EntryRow->AddChildToHorizontalBox(PrimaryKeyBox))
	{
		SlotP->SetVerticalAlignment(VAlign_Center);
		SlotP->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
	}

	SecondaryKeycap = WidgetTree->ConstructWidget<UMordecaiKeycapWidget>(
		UMordecaiKeycapWidget::StaticClass(), TEXT("SecondaryKeycap"));
	SecondaryKeycap->SetUseCenteredFrontEndPadding(true);

	SecondaryKeyBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("SecondaryKeyBox"));
	SecondaryKeyBox->SetMinDesiredWidth(32.f);
	SecondaryKeyBox->SetHeightOverride(32.f);
	SecondaryKeyBox->SetVisibility(ESlateVisibility::Collapsed);
	SecondaryKeyBox->AddChild(SecondaryKeycap);
	if (UHorizontalBoxSlot* SlotS = EntryRow->AddChildToHorizontalBox(SecondaryKeyBox))
	{
		SlotS->SetVerticalAlignment(VAlign_Center);
		SlotS->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
	}

	Text_ActionName = WidgetTree->ConstructWidget<UCommonTextBlock>(
		UCommonTextBlock::StaticClass(), TEXT("Text_ActionName"));
	MordecaiUITypography::Apply(Text_ActionName, TEXT("ui_label"));
	Text_ActionName->SetText(CachedLabel);
	if (UHorizontalBoxSlot* SlotT = EntryRow->AddChildToHorizontalBox(Text_ActionName))
	{
		SlotT->SetVerticalAlignment(VAlign_Center);
	}
}

void UMordecaiBoundActionButton::ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	CurrentTheme = Theme;
	CurrentThemeColors = Colors;
	if (PrimaryKeycap)
	{
		PrimaryKeycap->ApplyExplicitTheme(Theme, Colors);
	}
	if (SecondaryKeycap)
	{
		SecondaryKeycap->ApplyExplicitTheme(Theme, Colors);
	}
	if (Text_ActionName)
	{
		Text_ActionName->SetColorAndOpacity(FSlateColor(Colors.Text));
	}
}

void UMordecaiBoundActionButton::RefreshFromBinding(FUIActionBindingHandle InBindingHandle)
{
	const TSharedPtr<FUIActionBinding> Binding = FUIActionBinding::FindBinding(InBindingHandle);
	if (!Binding.IsValid())
	{
		return;
	}

	FKey KbmPrimary = CachedKbmPrimary;
	FKey PadPrimary = CachedPadPrimary;
	if (IsValid(Binding->LegacyActionTableRow.DataTable))
	{
		if (const FCommonInputActionDataBase* LegacyData = Binding->GetLegacyInputActionData())
		{
			KbmPrimary = LegacyData->GetInputTypeInfo(ECommonInputType::MouseAndKeyboard, NAME_None).GetKey();
			PadPrimary = LegacyData->GetDefaultGamepadInputTypeInfo().GetKey();
		}
	}

	FKey KbmSecondary = CachedKbmSecondary;
	FKey PadSecondary = CachedPadSecondary;
	if (KbmPrimary.IsValid() || PadPrimary.IsValid())
	{
		ResolvePairedSecondaryKeys(Binding->ActionName, KbmPrimary, PadPrimary, KbmSecondary, PadSecondary);
	}

	const FText ActionLabel = InBindingHandle.GetDisplayName().IsEmpty()
		? CachedLabel
		: InBindingHandle.GetDisplayName();

	ConfigureDirectHint(
		Binding->ActionName,
		ActionLabel,
		KbmPrimary,
		PadPrimary,
		KbmSecondary,
		PadSecondary);
}
