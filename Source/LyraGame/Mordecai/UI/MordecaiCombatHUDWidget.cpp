// Project Mordecai — Combat HUD Root Widget (US-052, US-055, US-061)

#include "Mordecai/UI/MordecaiCombatHUDWidget.h"
#include "AbilitySystemComponent.h"
#include "Mordecai/UI/MordecaiHealthBarWidget.h"
#include "Mordecai/UI/MordecaiStaminaBarWidget.h"
#include "Mordecai/UI/MordecaiPostureBarWidget.h"
#include "Mordecai/UI/MordecaiSpellPointsBarWidget.h"
#include "Mordecai/UI/MordecaiStatusEffectBarWidget.h"
#include "Mordecai/UI/MordecaiSpellCooldownWidget.h"
#include "Mordecai/UI/MordecaiComboCounterWidget.h"
#include "Mordecai/UI/MordecaiCombatFeedbackWidget.h"
#include "Mordecai/UI/MordecaiKillCounterWidget.h"
#include "Mordecai/UI/MordecaiPickupPromptWidget.h"
#include "Mordecai/UI/MordecaiEquippedWeaponWidget.h"
#include "Mordecai/UI/MordecaiDamagePopComponent.h"
#include "Mordecai/UI/MordecaiDamagePopWidget.h"
#include "Mordecai/UI/MordecaiEnemyIndicatorComponent.h"
#include "Mordecai/UI/MordecaiEnemyIndicatorWidget.h"
#include "Mordecai/Playtest/MordecaiPlaytestCaptureSubsystem.h"
#include "Mordecai/Magic/MordecaiSpellDataAsset.h"
#include "Mordecai/Items/MordecaiPickupInteractionComponent.h"
#include "Mordecai/Weapons/MordecaiEquipmentComponent.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "CommonInputSubsystem.h"
#include "CommonInputTypeEnum.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Overlay.h"
#include "EngineUtils.h"
#include "Mordecai/Enemy/MordecaiEnemyCharacter.h"
#include "Components/OverlaySlot.h"
#include "GameFramework/PlayerController.h"
#include "Input/UIActionBindingHandle.h"
#include "Kismet/GameplayStatics.h"
#include "Mordecai/AbilitySystem/MordecaiAttributeSet.h"
#include "Mordecai/UI/TinTally/MordecaiKeycapWidget.h"
#include "Mordecai/UI/TinTally/MordecaiUIPrimitives.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeBinding.h"
#include "Mordecai/UI/MordecaiHUDConstants.h"
#include "UI/IndicatorSystem/IndicatorLayer.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiCombatHUDWidget)

// ---------------------------------------------------------------------------
// Programmatic Fallback (empty Blueprint support)
// ---------------------------------------------------------------------------

TOptional<FUIInputConfig> UMordecaiCombatHUDWidget::GetDesiredInputConfig() const
{
	// Keep absolute OS cursor movement live for ground-plane aim, but confine it to the game
	// window. The HUD draws the one gameplay reticle; menus replace this config with NoCapture /
	// DoNotLock and show the normal OS cursor.
	return FUIInputConfig(
		ECommonInputMode::Game,
		EMouseCaptureMode::CaptureDuringMouseDown,
		EMouseLockMode::LockAlways,
		true);
}

bool UMordecaiCombatHUDWidget::ShouldShowAimReticle(
	bool bHUDActive,
	bool bMouseAndKeyboard,
	bool bGamePaused)
{
	return bHUDActive && bMouseAndKeyboard && !bGamePaused;
}

void UMordecaiCombatHUDWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	else if (WidgetTree)
	{
		if (UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetTree->RootWidget))
		{
			BuildDamagePopPool(RootCanvas);
		}
	}
}

void UMordecaiCombatHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();
	MordecaiUIThemeBinding::Bind(
		this, BoundThemeSubsystem, ThemeChangedHandle,
		this, &UMordecaiCombatHUDWidget::ApplyTheme);
}

void UMordecaiCombatHUDWidget::NativeDestruct()
{
	MordecaiUIThemeBinding::Unbind(BoundThemeSubsystem, ThemeChangedHandle);
	Super::NativeDestruct();
}

void UMordecaiCombatHUDWidget::NativeOnActivated()
{
	Super::NativeOnActivated();
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	// UI.Layer.Game deactivates this root while the death screen is on top. Re-read every source when the root
	// returns so pooled/rebuilt child trees cannot show values from the life that ended.
	if (UAbilitySystemComponent* ASC = BoundASC.Get())
	{
		BindToASC(ASC);
	}
	if (UMordecaiEquipmentComponent* Equipment = BoundEquipment.Get())
	{
		BindToEquipmentComponent(Equipment);
	}
	if (UMordecaiPickupInteractionComponent* Interaction = BoundInteraction.Get())
	{
		BindToInteraction(Interaction);
	}
}

void UMordecaiCombatHUDWidget::NativeOnDeactivated()
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		PC->bShowMouseCursor = true;
		PC->DefaultMouseCursor = EMouseCursor::Default;
		PC->CurrentMouseCursor = EMouseCursor::Default;
	}
	if (AimCursorRoot)
	{
		AimCursorRoot->SetVisibility(ESlateVisibility::Collapsed);
	}
	Super::NativeOnDeactivated();
	SetVisibility(ESlateVisibility::Collapsed);
}

void UMordecaiCombatHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	(void)InDeltaTime;
	const float NowSeconds = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	UpdateLowHealthRimForTime(NowSeconds);
	UpdateDamagePops(NowSeconds);
	UpdateAimCursor();
}

