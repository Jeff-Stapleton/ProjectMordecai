// Project Mordecai — Tin Tally Bound Action Bar (US-118 / P6)

#include "Mordecai/UI/MordecaiBoundActionBar.h"

#include "CommonUITypes.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Input/CommonUIActionRouterBase.h"
#include "Misc/PackageName.h"
#include "Mordecai/UI/MordecaiBoundActionButton.h"
#include "Mordecai/UI/TinTally/MordecaiKeycapWidget.h"
#include "UObject/UnrealType.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiBoundActionBar)

#define LOCTEXT_NAMESPACE "MordecaiBoundActionBar"

namespace
{
	struct FMordecaiActionDataBuilder : public FCommonInputActionDataBase
	{
		void Configure(const FText& InDisplayName, FKey KbmKey, FKey GamepadKey, int32 InNavBarPriority)
		{
			DisplayName = InDisplayName;
			NavBarPriority = InNavBarPriority;
			KeyboardInputTypeInfo.SetKey(KbmKey);
			DefaultGamepadInputTypeInfo.SetKey(GamepadKey);
		}
	};

	FCommonInputActionDataBase MakeFrontEndActionRow(
		const FText& DisplayName,
		FKey KbmKey,
		FKey GamepadKey,
		int32 NavBarPriority)
	{
		FMordecaiActionDataBuilder Row;
		Row.Configure(DisplayName, KbmKey, GamepadKey, NavBarPriority);
		return Row;
	}
}

UMordecaiBoundActionBar::UMordecaiBoundActionBar(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Configure UCommonBoundActionBar::ActionButtonClass (private EditAnywhere UProperty) to our native Tin Tally button
	if (const FClassProperty* ActionButtonClassProp =
		FindFProperty<FClassProperty>(UCommonBoundActionBar::StaticClass(), TEXT("ActionButtonClass")))
	{
		ActionButtonClassProp->SetPropertyValue_InContainer(this, UMordecaiBoundActionButton::StaticClass());
	}

	SetEntrySpacing(FVector2D(20.f, 0.f));
}

UDataTable* UMordecaiBoundActionBar::GetFrontEndActionsDataTable()
{
	static const TCHAR* CookedPath = TEXT("/MordecaiCore/UI/TinTally/DT_MordecaiFrontEndActions.DT_MordecaiFrontEndActions");
	if (UDataTable* Existing = FindObject<UDataTable>(nullptr, CookedPath))
	{
		return Existing;
	}
	if (FPackageName::DoesPackageExist(TEXT("/MordecaiCore/UI/TinTally/DT_MordecaiFrontEndActions")))
	{
		if (UDataTable* Loaded = LoadObject<UDataTable>(nullptr, CookedPath))
		{
			return Loaded;
		}
	}

	// Transient fallback so NullRHI headless tests and pre-asset boot always have valid CommonInput action rows
	static TWeakObjectPtr<UDataTable> TransientTable;
	if (!TransientTable.IsValid())
	{
		UDataTable* Table = NewObject<UDataTable>(GetTransientPackage(), TEXT("DT_MordecaiFrontEndActions_Fallback"));
		Table->AddToRoot();
		Table->RowStruct = FCommonInputActionDataBase::StaticStruct();

		auto AddRow = [Table](FName Name, const FText& Label, FKey Kbm, FKey Pad, int32 Priority)
		{
			FCommonInputActionDataBase Row = MakeFrontEndActionRow(Label, Kbm, Pad, Priority);
			Table->AddRow(Name, Row);
		};

		AddRow(TEXT("FrontEnd_MoveVertical"), LOCTEXT("Move", "Move"), EKeys::Up, EKeys::Gamepad_DPad_Up, 10);
		AddRow(TEXT("FrontEnd_MoveDown"), LOCTEXT("MoveDown", "Move"), EKeys::Down, EKeys::Gamepad_DPad_Down, 11);
		AddRow(TEXT("FrontEnd_MoveHorizontal"), LOCTEXT("Move", "Move"), EKeys::Left, EKeys::Gamepad_DPad_Left, 10);
		AddRow(TEXT("FrontEnd_MoveRight"), LOCTEXT("MoveRight", "Move"), EKeys::Right, EKeys::Gamepad_DPad_Right, 11);
		AddRow(TEXT("FrontEnd_Select"), LOCTEXT("Select", "Select"), EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom, 20);
		AddRow(TEXT("FrontEnd_Start"), LOCTEXT("Start", "Start"), EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom, 20);
		AddRow(TEXT("FrontEnd_Back"), LOCTEXT("Back", "Back"), EKeys::Escape, EKeys::Gamepad_FaceButton_Right, 30);

		TransientTable = Table;
	}
	return TransientTable.Get();
}

