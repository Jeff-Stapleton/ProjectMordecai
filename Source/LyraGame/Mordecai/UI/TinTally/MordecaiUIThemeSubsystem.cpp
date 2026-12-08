// Project Mordecai — local Tin Tally theme service (US-102)

#include "Mordecai/UI/TinTally/MordecaiUIThemeSubsystem.h"

#include "Blueprint/UserWidget.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UObject/SoftObjectPath.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiUIThemeSubsystem)

UMordecaiUIThemeSubsystem::UMordecaiUIThemeSubsystem()
	: NativeDiorama(FMordecaiUIThemeColors::MakeDiorama())
	, NativeHighContrast(FMordecaiUIThemeColors::MakeHighContrast())
{
}

void UMordecaiUIThemeSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const TSoftObjectPtr<UMordecaiUIThemeDataAsset> DioramaPath(
		FSoftObjectPath(TEXT(
			"/MordecaiCore/UI/TinTally/Themes/DA_UITheme_Diorama.DA_UITheme_Diorama")));
	const TSoftObjectPtr<UMordecaiUIThemeDataAsset> HighContrastPath(
		FSoftObjectPath(TEXT(
			"/MordecaiCore/UI/TinTally/Themes/DA_UITheme_HighContrast.DA_UITheme_HighContrast")));
	SetThemeAssets(DioramaPath.LoadSynchronous(), HighContrastPath.LoadSynchronous());

#if !UE_BUILD_SHIPPING
	FString LaunchTheme;
	if (FParse::Value(FCommandLine::Get(), TEXT("MordecaiUITheme="), LaunchTheme))
	{
		if (LaunchTheme.Equals(TEXT("HighContrast"), ESearchCase::IgnoreCase)
			|| LaunchTheme.Equals(TEXT("high-contrast"), ESearchCase::IgnoreCase))
		{
			SetActiveTheme(EMordecaiUITheme::HighContrast);
		}
		else if (LaunchTheme.Equals(TEXT("Diorama"), ESearchCase::IgnoreCase))
		{
			SetActiveTheme(EMordecaiUITheme::Diorama);
		}
	}
#endif
}

void UMordecaiUIThemeSubsystem::SetActiveTheme(EMordecaiUITheme NewTheme)
{
	if (ActiveTheme == NewTheme)
	{
		return;
	}

	ActiveTheme = NewTheme;
	BroadcastTheme();
}

FName UMordecaiUIThemeSubsystem::GetActiveThemeId() const
{
	return MordecaiUIThemeToName(ActiveTheme);
}

FMordecaiUIThemeColors UMordecaiUIThemeSubsystem::GetActiveColors() const
{
	return ResolveColors();
}

void UMordecaiUIThemeSubsystem::SetThemeAssets(
	UMordecaiUIThemeDataAsset* DioramaAsset,
	UMordecaiUIThemeDataAsset* HighContrastAsset)
{
	DioramaThemeAsset =
		DioramaAsset && DioramaAsset->Theme == EMordecaiUITheme::Diorama ? DioramaAsset : nullptr;
	HighContrastThemeAsset =
		HighContrastAsset && HighContrastAsset->Theme == EMordecaiUITheme::HighContrast
		? HighContrastAsset
		: nullptr;
	BroadcastTheme();
}

UMordecaiUIThemeDataAsset* UMordecaiUIThemeSubsystem::GetThemeAsset(EMordecaiUITheme Theme) const
{
	return Theme == EMordecaiUITheme::HighContrast
		? HighContrastThemeAsset.Get()
		: DioramaThemeAsset.Get();
}

UMordecaiUIThemeSubsystem* UMordecaiUIThemeSubsystem::ResolveForWorld(const UObject* WorldContextObject)
{
	if (!GEngine || !WorldContextObject)
	{
		return nullptr;
	}

	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull);
	APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
	ULocalPlayer* LocalPlayer = PlayerController ? PlayerController->GetLocalPlayer() : nullptr;
	return LocalPlayer ? LocalPlayer->GetSubsystem<UMordecaiUIThemeSubsystem>() : nullptr;
}

UMordecaiUIThemeSubsystem* UMordecaiUIThemeSubsystem::ResolveForWidget(const UUserWidget* Widget)
{
	const ULocalPlayer* LocalPlayer = Widget ? Widget->GetOwningLocalPlayer() : nullptr;
	return LocalPlayer
		? const_cast<ULocalPlayer*>(LocalPlayer)->GetSubsystem<UMordecaiUIThemeSubsystem>()
		: nullptr;
}

const FMordecaiUIThemeColors& UMordecaiUIThemeSubsystem::ResolveColors() const
{
	if (ActiveTheme == EMordecaiUITheme::HighContrast)
	{
		return HighContrastThemeAsset ? HighContrastThemeAsset->Colors : NativeHighContrast;
	}
	return DioramaThemeAsset ? DioramaThemeAsset->Colors : NativeDiorama;
}

void UMordecaiUIThemeSubsystem::BroadcastTheme()
{
	const FMordecaiUIThemeColors& Colors = ResolveColors();
	ThemeChangedNative.Broadcast(ActiveTheme, Colors);
	OnThemeChanged.Broadcast(ActiveTheme, Colors);
}