void UMordecaiCombatHUDWidget::BuildDefaultLayout()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	// IndicatorSystem projects descriptors through one full-screen layer. Keep it below ordinary HUD controls.
	if (!IndicatorLayer)
	{
		IndicatorLayer = WidgetTree->ConstructWidget<UIndicatorLayer>(
			UIndicatorLayer::StaticClass(), TEXT("IndicatorLayer"));
	}
	UCanvasPanelSlot* IndicatorSlot = Root->AddChildToCanvas(IndicatorLayer);
	IndicatorSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	IndicatorSlot->SetOffsets(FMargin(0.f));
	IndicatorSlot->SetZOrder(-1);

	// Preallocated 20-widget DamageNumber pool inside the ONE HUD root (US-110, AC-110.3).
	BuildDamagePopPool(Root);
	BuildAimCursor(Root);

	// Helper: every final-map box is fixed-size in 1920x1080 design pixels.
	auto AddChild = [Root](UWidget* Child, FAnchors Anchors, FVector2D Position, FVector2D Size, FVector2D Alignment = FVector2D::ZeroVector)
	{
		if (!Child) return;
		UCanvasPanelSlot* Slot = Root->AddChildToCanvas(Child);
		Slot->SetAnchors(Anchors);
		Slot->SetPosition(Position);
		Slot->SetSize(Size);
		Slot->SetAutoSize(false);
		Slot->SetAlignment(Alignment);
	};

	const FAnchors TopLeft(0.f, 0.f, 0.f, 0.f);
	const FAnchors TopRight(1.f, 0.f, 1.f, 0.f);
	const FAnchors Center(0.5f, 0.5f, 0.5f, 0.5f);
	const FAnchors BottomCenter(0.5f, 1.f, 0.5f, 1.f);
	const FAnchors BottomRight(1.f, 1.f, 1.f, 1.f);
	const FMordecaiUIThemeColors Colors = FMordecaiUIThemeColors::MakeDiorama();

	// --- GaugePlate: one Tin Tally plate containing all four resource rows ---
	if (!GaugePlate)
	{
		GaugePlate = FMordecaiUIPrimitiveBuilder::Build(
			WidgetTree,
			FMordecaiUIPrimitiveBuilder::Plate(
				Colors, EMordecaiUIPrintDepth::HUD, EMordecaiUITheme::Diorama),
			TEXT("GaugePlate"));
	}
	UCanvasPanel* GaugeContent = WidgetTree->ConstructWidget<UCanvasPanel>(
		UCanvasPanel::StaticClass(), TEXT("GaugeContent"));
	if (UOverlaySlot* ContentSlot = GaugePlate->AddChildToOverlay(GaugeContent))
	{
		ContentSlot->SetPadding(FMargin(0.f));
	}

	auto AddGaugeRow = [GaugeContent](UWidget* Child, FVector2D Position, FVector2D Size)
	{
		if (UCanvasPanelSlot* Slot = GaugeContent->AddChildToCanvas(Child))
		{
			Slot->SetPosition(Position);
			Slot->SetSize(Size);
			Slot->SetAutoSize(false);
		}
	};

	if (!HealthBar)
	{
		HealthBar = CreateWidget<UMordecaiHealthBarWidget>(
			this, UMordecaiHealthBarWidget::StaticClass(), TEXT("HealthBar"));
	}
	AddGaugeRow(HealthBar, FVector2D(14.f, 14.f), FVector2D(424.f, 34.f));

	if (!StaminaBar)
	{
		StaminaBar = CreateWidget<UMordecaiStaminaBarWidget>(
			this, UMordecaiStaminaBarWidget::StaticClass(), TEXT("StaminaBar"));
	}
	AddGaugeRow(StaminaBar, FVector2D(14.f, 56.f), FVector2D(424.f, 28.f));

	if (!PostureBar)
	{
		PostureBar = CreateWidget<UMordecaiPostureBarWidget>(
			this, UMordecaiPostureBarWidget::StaticClass(), TEXT("PostureBar"));
	}
	AddGaugeRow(PostureBar, FVector2D(52.f, 91.f), FVector2D(268.f, 8.f));

	if (!SpellPointsBar)
	{
		SpellPointsBar = CreateWidget<UMordecaiSpellPointsBarWidget>(
			this, UMordecaiSpellPointsBarWidget::StaticClass(), TEXT("SpellPointsBar"));
	}
	AddGaugeRow(SpellPointsBar, FVector2D(14.f, 106.f), FVector2D(424.f, 28.f));
	AddChild(GaugePlate, TopLeft, FVector2D(32.f), FVector2D(456.f, 152.f));

	// --- Spell Cooldowns ---
	TObjectPtr<UMordecaiSpellCooldownWidget>* CooldownWidgets[] = {
		&SpellCooldownA,
		&SpellCooldownB,
		&SpellCooldownC,
		&SpellCooldownD,
	};
	const TCHAR* SlotKeyLabels[] = { TEXT("Q"), TEXT("E"), TEXT("R"), TEXT("1") };
	const EMordecaiKeycapAction SlotActions[] = {
		EMordecaiKeycapAction::Spell1,
		EMordecaiKeycapAction::Spell2,
		EMordecaiKeycapAction::Spell3,
		EMordecaiKeycapAction::Spell4,
	};
	for (int32 SlotIndex = 0; SlotIndex < UE_ARRAY_COUNT(CooldownWidgets); ++SlotIndex)
	{
		TObjectPtr<UMordecaiSpellCooldownWidget>& CooldownWidget = *CooldownWidgets[SlotIndex];
		if (!CooldownWidget)
		{
			CooldownWidget = CreateWidget<UMordecaiSpellCooldownWidget>(
				this,
				UMordecaiSpellCooldownWidget::StaticClass(),
				FName(*FString::Printf(TEXT("SpellCooldown%c"), TCHAR('A' + SlotIndex))));
		}
		CooldownWidget->SetSlotKeyLabel(FText::FromString(SlotKeyLabels[SlotIndex]));
		FKey KBMKey;
		FKey PadKey;
		UMordecaiKeycapWidget::GetHeroActionKeys(SlotActions[SlotIndex], KBMKey, PadKey);
		CooldownWidget->SetSlotActionBindings(KBMKey, PadKey);
		AddChild(
			CooldownWidget,
			TopLeft,
			FVector2D(32.f + (88.f * SlotIndex), 216.f),
			FVector2D(78.f));
	}

	// --- Tally rail head (top-right) ---
	if (!TallyRailHead)
	{
		// US-114 owns the tally rail head's complete behavior; US-105 keeps its shipped plate in place.
		TallyRailHead = FMordecaiUIPrimitiveBuilder::Build(
			WidgetTree,
			FMordecaiUIPrimitiveBuilder::Plate(
				Colors, EMordecaiUIPrintDepth::HUD, EMordecaiUITheme::Diorama),
			TEXT("TallyRailHead"));
	}
	UCanvasPanel* RailContent = WidgetTree->ConstructWidget<UCanvasPanel>(
		UCanvasPanel::StaticClass(), TEXT("TallyRailHeadContent"));
	if (UOverlaySlot* ContentSlot = TallyRailHead->AddChildToOverlay(RailContent))
	{
		ContentSlot->SetPadding(FMargin(0.f));
	}
	if (!KillCounter)
	{
		KillCounter = CreateWidget<UMordecaiKillCounterWidget>(
			this, UMordecaiKillCounterWidget::StaticClass(), TEXT("KillCounter"));
	}
	if (UCanvasPanelSlot* RailSlot = RailContent->AddChildToCanvas(KillCounter))
	{
		RailSlot->SetPosition(FVector2D(14.f, 8.f));
		RailSlot->SetSize(FVector2D(292.f, 40.f));
		RailSlot->SetAutoSize(false);
	}
	AddChild(TallyRailHead, TopRight, FVector2D(-32.f, 32.f),
		FVector2D(320.f, 56.f), FVector2D(1.f, 0.f));

	// --- Centre callout lane ---
	if (!ComboCounter)
	{
		ComboCounter = CreateWidget<UMordecaiComboCounterWidget>(
			this, UMordecaiComboCounterWidget::StaticClass(), TEXT("ComboCounter"));
	}
	const MordecaiHUDConstants::FCombatCalloutLayout CalloutLayout =
		MordecaiHUDConstants::GetCombatCalloutLayout(0);
	AddChild(ComboCounter, Center, FVector2D(0.f, CalloutLayout.ComboTopFromCenterPx),
		FVector2D(220.f, 36.f), FVector2D(0.5f, 0.f));

	if (!CombatFeedback)
	{
		CombatFeedback = CreateWidget<UMordecaiCombatFeedbackWidget>(
			this, UMordecaiCombatFeedbackWidget::StaticClass(), TEXT("CombatFeedback"));
	}
	AddChild(CombatFeedback, Center, FVector2D(0.f, CalloutLayout.BottomFromCenterPx),
		FVector2D(520.f, CalloutLayout.SlotHeightPx), FVector2D(0.5f, 1.f));
	CombatFeedback->SetCalloutFontSize(CalloutLayout.FontSizePt);

	// --- Status effects (left column) ---
	if (!StatusEffectBar)
	{
		StatusEffectBar = CreateWidget<UMordecaiStatusEffectBarWidget>(
			this, UMordecaiStatusEffectBarWidget::StaticClass(), TEXT("StatusEffectBar"));
	}
	AddChild(StatusEffectBar, TopLeft, FVector2D(32.f, 318.f), FVector2D(456.f, 112.f));

	// --- Bottom-centre prompt unit (540 prompt + 12 gap + 151 hint) ---
	if (!PickupPrompt)
	{
		PickupPrompt = CreateWidget<UMordecaiPickupPromptWidget>(
			this, UMordecaiPickupPromptWidget::StaticClass(), TEXT("PickupPrompt"));
	}
	AddChild(PickupPrompt, BottomCenter, FVector2D(90.f, -36.f),
		FVector2D(720.f, 60.f), FVector2D(0.5f, 1.f));

	// --- Loadout Plate (Tin Tally D20, bottom-right map box) ---
	if (!EquippedWeaponWidget)
	{
		EquippedWeaponWidget = CreateWidget<UMordecaiEquippedWeaponWidget>(
			this, UMordecaiEquippedWeaponWidget::StaticClass(), TEXT("EquippedWeaponWidget"));
	}
	AddChild(EquippedWeaponWidget, BottomRight, FVector2D(-32.f), FVector2D(340.f, 84.f), FVector2D(1.f));

	BuildLowHealthFrame(Root);
	SetHUDMargin(32.f);
}