bool UMordecaiBoundActionBar::HasActiveActionRouter() const
{
	if (const ULocalPlayer* OwningLP = GetOwningLocalPlayer())
	{
		if (ULocalPlayer::GetSubsystem<UCommonUIActionRouterBase>(OwningLP) != nullptr)
		{
			return true;
		}
	}
	if (const UGameInstance* GI = GetGameInstance())
	{
		for (const ULocalPlayer* LP : GI->GetLocalPlayers())
		{
			if (LP && ULocalPlayer::GetSubsystem<UCommonUIActionRouterBase>(LP) != nullptr)
			{
				return true;
			}
		}
	}
	return false;
}

void UMordecaiBoundActionBar::SetFallbackHints(const TArray<FMordecaiBoundActionHintSpec>& InHints)
{
	if (!RetainedActionsTable)
	{
		RetainedActionsTable = GetFrontEndActionsDataTable();
	}
	FallbackHints = InHints;
	EnsureFallbackEntriesPopulated();
}

void UMordecaiBoundActionBar::EnsureFallbackEntriesPopulated()
{
	// Fall back to hard-coded hint specs ONLY when no UCommonUIActionRouterBase exists.
	if (!HasActiveActionRouter() && GetAllEntries().Num() == 0 && FallbackHints.Num() > 0)
	{
		PopulateFallbackEntries();
	}
}

void UMordecaiBoundActionBar::PopulatePreviewEntries(const TArray<FMordecaiBoundActionHintSpec>& InHints)
{
	if (!RetainedActionsTable)
	{
		RetainedActionsTable = GetFrontEndActionsDataTable();
	}
	FallbackHints = InHints;
	PopulateFallbackEntries();
}

void UMordecaiBoundActionBar::ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	CurrentTheme = Theme;
	CurrentThemeColors = Colors;
	for (UMordecaiBoundActionButton* Button : GetActionButtons())
	{
		if (Button)
		{
			Button->ApplyExplicitTheme(Theme, Colors);
		}
	}
}

TArray<UMordecaiBoundActionButton*> UMordecaiBoundActionBar::GetActionButtons() const
{
	TArray<UMordecaiBoundActionButton*> Result;
	for (UUserWidget* Entry : GetAllEntries())
	{
		if (UMordecaiBoundActionButton* Btn = Cast<UMordecaiBoundActionButton>(Entry))
		{
			Result.Add(Btn);
		}
	}
	return Result;
}

UMordecaiKeycapWidget* UMordecaiBoundActionBar::FindHintKeycap(FName ActionName, bool bSecondary) const
{
	for (UMordecaiBoundActionButton* Btn : GetActionButtons())
	{
		if (Btn && Btn->GetRepresentedActionName() == ActionName)
		{
			return bSecondary ? Btn->GetSecondaryKeycapWidget() : Btn->GetPrimaryKeycapWidget();
		}
	}
	return nullptr;
}

void UMordecaiBoundActionBar::NativeOnActionButtonCreated(
	ICommonBoundActionButtonInterface* ActionButton,
	const FUIActionBindingHandle& RepresentedAction)
{
	if (!RetainedActionsTable)
	{
		RetainedActionsTable = GetFrontEndActionsDataTable();
	}
	bUsingFallbackEntries = false;
	Super::NativeOnActionButtonCreated(ActionButton, RepresentedAction);
	if (UMordecaiBoundActionButton* MordecaiBtn = Cast<UMordecaiBoundActionButton>(ActionButton))
	{
		MordecaiBtn->ApplyExplicitTheme(CurrentTheme, CurrentThemeColors);
	}
}

void UMordecaiBoundActionBar::ActionBarUpdateBeginImpl()
{
	Super::ActionBarUpdateBeginImpl();
	bUsingFallbackEntries = false;
}

void UMordecaiBoundActionBar::ActionBarUpdateEndImpl()
{
	Super::ActionBarUpdateEndImpl();
	// Fall back ONLY when no UCommonUIActionRouterBase exists; never hide missing router bindings.
	if (!HasActiveActionRouter() && GetAllEntries().Num() == 0 && FallbackHints.Num() > 0)
	{
		PopulateFallbackEntries();
	}
}

void UMordecaiBoundActionBar::PopulateFallbackEntries()
{
	bUsingFallbackEntries = true;
	for (const FMordecaiBoundActionHintSpec& Spec : FallbackHints)
	{
		if (UMordecaiBoundActionButton* Btn = Cast<UMordecaiBoundActionButton>(
			CreateEntryInternal(UMordecaiBoundActionButton::StaticClass())))
		{
			Btn->ConfigureDirectHint(
				Spec.ActionName,
				Spec.DisplayLabel,
				Spec.KbmPrimary,
				Spec.PadPrimary,
				Spec.KbmSecondary,
				Spec.PadSecondary);
			Btn->ApplyExplicitTheme(CurrentTheme, CurrentThemeColors);
		}
	}
}

#undef LOCTEXT_NAMESPACE
