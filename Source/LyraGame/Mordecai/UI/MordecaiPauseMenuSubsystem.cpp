// Project Mordecai — Pause Menu Subsystem (US-069)

#include "Mordecai/UI/MordecaiPauseMenuSubsystem.h"
#include "Mordecai/UI/MordecaiPauseMenuWidget.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Input/CommonUIActionRouterBase.h"
#include "Kismet/GameplayStatics.h"
#include "PrimaryGameLayout.h"
#include "NativeGameplayTags.h"
#include "TimerManager.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiPauseMenuSubsystem)

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_Mordecai_UI_Layer_Menu, "UI.Layer.Menu");

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

void UMordecaiPauseMenuSubsystem::TogglePauseMenu()
{
	FName CurrentTab = NAME_None;
	if (ActiveMenuWidget.IsValid())
	{
		CurrentTab = ActiveMenuWidget->GetActiveTabId();
	}

	if (MenuState.Toggle(CurrentTab))
	{
		if (MenuState.bIsOpen)
		{
			if (bCanPauseGame)
			{
				UGameplayStatics::SetGamePaused(this, true);
			}
			PushMenuWidget();
			FlushLocalPlayerInputOnMenuOpen();
			OnPauseMenuOpenChanged.Broadcast(true);
		}
		else
		{
			ClearDeferredActionRouterFlushTimers();
			if (bCanPauseGame)
			{
				UGameplayStatics::SetGamePaused(this, false);
			}
			PopMenuWidget();
			OnPauseMenuOpenChanged.Broadcast(false);
		}
	}
}

void UMordecaiPauseMenuSubsystem::TogglePauseMenuToTab(FName TabId)
{
	if (MenuState.bIsOpen)
	{
		ClosePauseMenu();
		return;
	}

	// Land on the requested tab instead of the remembered one (US-079)
	MenuState.LastActiveTabId = TabId;
	OpenPauseMenu();
	if (ActiveMenuWidget.IsValid() && TabId != NAME_None)
	{
		ActiveMenuWidget->SetActiveTab(TabId);
	}
}

void UMordecaiPauseMenuSubsystem::OpenPauseMenu()
{
	if (!MenuState.Open())
	{
		return; // Already open — no-op (AC-069.12)
	}

	MenuState.bCanPauseGame = bCanPauseGame;

	if (bCanPauseGame)
	{
		UGameplayStatics::SetGamePaused(this, true);
	}

	PushMenuWidget();
	FlushLocalPlayerInputOnMenuOpen();
	OnPauseMenuOpenChanged.Broadcast(true);
}

void UMordecaiPauseMenuSubsystem::ClosePauseMenu()
{
	FName CurrentTab = NAME_None;
	if (ActiveMenuWidget.IsValid())
	{
		CurrentTab = ActiveMenuWidget->GetActiveTabId();
	}

	if (!MenuState.Close(CurrentTab))
	{
		return; // Already closed — no-op (AC-069.12)
	}

	ClearDeferredActionRouterFlushTimers();
	if (bCanPauseGame)
	{
		UGameplayStatics::SetGamePaused(this, false);
	}

	PopMenuWidget();
	OnPauseMenuOpenChanged.Broadcast(false);
}

bool UMordecaiPauseMenuSubsystem::IsMenuOpen() const
{
	return MenuState.bIsOpen;
}

FName UMordecaiPauseMenuSubsystem::GetLastActiveTabId() const
{
	return MenuState.LastActiveTabId;
}

// ---------------------------------------------------------------------------
// Widget lifecycle
// ---------------------------------------------------------------------------

void UMordecaiPauseMenuSubsystem::PushMenuWidget()
{
	UPrimaryGameLayout* Layout = UPrimaryGameLayout::GetPrimaryGameLayoutForPrimaryPlayer(this);
	if (!Layout)
	{
		return;
	}

	UMordecaiPauseMenuWidget* Widget = Layout->PushWidgetToLayerStack<UMordecaiPauseMenuWidget>(
		TAG_Mordecai_UI_Layer_Menu,
		UMordecaiPauseMenuWidget::StaticClass());

	if (Widget)
	{
		// Restore last active tab (AC-069.11)
		if (MenuState.LastActiveTabId != NAME_None)
		{
			Widget->SetActiveTab(MenuState.LastActiveTabId);
		}

		ActiveMenuWidget = Widget;
	}
}

void UMordecaiPauseMenuSubsystem::PopMenuWidget()
{
	if (ActiveMenuWidget.IsValid())
	{
		ActiveMenuWidget->DeactivateWidget();
		ActiveMenuWidget.Reset();
	}
}

UWorld* UMordecaiPauseMenuSubsystem::ResolveWorld() const
{
	if (UWorld* World = GetWorld())
	{
		return World;
	}
	if (GEngine)
	{
		const UGameInstance* GI = GetGameInstance();
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (Context.OwningGameInstance == GI && Context.World())
			{
				return Context.World();
			}
		}
	}
	return nullptr;
}

void UMordecaiPauseMenuSubsystem::ClearDeferredActionRouterFlushTimers()
{
	UWorld* World = ResolveWorld();
	if (!World)
	{
		return;
	}

	FTimerManager& TimerManager = World->GetTimerManager();
	if (UGameInstance* GI = GetGameInstance())
	{
		for (ULocalPlayer* LP : GI->GetLocalPlayers())
		{
			if (UCommonUIActionRouterBase* Router = LP ? LP->GetSubsystem<UCommonUIActionRouterBase>() : nullptr)
			{
				TimerManager.ClearAllTimersForObject(Router);
			}
		}
	}

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (const APlayerController* PC = It->Get(); PC && PC->IsLocalController())
		{
			if (ULocalPlayer* LP = PC->GetLocalPlayer())
			{
				if (UCommonUIActionRouterBase* Router = LP->GetSubsystem<UCommonUIActionRouterBase>())
				{
					TimerManager.ClearAllTimersForObject(Router);
				}
			}
		}
	}
}

void UMordecaiPauseMenuSubsystem::FlushLocalPlayerInputOnMenuOpen()
{
	// CommonUI's ApplyUIInputConfig(Menu) defers FlushPressedKeys via SetTimerForNextTick,
	// which does not execute while the world is paused. Clear that frozen timer and flush
	// pressed keys synchronously so actions with bTriggerWhenPaused=true (Inventory / Pause)
	// leave Triggered while the menu is open instead of swallowing the first press after close.
	ClearDeferredActionRouterFlushTimers();

	UWorld* World = ResolveWorld();
	if (!World)
	{
		return;
	}

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get(); PC && PC->IsLocalController())
		{
			PC->FlushPressedKeys();
		}
	}
}