void UMordecaiCombatHUDWidget::BuildDamagePopPool(UCanvasPanel* Root)
{
	if (!Root || !WidgetTree)
	{
		return;
	}
	if (!DamagePopCanvas)
	{
		DamagePopCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(
			UCanvasPanel::StaticClass(), TEXT("DamagePopCanvas"));
		DamagePopCanvas->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UCanvasPanelSlot* CanvasSlot = Root->AddChildToCanvas(DamagePopCanvas))
		{
			CanvasSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
			CanvasSlot->SetOffsets(FMargin(0.f));
			CanvasSlot->SetZOrder(0);
		}
	}

	if (DamagePopPool.Num() > 0)
	{
		return;
	}

	DamagePopPool.Reserve(DamagePopPoolCapacity);
	DamagePopSlotSequenceIds.Init(0, DamagePopPoolCapacity);
	for (int32 i = 0; i < DamagePopPoolCapacity; ++i)
	{
		UMordecaiDamagePopWidget* PopWidget = CreateWidget<UMordecaiDamagePopWidget>(
			this,
			UMordecaiDamagePopWidget::StaticClass(),
			FName(*FString::Printf(TEXT("DamagePop_%02d"), i)));
		if (!PopWidget)
		{
			continue;
		}
		PopWidget->SetVisibility(ESlateVisibility::Collapsed);
		if (UCanvasPanelSlot* PopSlot = DamagePopCanvas->AddChildToCanvas(PopWidget))
		{
			PopSlot->SetAutoSize(true);
			PopSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			PopSlot->SetPosition(FVector2D(-1000.f, -1000.f));
		}
		DamagePopPool.Add(PopWidget);
	}
}

