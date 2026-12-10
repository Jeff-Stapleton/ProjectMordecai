// Project Mordecai — Tin Tally Title Screen Widget (US-112)

#include "Mordecai/UI/MordecaiTitleScreenWidget.h"

#include "Components/Border.h"
#include "Components/Overlay.h"
#include "PrimaryGameLayout.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiTitleScreenWidget)

UWidget* UMordecaiTitleScreenWidget::GetWordmarkPlateWidget() const { return WordmarkPlateOverlay; }
UWidget* UMordecaiTitleScreenWidget::GetVersionStampWidget() const { return VersionStampPlate; }
void UMordecaiTitleScreenWidget::SetTestPrimaryLayout(UPrimaryGameLayout* InLayout) { TestPrimaryLayout = InLayout; }

UMordecaiTitleScreenWidget::UMordecaiTitleScreenWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

FText UMordecaiTitleScreenWidget::GetTitleCopy()
{
	return FText::GetEmpty();
}

FText UMordecaiTitleScreenWidget::GetTaglineCopy()
{
	return FText::GetEmpty();
}

FText UMordecaiTitleScreenWidget::GetPlayCopy()
{
	return FText::GetEmpty();
}

FText UMordecaiTitleScreenWidget::GetOptionsCopy()
{
	return FText::GetEmpty();
}

FText UMordecaiTitleScreenWidget::GetCreditsCopy()
{
	return FText::GetEmpty();
}

FText UMordecaiTitleScreenWidget::GetQuitCopy()
{
	return FText::GetEmpty();
}

FText UMordecaiTitleScreenWidget::GetMoveHintCopy()
{
	return FText::GetEmpty();
}

FText UMordecaiTitleScreenWidget::GetSelectHintCopy()
{
	return FText::GetEmpty();
}

FText UMordecaiTitleScreenWidget::GetQuitDialogTitleCopy()
{
	return FText::GetEmpty();
}

FText UMordecaiTitleScreenWidget::GetQuitDialogBodyCopy()
{
	return FText::GetEmpty();
}

void UMordecaiTitleScreenWidget::HandlePlayClicked()
{
}

void UMordecaiTitleScreenWidget::HandleQuitRequested()
{
}

void UMordecaiTitleScreenWidget::TriggerBackAction()
{
}

TArray<UMordecaiMenuTagButton*> UMordecaiTitleScreenWidget::GetMenuButtons() const
{
	return {};
}

TArray<FMordecaiFrontEndActionBinding> UMordecaiTitleScreenWidget::GetRegisteredActionBindings() const
{
	return {};
}

bool UMordecaiTitleScreenWidget::IsVersionStampVisible() const
{
	return true;
}

void UMordecaiTitleScreenWidget::ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	CurrentTheme = Theme;
	CurrentThemeColors = Colors;
}

UMordecaiMenuTagButton* UMordecaiTitleScreenWidget::MoveFocusVertical(int32 Direction)
{
	(void)Direction;
	return nullptr;
}

void UMordecaiTitleScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
}

void UMordecaiTitleScreenWidget::NativeConstruct()
{
	Super::NativeConstruct();
}

void UMordecaiTitleScreenWidget::NativeDestruct()
{
	Super::NativeDestruct();
}

UWidget* UMordecaiTitleScreenWidget::NativeGetDesiredFocusTarget() const
{
	return nullptr;
}

TOptional<FUIInputConfig> UMordecaiTitleScreenWidget::GetDesiredInputConfig() const
{
	return Super::GetDesiredInputConfig();
}

bool UMordecaiTitleScreenWidget::NativeOnHandleBackAction()
{
	return false;
}

FReply UMordecaiTitleScreenWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

UMordecaiExpeditionSelectScreen* UMordecaiTitleScreenWidget::OpenExpeditionSelect()
{
	return nullptr;
}

UMordecaiConfirmationDialog* UMordecaiTitleScreenWidget::OpenQuitConfirmationDialog()
{
	return nullptr;
}

void UMordecaiTitleScreenWidget::ExecuteQuitGame()
{
}

void UMordecaiTitleScreenWidget::BuildDefaultLayout()
{
}

void UMordecaiTitleScreenWidget::WireButtons()
{
}

void UMordecaiTitleScreenWidget::ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	CurrentTheme = Theme;
	CurrentThemeColors = Colors;
}

UPrimaryGameLayout* UMordecaiTitleScreenWidget::ResolvePrimaryLayout() const
{
	return nullptr;
}

void UMordecaiTitleScreenWidget::HandleQuitDialogResult(ECommonMessagingResult Result)
{
	(void)Result;
}

void UMordecaiTitleScreenWidget::HandleExpeditionScreenBack()
{
}
