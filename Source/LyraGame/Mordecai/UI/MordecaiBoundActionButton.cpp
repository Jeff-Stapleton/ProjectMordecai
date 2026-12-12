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
	// Read paired directional secondary keycaps from the sibling bound action row in the same DataTable
	// (e.g. FrontEnd_MoveVertical -> FrontEnd_MoveDown, FrontEnd_MoveHorizontal -> FrontEnd_MoveRight),
	// falling back to matching any bound sibling row with the same DisplayName and NavBarPriority + 1.
	void ResolvePairedSecondaryKeysFromBoundRows(
		const FUIActionBinding& Binding,
		FKey& OutSecondaryKbm,
		FKey& OutSecondaryPad)
	{
		OutSecondaryKbm = FKey();
		OutSecondaryPad = FKey();

		const UDataTable* ActionTable = Binding.LegacyActionTableRow.DataTable;
		if (!IsValid(ActionTable))
		{
			return;
		}

		const FCommonInputActionDataBase* PrimaryData = Binding.GetLegacyInputActionData();
		if (!PrimaryData)
		{
			return;
		}

		const FName EffectiveRowName = !Binding.LegacyActionTableRow.RowName.IsNone()
			? Binding.LegacyActionTableRow.RowName
			: Binding.ActionName;

		FName PairedRowName = NAME_None;
		if (EffectiveRowName == TEXT("FrontEnd_MoveVertical"))
		{
			PairedRowName = TEXT("FrontEnd_MoveDown");
		}
		else if (EffectiveRowName == TEXT("FrontEnd_MoveHorizontal"))
		{
			PairedRowName = TEXT("FrontEnd_MoveRight");
		}

		const FCommonInputActionDataBase* PairedRow = nullptr;
		if (!PairedRowName.IsNone())
		{
			PairedRow = ActionTable->FindRow<FCommonInputActionDataBase>(PairedRowName, TEXT("MordecaiBoundActionButton"));
		}

		if (!PairedRow)
		{
			// Generic fallback: look for a sibling row in the bound DataTable sharing DisplayName at NavBarPriority + 1
			const FString PrimaryDisplay = PrimaryData->DisplayName.ToString();
			const int32 ExpectedPriority = PrimaryData->NavBarPriority + 1;
			for (const FName& RowName : ActionTable->GetRowNames())
			{
				if (RowName == EffectiveRowName)
				{
					continue;
				}
				if (const FCommonInputActionDataBase* Candidate =
					ActionTable->FindRow<FCommonInputActionDataBase>(RowName, TEXT("MordecaiBoundActionButton")))
				{
					if (Candidate->NavBarPriority == ExpectedPriority
						&& Candidate->DisplayName.ToString() == PrimaryDisplay)
					{
						PairedRow = Candidate;
						break;
					}
				}
			}
		}

		if (PairedRow)
		{
			OutSecondaryKbm = PairedRow->GetInputTypeInfo(ECommonInputType::MouseAndKeyboard, NAME_None).GetKey();
			OutSecondaryPad = PairedRow->GetDefaultGamepadInputTypeInfo().GetKey();
		}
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
		ResolvePairedSecondaryKeysFromBoundRows(*Binding, KbmSecondary, PadSecondary);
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