void UMordecaiCombatHUDWidget::BindToDamagePopComponent(UMordecaiDamagePopComponent* InDamagePopComponent)
{
	BoundDamagePopComponent = InDamagePopComponent;
	DamagePopSlotSequenceIds.Init(0, DamagePopPool.Num());
	bDamagePopThemeDirty = true;
}

FVector2D UMordecaiCombatHUDWidget::ClampPopPositionBelowTags(
	FVector2D PopCenter,
	const FVector2D& PopSize,
	const TArray<FBox2D>& TagRects,
	float ClearancePx)
{
	if (TagRects.IsEmpty())
	{
		return PopCenter;
	}

	const float HalfW = FMath::Max(1.f, PopSize.X * 0.5f);
	const float HalfH = FMath::Max(1.f, PopSize.Y * 0.5f);

	// Multi-pass push-down so moving below tag A also clears any tag B directly underneath.
	for (int32 Pass = 0; Pass < TagRects.Num(); ++Pass)
	{
		bool bMoved = false;
		for (const FBox2D& Tag : TagRects)
		{
			if (!Tag.bIsValid)
			{
				continue;
			}
			const float PopLeft = PopCenter.X - HalfW;
			const float PopRight = PopCenter.X + HalfW;
			const float PopTop = PopCenter.Y - HalfH;
			const float PopBottom = PopCenter.Y + HalfH;
			const bool bOverlapX = (PopRight > Tag.Min.X) && (PopLeft < Tag.Max.X);
			const bool bOverlapOrAbove = (PopBottom > Tag.Min.Y) && (PopTop < Tag.Max.Y + ClearancePx);
			if (bOverlapX && bOverlapOrAbove)
			{
				PopCenter.Y = Tag.Max.Y + ClearancePx + HalfH;
				bMoved = true;
			}
		}
		if (!bMoved)
		{
			break;
		}
	}
	return PopCenter;
}

void UMordecaiCombatHUDWidget::UpdateDamagePops(float NowSeconds)
{
	if (DamagePopPool.Num() == 0)
	{
		return;
	}

	UMordecaiDamagePopComponent* PopComp = BoundDamagePopComponent.Get();
	APlayerController* PC = GetOwningPlayer();
	if (!PopComp || !PC)
	{
		for (UMordecaiDamagePopWidget* PopWidget : DamagePopPool)
		{
			if (PopWidget)
			{
				PopWidget->ClearActiveSequenceId();
				PopWidget->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
		return;
	}

	const TArray<FMordecaiDamagePopEntry>& Entries = PopComp->GetActivePops();
	const float Lifespan = FMath::Max(0.1f, PopComp->PopLifespanSec);

	// Skip the enemy-tag clamp scan entirely when no live pops are active.
	bool bHasLivePop = false;
	for (const FMordecaiDamagePopEntry& Entry : Entries)
	{
		const float Elapsed = NowSeconds - Entry.SpawnWorldTime;
		if (Elapsed >= 0.f && Elapsed < Lifespan)
		{
			bHasLivePop = true;
			break;
		}
	}
	if (!bHasLivePop)
	{
		bDamagePopThemeDirty = false;
		for (int32 i = 0; i < DamagePopPool.Num(); ++i)
		{
			if (UMordecaiDamagePopWidget* PopWidget = DamagePopPool[i])
			{
				PopWidget->ClearActiveSequenceId();
				PopWidget->SetVisibility(ESlateVisibility::Collapsed);
			}
			DamagePopSlotSequenceIds[i] = 0;
		}
		return;
	}

	const float FadeDuration = 0.30f;
	const float RiseSpeed = PopComp->PopRiseSpeed;
	const float DriftSpeed = PopComp->PopDriftSpeed;

	// Camera right vector for outward alternating horizontal drift
	FVector CamLoc = FVector::ZeroVector;
	FRotator CamRot = FRotator::ZeroRotator;
	PC->GetPlayerViewPoint(CamLoc, CamRot);
	const FVector CameraRight = FRotationMatrix(CamRot).GetScaledAxis(EAxis::Y);

	UWorld* World = GetWorld();
	const bool bHasViewport = (World && World->GetGameViewport() != nullptr);
	const float ViewportScale = FMath::Max(0.01f, UWidgetLayoutLibrary::GetViewportScale(this));
	const FVector2D HUDTopLeftAbs = GetCachedGeometry().GetAbsolutePosition();

	// Collect screen-space bounding boxes of ALL visible enemy tags so no pop covers any enemy's health gauge.
	TArray<FBox2D> AllEnemyTagRects;
	if (bHasViewport)
	{
		for (TActorIterator<AMordecaiEnemyCharacter> It(World); It; ++It)
		{
			const AMordecaiEnemyCharacter* Enemy = *It;
			if (!Enemy || Enemy->IsActorBeingDestroyed())
			{
				continue;
			}
			const UMordecaiEnemyIndicatorComponent* IndicatorComp =
				Enemy->FindComponentByClass<UMordecaiEnemyIndicatorComponent>();
			const UMordecaiEnemyIndicatorWidget* TagWidget =
				IndicatorComp ? IndicatorComp->GetBoundWidget() : nullptr;
			if (!TagWidget
				|| TagWidget->GetVisibility() == ESlateVisibility::Collapsed
				|| TagWidget->GetVisibility() == ESlateVisibility::Hidden)
			{
				continue;
			}
			const FGeometry& TagGeo = TagWidget->GetCachedGeometry();
			const FVector2D TagSize = TagGeo.GetLocalSize();
			if (TagSize.X > 1.f && TagSize.Y > 1.f)
			{
				const FVector2D TagTopLeft = (TagGeo.GetAbsolutePosition() - HUDTopLeftAbs) / ViewportScale;
				AllEnemyTagRects.Emplace(TagTopLeft, TagTopLeft + TagSize);
			}
		}
	}

	int32 SlotIndex = 0;

	for (const FMordecaiDamagePopEntry& Entry : Entries)
	{
		if (SlotIndex >= DamagePopPool.Num())
		{
			break;
		}
		const float Elapsed = NowSeconds - Entry.SpawnWorldTime;
		if (Elapsed < 0.f || Elapsed >= Lifespan)
		{
			continue;
		}

		const FVector WorldPos = Entry.WorldLocation
			+ FVector(0.f, 0.f, Elapsed * RiseSpeed)
			+ CameraRight * (Elapsed * DriftSpeed * Entry.DriftDirection);

		FVector2D ScreenPos = FVector2D::ZeroVector;
		if (bHasViewport)
		{
			if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, WorldPos, ScreenPos, true))
			{
				continue;
			}
		}
		else
		{
			// Headless (NullRHI) deterministic projection so pool binding & update logic executes under automation tests.
			ScreenPos = FVector2D(WorldPos.X, WorldPos.Y);
		}

		UMordecaiDamagePopWidget* PopWidget = DamagePopPool[SlotIndex];
		if (PopWidget)
		{
			if (bDamagePopThemeDirty || DamagePopSlotSequenceIds[SlotIndex] != Entry.SequenceId)
			{
				PopWidget->ApplyPopEntry(Entry, CurrentTheme, CurrentThemeColors);
				DamagePopSlotSequenceIds[SlotIndex] = Entry.SequenceId;
			}

			// Account for the (0.5, 0.5) canvas-slot alignment when clearing ALL enemy tags.
			FVector2D PopSize = PopWidget->GetCachedGeometry().GetLocalSize();
			if (PopSize.X <= 1.f || PopSize.Y <= 1.f)
			{
				const bool bIsCrit = Entry.bIsCritical && !Entry.bBlocked && !Entry.bIsHealing && !Entry.bImmune;
				PopSize = bIsCrit ? FVector2D(112.f, 96.f) : FVector2D(84.f, 40.f);
			}
			ScreenPos = ClampPopPositionBelowTags(ScreenPos, PopSize, AllEnemyTagRects, 8.f);

			const float Remaining = Lifespan - Elapsed;
			const float Alpha = (Remaining < FadeDuration)
				? FMath::Clamp(Remaining / FadeDuration, 0.f, 1.f)
				: 1.f;
			PopWidget->SetFadeAlpha(Alpha);
			PopWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
			if (UCanvasPanelSlot* PopSlot = Cast<UCanvasPanelSlot>(PopWidget->Slot))
			{
				PopSlot->SetPosition(ScreenPos);
			}
		}
		++SlotIndex;
	}

	bDamagePopThemeDirty = false;

	for (int32 i = SlotIndex; i < DamagePopPool.Num(); ++i)
	{
		if (UMordecaiDamagePopWidget* PopWidget = DamagePopPool[i])
		{
			PopWidget->ClearActiveSequenceId();
			PopWidget->SetVisibility(ESlateVisibility::Collapsed);
		}
		DamagePopSlotSequenceIds[i] = 0;
	}
}

