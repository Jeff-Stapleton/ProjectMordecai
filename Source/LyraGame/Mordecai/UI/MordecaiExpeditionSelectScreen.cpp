// Project Mordecai — Tin Tally Expedition Select Screen (US-112)

#include "Mordecai/UI/MordecaiExpeditionSelectScreen.h"

#include "Components/Border.h"
#include "Components/Image.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiExpeditionSelectScreen)

UWidget* UMordecaiExpeditionSelectScreen::GetHeaderTagWidget() const { return HeaderTagBorder; }
UWidget* UMordecaiExpeditionSelectScreen::GetRailWidget() const { return RailImage; }
UWidget* UMordecaiExpeditionSelectScreen::GetLockedSlotWidget() const { return LockedSlotBorder; }
UWidget* UMordecaiExpeditionSelectScreen::GetEmptyStateWidget() const { return EmptyStateTag; }

UMordecaiExpeditionSelectScreen::UMordecaiExpeditionSelectScreen(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

FText UMordecaiExpeditionSelectScreen::GetHeaderCopy()
{
	return FText::GetEmpty();
}

FText UMordecaiExpeditionSelectScreen::GetKickerCopy()
{
	return FText::GetEmpty();
}

FText UMordecaiExpeditionSelectScreen::GetStartCopy()
{
	return FText::GetEmpty();
}

FText UMordecaiExpeditionSelectScreen::GetMoveCopy()
{
	return FText::GetEmpty();
}

FText UMordecaiExpeditionSelectScreen::GetBackCopy()
{
	return FText::GetEmpty();
}

FText UMordecaiExpeditionSelectScreen::GetEmptyStateCopy()
{
	return FText::GetEmpty();
}

bool UMordecaiExpeditionSelectScreen::IsMordecaiPlaylistPath(const FString& AssetPath)
{
	(void)AssetPath;
	return false;
}

TArray<FMordecaiExpeditionDescriptor> UMordecaiExpeditionSelectScreen::FilterMordecaiPlaylists(
	const TArray<FMordecaiExpeditionDescriptor>& Candidates,
	bool bIncludeDevOnly)
{
	(void)Candidates;
	(void)bIncludeDevOnly;
	return {};
}

FMordecaiExpeditionDescriptor UMordecaiExpeditionSelectScreen::MakeDescriptorFromDefinition(
	const ULyraUserFacingExperienceDefinition* Definition,
	const FString& AssetPathOverride,
	bool bIsDevOnly)
{
	(void)Definition;
	(void)AssetPathOverride;
	(void)bIsDevOnly;
	return FMordecaiExpeditionDescriptor{};
}

void UMordecaiExpeditionSelectScreen::RefreshPlaylistsFromAssetManager()
{
}

void UMordecaiExpeditionSelectScreen::SetExpeditions(const TArray<FMordecaiExpeditionDescriptor>& InDescriptors)
{
	(void)InDescriptors;
}

void UMordecaiExpeditionSelectScreen::SetExpeditionsDirect(const TArray<FMordecaiExpeditionDescriptor>& InDescriptors, bool bApplyPathFilter)
{
	(void)InDescriptors;
	(void)bApplyPathFilter;
}

TArray<UMordecaiExpeditionCard*> UMordecaiExpeditionSelectScreen::GetExpeditionCards() const
{
	return {};
}

TArray<UMordecaiExpeditionCard*> UMordecaiExpeditionSelectScreen::GetDevCards() const
{
	return {};
}

TArray<FMordecaiFrontEndActionBinding> UMordecaiExpeditionSelectScreen::GetRegisteredActionBindings() const
{
	return {};
}

void UMordecaiExpeditionSelectScreen::TriggerStartForDescriptor(const FMordecaiExpeditionDescriptor& Descriptor)
{
	(void)Descriptor;
}

void UMordecaiExpeditionSelectScreen::TriggerBackToTitle()
{
}

bool UMordecaiExpeditionSelectScreen::IsEmptyStateVisible() const
{
	return false;
}

bool UMordecaiExpeditionSelectScreen::IsDevColumnVisible() const
{
	return false;
}

bool UMordecaiExpeditionSelectScreen::IsLockedSlotFocusable() const
{
	return true;
}

void UMordecaiExpeditionSelectScreen::ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	CurrentTheme = Theme;
	CurrentThemeColors = Colors;
}

void UMordecaiExpeditionSelectScreen::NativeOnInitialized()
{
	Super::NativeOnInitialized();
}

void UMordecaiExpeditionSelectScreen::NativeConstruct()
{
	Super::NativeConstruct();
}

void UMordecaiExpeditionSelectScreen::NativeDestruct()
{
	Super::NativeDestruct();
}

UWidget* UMordecaiExpeditionSelectScreen::NativeGetDesiredFocusTarget() const
{
	return nullptr;
}

TOptional<FUIInputConfig> UMordecaiExpeditionSelectScreen::GetDesiredInputConfig() const
{
	return Super::GetDesiredInputConfig();
}

bool UMordecaiExpeditionSelectScreen::NativeOnHandleBackAction()
{
	return false;
}

FReply UMordecaiExpeditionSelectScreen::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UMordecaiExpeditionSelectScreen::HandleExpeditionStartRequested(const FMordecaiExpeditionDescriptor& Descriptor)
{
	(void)Descriptor;
}

void UMordecaiExpeditionSelectScreen::BuildDefaultLayout()
{
}

void UMordecaiExpeditionSelectScreen::RebuildCards()
{
}

void UMordecaiExpeditionSelectScreen::ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	CurrentTheme = Theme;
	CurrentThemeColors = Colors;
}

void UMordecaiExpeditionSelectScreen::MoveFocusHorizontal(int32 Direction)
{
	(void)Direction;
}

void UMordecaiExpeditionSelectScreen::MoveFocusVerticalInDevColumn(int32 Direction)
{
	(void)Direction;
}

TArray<UMordecaiExpeditionCard*> UMordecaiExpeditionSelectScreen::GetAllFocusableCards() const
{
	return {};
}