void UMordecaiCombatHUDWidget::BuildAimCursor(UCanvasPanel* Root)
{
	if (!Root || AimCursorRoot)
	{
		return;
	}

	AimCursorRoot = WidgetTree->ConstructWidget<UCanvasPanel>(
		UCanvasPanel::StaticClass(), TEXT("AimCursorRoot"));
	AimCursorRoot->SetVisibility(ESlateVisibility::HitTestInvisible);

	auto AddBar = [this](const TCHAR* Name, const FVector2D& Position,
		const FVector2D& Size, const FLinearColor& Color)
	{
		UBorder* Bar = WidgetTree->ConstructWidget<UBorder>(
			UBorder::StaticClass(), FName(Name));
		Bar->SetBrushColor(Color);
		Bar->SetPadding(FMargin(0.f));
		Bar->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UCanvasPanelSlot* Slot = AimCursorRoot->AddChildToCanvas(Bar))
		{
			Slot->SetPosition(Position);
			Slot->SetSize(Size);
		}
	};

	// High-contrast temporary ground-aim crosshair. Art can replace this without changing input behavior.
	AddBar(TEXT("AimCursorHorizontalInk"), FVector2D(0.f, 10.f), FVector2D(24.f, 4.f), FLinearColor::Black);
	AddBar(TEXT("AimCursorVerticalInk"), FVector2D(10.f, 0.f), FVector2D(4.f, 24.f), FLinearColor::Black);
	AddBar(TEXT("AimCursorHorizontal"), FVector2D(2.f, 11.f), FVector2D(20.f, 2.f), FLinearColor::White);
	AddBar(TEXT("AimCursorVertical"), FVector2D(11.f, 2.f), FVector2D(2.f, 20.f), FLinearColor::White);

	if (UCanvasPanelSlot* CursorSlot = Root->AddChildToCanvas(AimCursorRoot))
	{
		CursorSlot->SetPosition(FVector2D::ZeroVector);
		CursorSlot->SetSize(FVector2D(24.f));
		CursorSlot->SetZOrder(110);
	}
}

void UMordecaiCombatHUDWidget::UpdateAimCursor()
{
	if (!AimCursorRoot)
	{
		return;
	}

	APlayerController* PC = GetOwningPlayer();
	if (!PC)
	{
		AimCursorRoot->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	const ULocalPlayer* LocalPlayer = PC ? PC->GetLocalPlayer() : nullptr;
	const UCommonInputSubsystem* CommonInput =
		LocalPlayer ? UCommonInputSubsystem::Get(LocalPlayer) : nullptr;
	const bool bMouseAndKeyboard = PC && (!CommonInput
		|| CommonInput->GetCurrentInputType() == ECommonInputType::MouseAndKeyboard);
	const bool bHUDActive =
		IsActivated() && GetVisibility() != ESlateVisibility::Collapsed;
	const bool bGamePaused = UGameplayStatics::IsGamePaused(this);
	const bool bMarketingCapture = FMordecaiPlaytestCaptureConfig::IsMarketingCaptureRequested();
	const bool bGameplayActive = bHUDActive && !bGamePaused;
	const bool bShowAimReticle = !bMarketingCapture && ShouldShowAimReticle(
		bHUDActive,
		bMouseAndKeyboard,
		bGamePaused);
	if (bMarketingCapture)
	{
		PC->bShowMouseCursor = false;
		PC->DefaultMouseCursor = EMouseCursor::None;
		PC->CurrentMouseCursor = EMouseCursor::None;
	}
	else
	{
		PC->bShowMouseCursor = !bGameplayActive;
		if (!bGameplayActive)
		{
			PC->DefaultMouseCursor = EMouseCursor::Default;
			PC->CurrentMouseCursor = EMouseCursor::Default;
		}
	}
	AimCursorRoot->SetVisibility(
		bShowAimReticle
			? ESlateVisibility::HitTestInvisible
			: ESlateVisibility::Collapsed);
	if (!bShowAimReticle)
	{
		return;
	}

	float MouseX = 0.f;
	float MouseY = 0.f;
	if (UWidgetLayoutLibrary::GetMousePositionScaledByDPI(PC, MouseX, MouseY))
	{
		if (UCanvasPanelSlot* CursorSlot = Cast<UCanvasPanelSlot>(AimCursorRoot->Slot))
		{
			CursorSlot->SetPosition(FVector2D(MouseX - 12.f, MouseY - 12.f));
		}
	}
}

void UMordecaiCombatHUDWidget::BuildLowHealthFrame(UCanvasPanel* Root)
{
	if (!Root || LowHealthFrame)
	{
		return;
	}
	const FMordecaiUIThemeColors Colors = FMordecaiUIThemeColors::MakeDiorama();
	LowHealthFrame = WidgetTree->ConstructWidget<UCanvasPanel>(
		UCanvasPanel::StaticClass(), TEXT("LowHealthFrame"));
	LowHealthFrame->SetVisibility(ESlateVisibility::Collapsed);
	LowHealthFrame->SetRenderOpacity(1.f);

	auto AddBand = [this, LowFrame = LowHealthFrame](
		const TCHAR* Name,
		const FLinearColor& Color,
		const FAnchors& Anchors,
		const FMargin& Offsets)
	{
		UBorder* Band = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), FName(Name));
		Band->SetBrushColor(Color);
		Band->SetPadding(FMargin(0.f));
		Band->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UCanvasPanelSlot* Slot = LowFrame->AddChildToCanvas(Band))
		{
			Slot->SetAnchors(Anchors);
			Slot->SetOffsets(Offsets);
		}
	};
	AddBand(TEXT("LowHealthTopVital"), Colors.Vital,
		FAnchors(0.f, 0.f, 1.f, 0.f), FMargin(0.f, 0.f, 0.f, 8.f));
	AddBand(TEXT("LowHealthTopInk"), Colors.Ink,
		FAnchors(0.f, 0.f, 1.f, 0.f), FMargin(0.f, 8.f, 0.f, 3.f));
	AddBand(TEXT("LowHealthBottomVital"), Colors.Vital,
		FAnchors(0.f, 1.f, 1.f, 1.f), FMargin(0.f, -8.f, 0.f, 8.f));
	AddBand(TEXT("LowHealthBottomInk"), Colors.Ink,
		FAnchors(0.f, 1.f, 1.f, 1.f), FMargin(0.f, -11.f, 0.f, 3.f));
	AddBand(TEXT("LowHealthLeftVital"), Colors.Vital,
		FAnchors(0.f, 0.f, 0.f, 1.f), FMargin(0.f, 0.f, 8.f, 0.f));
	AddBand(TEXT("LowHealthLeftInk"), Colors.Ink,
		FAnchors(0.f, 0.f, 0.f, 1.f), FMargin(8.f, 8.f, 3.f, -8.f));
	AddBand(TEXT("LowHealthRightVital"), Colors.Vital,
		FAnchors(1.f, 0.f, 1.f, 1.f), FMargin(-8.f, 0.f, 8.f, 0.f));
	AddBand(TEXT("LowHealthRightInk"), Colors.Ink,
		FAnchors(1.f, 0.f, 1.f, 1.f), FMargin(-11.f, 8.f, 3.f, -8.f));

	UCanvasPanelSlot* FrameSlot = Root->AddChildToCanvas(LowHealthFrame);
	FrameSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	FrameSlot->SetOffsets(FMargin(0.f));
	FrameSlot->SetZOrder(100);
}

// ---------------------------------------------------------------------------
// Smoke Test Support
// ---------------------------------------------------------------------------

int32 UMordecaiCombatHUDWidget::GetBoundChildCount() const
{
	int32 Count = 0;
	if (IndicatorLayer) Count++;
	if (DamagePopCanvas) Count++;
	if (GaugePlate) Count++;
	if (HealthBar) Count++;
	if (StaminaBar) Count++;
	if (PostureBar) Count++;
	if (SpellPointsBar) Count++;
	if (StatusEffectBar) Count++;
	if (SpellCooldownA) Count++;
	if (SpellCooldownB) Count++;
	if (SpellCooldownC) Count++;
	if (SpellCooldownD) Count++;
	if (ComboCounter) Count++;
	if (CombatFeedback) Count++;
	if (KillCounter) Count++;
	if (TallyRailHead) Count++;
	if (PickupPrompt) Count++;
	if (EquippedWeaponWidget) Count++;
	if (LowHealthFrame) Count++;
	if (AimCursorRoot) Count++;
	return Count;
}

UWidget* UMordecaiCombatHUDWidget::GetNamedWidget(UUserWidget* Owner, FName WidgetName) const
{
	UUserWidget* SearchOwner = Owner ? Owner : const_cast<UMordecaiCombatHUDWidget*>(this);
	return SearchOwner && SearchOwner->WidgetTree
		? SearchOwner->WidgetTree->FindWidget(WidgetName)
		: nullptr;
}

void UMordecaiCombatHUDWidget::SetHUDMargin(float InMargin)
{
	HUDMargin = InMargin >= 64.f ? 96.f : 32.f;
	const float Shift = HUDMargin - 32.f;
	auto Move = [](UWidget* Widget, const FVector2D& Position)
	{
		if (UCanvasPanelSlot* Slot = Widget ? Cast<UCanvasPanelSlot>(Widget->Slot) : nullptr)
		{
			Slot->SetPosition(Position);
		}
	};

	Move(GaugePlate, FVector2D(HUDMargin));
	UMordecaiSpellCooldownWidget* Cooldowns[] = {
		SpellCooldownA, SpellCooldownB, SpellCooldownC, SpellCooldownD
	};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Cooldowns); ++Index)
	{
		Move(Cooldowns[Index], FVector2D(HUDMargin + Index * 88.f, 216.f + Shift));
	}
	Move(StatusEffectBar, FVector2D(HUDMargin, 318.f + Shift));
	Move(TallyRailHead, FVector2D(-HUDMargin, HUDMargin));
	Move(PickupPrompt, FVector2D(90.f, -36.f - Shift));
	Move(EquippedWeaponWidget, FVector2D(-HUDMargin));
}

float UMordecaiCombatHUDWidget::GetTopCenterSafeWidth() const
{
	// TODO(DECISION): BossBar/Banner owns this proposal. It returns the 1920-wide design canvas
	// after reserving the 456px gauge, the active edge margin and a 16px gutter on both sides:
	// 912px at the normal 32px margin and 784px at the TV-safe 96px margin.
	return FMath::Max(0.f, 1920.f - 2.f * (HUDMargin + 456.f + 16.f));
}

void UMordecaiCombatHUDWidget::SetCombatTextSize(const int32 TextSizeIndex)
{
	const MordecaiHUDConstants::FCombatCalloutLayout Layout =
		MordecaiHUDConstants::GetCombatCalloutLayout(
			FMath::Clamp(TextSizeIndex, 0, 2));
	if (CombatFeedback)
	{
		CombatFeedback->SetCalloutFontSize(Layout.FontSizePt);
		if (UCanvasPanelSlot* CalloutSlot =
			Cast<UCanvasPanelSlot>(CombatFeedback->Slot))
		{
			CalloutSlot->SetPosition(FVector2D(0.f, Layout.BottomFromCenterPx));
			CalloutSlot->SetSize(FVector2D(520.f, Layout.SlotHeightPx));
			CalloutSlot->SetAlignment(FVector2D(0.5f, 1.f));
		}
	}
	if (UCanvasPanelSlot* ComboSlot = ComboCounter
		? Cast<UCanvasPanelSlot>(ComboCounter->Slot)
		: nullptr)
	{
		ComboSlot->SetPosition(FVector2D(0.f, Layout.ComboTopFromCenterPx));
	}
}

// ---------------------------------------------------------------------------
// ASC Binding
// ---------------------------------------------------------------------------

void UMordecaiCombatHUDWidget::BindToASC(UAbilitySystemComponent* ASC)
{
	if (!ASC)
	{
		return;
	}
	if (UAbilitySystemComponent* Previous = BoundASC.Get())
	{
		Previous->GetGameplayAttributeValueChangeDelegate(
			UMordecaiAttributeSet::GetHealthAttribute()).RemoveAll(this);
		Previous->GetGameplayAttributeValueChangeDelegate(
			UMordecaiAttributeSet::GetMaxHealthAttribute()).RemoveAll(this);
	}
	BoundASC = ASC;
	ASC->GetGameplayAttributeValueChangeDelegate(UMordecaiAttributeSet::GetHealthAttribute())
		.AddUObject(this, &ThisClass::OnHUDHealthChanged);
	ASC->GetGameplayAttributeValueChangeDelegate(UMordecaiAttributeSet::GetMaxHealthAttribute())
		.AddUObject(this, &ThisClass::OnHUDMaxHealthChanged);
	bool bFound = false;
	CachedHUDHealth = ASC->GetGameplayAttributeValue(
		UMordecaiAttributeSet::GetHealthAttribute(), bFound);
	if (!bFound)
	{
		CachedHUDHealth = 0.f;
	}
	CachedHUDMaxHealth = ASC->GetGameplayAttributeValue(
		UMordecaiAttributeSet::GetMaxHealthAttribute(), bFound);
	if (!bFound)
	{
		CachedHUDMaxHealth = 0.f;
	}
	UpdateLowHealthFrame();

	// Core resource bars (US-052)
	if (HealthBar)
	{
		HealthBar->BindToASC(ASC);
	}
	if (StaminaBar)
	{
		StaminaBar->BindToASC(ASC);
	}
	if (PostureBar)
	{
		PostureBar->BindToASC(ASC);
	}

	// Spell HUD (US-055)
	if (SpellPointsBar)
	{
		SpellPointsBar->BindToASC(ASC);
	}
	if (StatusEffectBar)
	{
		StatusEffectBar->BindToASC(ASC);
	}
	// Note: SpellCooldownA-D are bound individually via BindToCooldownTag()
	// from the player controller or experience setup, since each slot needs
	// its specific cooldown tag and duration.

	// Combat feedback (US-061)
	if (ComboCounter)
	{
		ComboCounter->BindToASC(ASC);
	}
	if (CombatFeedback)
	{
		CombatFeedback->BindToASC(ASC);
	}

	// Kill counter (US-063)
	if (KillCounter)
	{
		KillCounter->BindToASC(ASC);
	}
}

void UMordecaiCombatHUDWidget::BindSpellCooldownSlots(
	UAbilitySystemComponent* ASC,
	const TArray<TObjectPtr<UMordecaiSpellDataAsset>>& SpellDataAssets)
{
	auto BindSlot = [ASC, &SpellDataAssets](
		UMordecaiSpellCooldownWidget* Widget,
		const int32 SlotIndex)
	{
		if (!Widget)
		{
			return;
		}
		const UMordecaiSpellDataAsset* Data =
			SpellDataAssets.IsValidIndex(SlotIndex) ? SpellDataAssets[SlotIndex].Get() : nullptr;
		Widget->ConfigureFromSpellData(const_cast<UMordecaiSpellDataAsset*>(Data));
		Widget->BindToCooldownTag(
			ASC,
			Data ? Data->CooldownTag : FGameplayTag(),
			Data ? Data->CooldownDuration : 0.f);
	};

	UMordecaiSpellCooldownWidget* CooldownWidgets[] = {
		SpellCooldownA,
		SpellCooldownB,
		SpellCooldownC,
		SpellCooldownD,
	};
	for (int32 SlotIndex = 0; SlotIndex < UE_ARRAY_COUNT(CooldownWidgets); ++SlotIndex)
	{
		BindSlot(CooldownWidgets[SlotIndex], SlotIndex);
	}
}

void UMordecaiCombatHUDWidget::BindToEquipmentComponent(UMordecaiEquipmentComponent* Equipment)
{
	BoundEquipment = Equipment;
	if (EquippedWeaponWidget)
	{
		EquippedWeaponWidget->BindToEquipmentComponent(Equipment);
	}
}

void UMordecaiCombatHUDWidget::BindToInteraction(UMordecaiPickupInteractionComponent* Interaction)
{
	BoundInteraction = Interaction;
	if (PickupPrompt)
	{
		PickupPrompt->BindToInteraction(Interaction);
	}
}

void UMordecaiCombatHUDWidget::OnHUDHealthChanged(const FOnAttributeChangeData& Data)
{
	CachedHUDHealth = Data.NewValue;
	UpdateLowHealthFrame();
}

void UMordecaiCombatHUDWidget::OnHUDMaxHealthChanged(const FOnAttributeChangeData& Data)
{
	CachedHUDMaxHealth = Data.NewValue;
	UpdateLowHealthFrame();
}

void UMordecaiCombatHUDWidget::UpdateLowHealthFrame()
{
	if (!LowHealthFrame)
	{
		return;
	}
	const float HealthRatio = CachedHUDMaxHealth > 0.f
		? CachedHUDHealth / CachedHUDMaxHealth
		: 1.f;
	LowHealthFrame->SetRenderOpacity(1.f);
	LowHealthFrame->SetVisibility(
		HealthRatio <= MordecaiHUDConstants::LowHealthThreshold
			? ESlateVisibility::HitTestInvisible
			: ESlateVisibility::Collapsed);
}

void UMordecaiCombatHUDWidget::UpdateLowHealthRimForTime(float TimeSeconds)
{
	if (!CachedGaugeRim)
	{
		CachedGaugeRim = WidgetTree
			? Cast<UBorder>(WidgetTree->FindWidget(TEXT("GaugePlate_Rim")))
			: nullptr;
	}
	if (!CachedGaugeRim)
	{
		return;
	}
	const bool bLowHealth = CachedHUDMaxHealth > 0.f
		&& CachedHUDHealth / CachedHUDMaxHealth <= MordecaiHUDConstants::LowHealthThreshold;
	const bool bVitalStep = bLowHealth && FMath::Fmod(FMath::Max(0.f, TimeSeconds), 1.f) < 0.5f;
	if (!bRimStepInitialized || bVitalStep != bLastRimVitalStep)
	{
		FSlateBrush Brush = CachedGaugeRim->Background;
		Brush.TintColor = FSlateColor(
			bVitalStep ? CurrentThemeColors.Vital : CurrentThemeColors.Rim);
		CachedGaugeRim->SetBrush(Brush);
		CachedGaugeRim->SetBrushColor(FLinearColor::White);
		bLastRimVitalStep = bVitalStep;
		bRimStepInitialized = true;
	}
}

void UMordecaiCombatHUDWidget::ApplyTheme(
	EMordecaiUITheme Theme,
	const FMordecaiUIThemeColors& Colors)
{
	CurrentTheme = Theme;
	CurrentThemeColors = Colors;
	bDamagePopThemeDirty = true;
	if (GaugePlate)
	{
		FMordecaiUIPrimitiveBuilder::Apply(
			GaugePlate,
			FMordecaiUIPrimitiveBuilder::Plate(
				Colors, EMordecaiUIPrintDepth::HUD, Theme));
	}
	if (TallyRailHead)
	{
		FMordecaiUIPrimitiveBuilder::Apply(
			TallyRailHead,
			FMordecaiUIPrimitiveBuilder::Plate(
				Colors, EMordecaiUIPrintDepth::HUD, Theme));
	}
	CachedGaugeRim = WidgetTree
		? Cast<UBorder>(WidgetTree->FindWidget(TEXT("GaugePlate_Rim")))
		: nullptr;
	bRimStepInitialized = false;
	auto RetintBand = [this](const TCHAR* Name, const FLinearColor& Color)
	{
		if (UBorder* Band = WidgetTree ? Cast<UBorder>(WidgetTree->FindWidget(FName(Name))) : nullptr)
		{
			Band->SetBrushColor(Color);
		}
	};
	RetintBand(TEXT("LowHealthTopVital"), Colors.Vital);
	RetintBand(TEXT("LowHealthBottomVital"), Colors.Vital);
	RetintBand(TEXT("LowHealthLeftVital"), Colors.Vital);
	RetintBand(TEXT("LowHealthRightVital"), Colors.Vital);
	RetintBand(TEXT("LowHealthTopInk"), Colors.Ink);
	RetintBand(TEXT("LowHealthBottomInk"), Colors.Ink);
	RetintBand(TEXT("LowHealthLeftInk"), Colors.Ink);
	RetintBand(TEXT("LowHealthRightInk"), Colors.Ink);
	UpdateLowHealthRimForTime(GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f);
}
