// Project Mordecai — Loading Screen Widget (issue #39 / US-112 Tin Tally restyle)

#include "Mordecai/UI/MordecaiLoadingScreenWidget.h"

#include "Blueprint/WidgetTree.h"
#include "CommonInputSubsystem.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"
#include "Misc/PackageName.h"
#include "Mordecai/UI/TinTally/MordecaiKeycapWidget.h"
#include "Mordecai/UI/TinTally/MordecaiTallyWidget.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeBinding.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeSubsystem.h"
#include "Mordecai/UI/TinTally/MordecaiUITypography.h"
#include "UObject/SoftObjectPath.h"
#include "UObject/UnrealType.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiLoadingScreenWidget)

DEFINE_LOG_CATEGORY_STATIC(LogMordecaiLoadingScreen, Log, All);

#define LOCTEXT_NAMESPACE "MordecaiLoadingScreen"

namespace MordecaiLoadingScreen
{
	// Persists across loading-screen instances so consecutive loads never repeat the previous tip (D5).
	static FString GLastLoadingTipText;

	static int32 FrameForElapsed(float Elapsed)
	{
		using namespace MordecaiTinTallyMotion;
		const float Wrapped = FMath::Fmod(FMath::Max(0.f, Elapsed), ThrobberLoopDurationSeconds);
		if (Wrapped < ThrobberStrokeStepSeconds)
		{
			return 1;
		}
		if (Wrapped < 2.f * ThrobberStrokeStepSeconds)
		{
			return 2;
		}
		if (Wrapped < 3.f * ThrobberStrokeStepSeconds)
		{
			return 3;
		}
		if (Wrapped < 4.f * ThrobberStrokeStepSeconds)
		{
			return 4;
		}
		if (Wrapped < 4.f * ThrobberStrokeStepSeconds + ThrobberSlashHoldSeconds)
		{
			return 5;
		}
		return 0;
	}

	static FSlateBrush MakeLoadingRoundedBrush(
		const FLinearColor& Fill,
		float Radius,
		const FLinearColor& Outline,
		float OutlineWidth)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Fill);
		Brush.OutlineSettings.CornerRadii = FVector4(Radius, Radius, Radius, Radius);
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		Brush.OutlineSettings.Color = FSlateColor(Outline);
		Brush.OutlineSettings.Width = OutlineWidth;
		Brush.OutlineSettings.bUseBrushTransparency = false;
		return Brush;
	}

	static FSlateBrush MakeTallyAtlasSlice(UTexture2D* Atlas, int32 Frame, const FVector2D& Size)
	{
		FSlateBrush Brush;
		Brush.SetResourceObject(Atlas);
		Brush.DrawAs = ESlateBrushDrawType::Image;
		Brush.ImageSize = Size;
		Brush.SetUVRegion(FBox2D(
			FVector2D(static_cast<float>(Frame) / 6.f, 0.f),
			FVector2D(static_cast<float>(Frame + 1) / 6.f, 1.f)));
		return Brush;
	}
}

// ---------------------------------------------------------------------------
// Static Helpers
// ---------------------------------------------------------------------------

FText UMordecaiLoadingScreenWidget::GetTitleText()
{
	return LOCTEXT("Title", "Project Mordecai");
}

FText UMordecaiLoadingScreenWidget::GetStatusText()
{
	return LOCTEXT("Status", "Loading...");
}

FText UMordecaiLoadingScreenWidget::GetTipLabelCopy()
{
	return LOCTEXT("TipLabel", "Tip");
}

TArray<FMordecaiLoadingTipRow> UMordecaiLoadingScreenWidget::GetDefaultLoadingTips()
{
	TArray<FMordecaiLoadingTipRow> Tips;

	{
		FMordecaiLoadingTipRow& Row = Tips.AddDefaulted_GetRef();
		Row.KBMKey = EKeys::F;
		Row.GamepadKey = EKeys::Gamepad_FaceButton_Left;
		Row.TipText = LOCTEXT("Tip_Pickup", "Pick up items. You can carry everything you find.");
	}
	{
		FMordecaiLoadingTipRow& Row = Tips.AddDefaulted_GetRef();
		Row.KBMKey = EKeys::I;
		// Keyboard-only binding ("Press I again"); excluded from random selection when Gamepad is active (D5).
		Row.GamepadKey = FKey();
		Row.TipText = LOCTEXT("Tip_Inventory", "Open your Inventory. Press I again to close it.");
	}
	{
		FMordecaiLoadingTipRow& Row = Tips.AddDefaulted_GetRef();
		Row.TipText = LOCTEXT("Tip_HeavyAttack", "Hold the attack for 0.4 s for a heavy attack.");
	}
	{
		FMordecaiLoadingTipRow& Row = Tips.AddDefaulted_GetRef();
		Row.TipText = LOCTEXT("Tip_Stamina", "Low stamina weakens your actions. It never blocks them.");
	}

	return Tips;
}

TSubclassOf<UUserWidget> UMordecaiLoadingScreenWidget::GetConfiguredLoadingScreenWidgetClass()
{
	const UClass* SettingsClass = FindObject<UClass>(nullptr, TEXT("/Script/CommonLoadingScreen.CommonLoadingScreenSettings"));
	const FStructProperty* WidgetProperty = SettingsClass ? FindFProperty<FStructProperty>(SettingsClass, TEXT("LoadingScreenWidget")) : nullptr;
	if (!WidgetProperty || WidgetProperty->Struct != TBaseStructure<FSoftClassPath>::Get())
	{
		return nullptr;
	}
	const FSoftClassPath& WidgetPath = *WidgetProperty->ContainerPtrToValuePtr<FSoftClassPath>(SettingsClass->GetDefaultObject());
	return WidgetPath.TryLoadClass<UUserWidget>();
}

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------

bool UMordecaiLoadingScreenWidget::Initialize()
{
	const bool bInitializedNow = Super::Initialize();

	// Build in Initialize() (not NativeOnInitialized) so boot loads with no player controller still have a tree.
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultContent();
	}
	return bInitializedNow;
}

void UMordecaiLoadingScreenWidget::NativeConstruct()
{
	Super::NativeConstruct();

	MordecaiUIThemeBinding::Bind(
		this,
		BoundThemeSubsystem,
		ThemeChangedHandle,
		this,
		&ThisClass::ApplyTheme);

	// The manager built this widget's Slate tree to put it on screen. Scripts/playtest_boot.py checks for this line.
	UE_LOG(LogMordecaiLoadingScreen, Log, TEXT("MordecaiLoadingScreen: shown (%s)"),
		*GetClass()->GetName());
	UE_LOG(LogMordecaiLoadingScreen, Log, TEXT("MordecaiLoadingScreen: tip=%s"),
		TipText ? *TipText->GetText().ToString() : TEXT(""));
}

void UMordecaiLoadingScreenWidget::NativeDestruct()
{
	MordecaiUIThemeBinding::Unbind(BoundThemeSubsystem, ThemeChangedHandle);
	Super::NativeDestruct();
}

void UMordecaiLoadingScreenWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bThrobberPausedForPreview)
	{
		AdvanceThrobber(InDeltaTime);
	}
}

void UMordecaiLoadingScreenWidget::SetTip(const FText& InTipText, FKey InKBMKey, FKey InGamepadKey)
{
	if (InTipText.IsEmpty())
	{
		ClearTip();
		return;
	}
	if (TipText)
	{
		TipText->SetText(InTipText);
	}
	if (TipKey)
	{
		const bool bHasKey = InKBMKey.IsValid() || InGamepadKey.IsValid();
		if (bHasKey)
		{
			TipKey->SetKeyBindings(InKBMKey, InGamepadKey);
			TipKey->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			if (TipKeySizeBox)
			{
				TipKeySizeBox->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			}
		}
		else
		{
			TipKey->SetVisibility(ESlateVisibility::Collapsed);
			if (TipKeySizeBox)
			{
				TipKeySizeBox->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
	}
	if (TipBorder)
	{
		TipBorder->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
}

void UMordecaiLoadingScreenWidget::ClearTip()
{
	if (TipText)
	{
		TipText->SetText(FText::GetEmpty());
	}
	if (TipKey)
	{
		TipKey->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (TipKeySizeBox)
	{
		TipKeySizeBox->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (TipBorder)
	{
		TipBorder->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UMordecaiLoadingScreenWidget::SelectNextRandomTip()
{
	EMordecaiKeycapDeviceFamily ActiveFamily = EMordecaiKeycapDeviceFamily::KeyboardMouse;
	// F2: ULoadingScreenManager creates this widget via CreateWidgetInstance(*GameInstance, ...) with no owning player;
	// fall back to GetGameInstance()->GetFirstGamePlayer() so Gamepad mode still excludes "Press I again".
	const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	if (!LocalPlayer)
	{
		if (const UGameInstance* GI = GetGameInstance())
		{
			LocalPlayer = GI->GetFirstGamePlayer();
		}
	}
	if (LocalPlayer)
	{
		if (const UCommonInputSubsystem* CommonInput = UCommonInputSubsystem::Get(LocalPlayer))
		{
			ActiveFamily = UMordecaiKeycapWidget::ResolveDeviceFamily(
				CommonInput->GetCurrentInputType(),
				CommonInput->GetCurrentGamepadName());
		}
	}
	SelectNextRandomTipForDevice(ActiveFamily);
}

void UMordecaiLoadingScreenWidget::SelectNextRandomTipForDevice(EMordecaiKeycapDeviceFamily DeviceFamily)
{
	TArray<FMordecaiLoadingTipRow> RawPool;
	if (LoadingTipsTable)
	{
		TArray<FMordecaiLoadingTipRow*> Rows;
		LoadingTipsTable->GetAllRows<FMordecaiLoadingTipRow>(TEXT("MordecaiLoadingTips"), Rows);
		for (const FMordecaiLoadingTipRow* Row : Rows)
		{
			if (Row && !Row->TipText.IsEmpty())
			{
				RawPool.Add(*Row);
			}
		}
	}
	if (RawPool.Num() == 0)
	{
		RawPool = GetDefaultLoadingTips();
	}

	const bool bIsGamepad = (DeviceFamily != EMordecaiKeycapDeviceFamily::KeyboardMouse);
	TArray<FMordecaiLoadingTipRow> EligiblePool;
	EligiblePool.Reserve(RawPool.Num());
	for (const FMordecaiLoadingTipRow& Row : RawPool)
	{
		// Exclude KBM-only tips (such as "Press I again") when the active input mode is Gamepad (D5).
		if (bIsGamepad && Row.KBMKey.IsValid() && !Row.GamepadKey.IsValid())
		{
			continue;
		}
		EligiblePool.Add(Row);
	}
	if (EligiblePool.Num() == 0)
	{
		ClearTip();
		return;
	}

	// Build candidate indices excluding the previous load's tip whenever another tip is available (D5).
	TArray<int32> CandidateIndices;
	CandidateIndices.Reserve(EligiblePool.Num());
	for (int32 i = 0; i < EligiblePool.Num(); ++i)
	{
		if (EligiblePool.Num() == 1 || EligiblePool[i].TipText.ToString() != MordecaiLoadingScreen::GLastLoadingTipText)
		{
			CandidateIndices.Add(i);
		}
	}
	if (CandidateIndices.Num() == 0)
	{
		CandidateIndices.Add(0);
	}

	const int32 PickedIdx = CandidateIndices[FMath::RandRange(0, CandidateIndices.Num() - 1)];
	const FMordecaiLoadingTipRow& Chosen = EligiblePool[PickedIdx];
	MordecaiLoadingScreen::GLastLoadingTipText = Chosen.TipText.ToString();
	SetTip(Chosen.TipText, Chosen.KBMKey, Chosen.GamepadKey);
}

void UMordecaiLoadingScreenWidget::SetLoadingTipsTable(UDataTable* InTable)
{
	LoadingTipsTable = InTable;
}

void UMordecaiLoadingScreenWidget::ResetLastTipForTest()
{
	MordecaiLoadingScreen::GLastLoadingTipText.Reset();
}

void UMordecaiLoadingScreenWidget::AdvanceThrobber(float DeltaSeconds)
{
	if (DeltaSeconds < 0.f)
	{
		return;
	}
	ThrobberElapsedSeconds += DeltaSeconds;
	const int32 NewFrame = MordecaiLoadingScreen::FrameForElapsed(ThrobberElapsedSeconds);
	if (NewFrame != ThrobberFrameIndex)
	{
		ThrobberFrameIndex = NewFrame;
		UpdateThrobberDisplay();
	}
}

bool UMordecaiLoadingScreenWidget::IsTipStripVisible() const
{
	if (!TipBorder)
	{
		return false;
	}
	const ESlateVisibility Vis = TipBorder->GetVisibility();
	return Vis != ESlateVisibility::Collapsed && Vis != ESlateVisibility::Hidden;
}

void UMordecaiLoadingScreenWidget::ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	ApplyTheme(Theme, Colors);
}

void UMordecaiLoadingScreenWidget::BuildDefaultContent()
{
	using namespace MordecaiLoadingScreen;

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	// 1. First child: 100% opaque full-screen plate ground
	Background = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Background"));
	if (UCanvasPanelSlot* BackgroundSlot = Root->AddChildToCanvas(Background))
	{
		BackgroundSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		BackgroundSlot->SetOffsets(FMargin(0.f));
	}

	// 2. Centered wordmark: top at y 432 on 1920x1080 (anchor 0.5, 0.40)
	TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TitleText"));
	MordecaiUITypography::Apply(TitleText, TEXT("tally_display"));
	TitleText->SetText(GetTitleText());
	TitleText->SetTextTransformPolicy(ETextTransformPolicy::ToUpper);
	TitleText->SetJustification(ETextJustify::Center);
	TitleText->SetShadowOffset(FVector2D(0.f, 5.f));
	if (UCanvasPanelSlot* TitleSlot = Root->AddChildToCanvas(TitleText))
	{
		TitleSlot->SetAnchors(FAnchors(0.5f, 0.40f, 0.5f, 0.40f));
		TitleSlot->SetAlignment(FVector2D(0.5f, 0.f));
		TitleSlot->SetPosition(FVector2D(0.f, 0.f));
		TitleSlot->SetAutoSize(true);
	}

	// 3. Status row: 44px under wordmark (y 432 + 84 + 44 = 560 -> anchor 0.5, 0.40, offset +128)
	UHorizontalBox* StatusRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("StatusRow"));
	if (UCanvasPanelSlot* StatusSlot = Root->AddChildToCanvas(StatusRow))
	{
		StatusSlot->SetAnchors(FAnchors(0.5f, 0.40f, 0.5f, 0.40f));
		StatusSlot->SetAlignment(FVector2D(0.5f, 0.f));
		StatusSlot->SetPosition(FVector2D(0.f, 128.f));
		StatusSlot->SetAutoSize(true);
	}

	// 4. Tin Tally throbber (single 32px tall bundle from cooked T_UI_TallyAtlas)
	TallyThrobber = WidgetTree->ConstructWidget<UMordecaiTallyWidget>(
		UMordecaiTallyWidget::StaticClass(), TEXT("TallyThrobber"));
	TallyThrobber->SetUsage(EMordecaiTallyUsage::LoadingThrobber);
	TallyThrobber->SetCountAndMax(1, 5);
	ConfigureThrobberAtlas();
	ThrobberElapsedSeconds = 0.f;
	ThrobberFrameIndex = 1;
	UpdateThrobberDisplay();

	if (UHorizontalBoxSlot* ThrobberSlot = StatusRow->AddChildToHorizontalBox(TallyThrobber))
	{
		ThrobberSlot->SetVerticalAlignment(VAlign_Center);
		ThrobberSlot->SetPadding(FMargin(0.f, 0.f, 16.f, 0.f));
	}

	StatusText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("StatusText"));
	MordecaiUITypography::Apply(StatusText, TEXT("ui_body"));
	StatusText->SetText(GetStatusText());
	StatusText->SetJustification(ETextJustify::Left);
	if (UHorizontalBoxSlot* StatusTextSlot = StatusRow->AddChildToHorizontalBox(StatusText))
	{
		StatusTextSlot->SetVerticalAlignment(VAlign_Center);
	}

	// 5. Bottom-center Tip strip: bottom edge at y 984 (96px from bottom of 1080)
	TipBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TipBorder"));
	TipBorder->SetPadding(FMargin(20.f, 12.f));
	if (UCanvasPanelSlot* TipSlot = Root->AddChildToCanvas(TipBorder))
	{
		TipSlot->SetAnchors(FAnchors(0.5f, 1.f, 0.5f, 1.f));
		TipSlot->SetAlignment(FVector2D(0.5f, 1.f));
		TipSlot->SetPosition(FVector2D(0.f, -96.f));
		TipSlot->SetAutoSize(true);
	}

	UHorizontalBox* TipRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("TipRow"));
	TipBorder->AddChild(TipRow);

	TipLabelText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TipLabelText"));
	MordecaiUITypography::Apply(TipLabelText, TEXT("ui_label"));
	TipLabelText->SetText(GetTipLabelCopy());
	if (UHorizontalBoxSlot* LSlot = TipRow->AddChildToHorizontalBox(TipLabelText))
	{
		LSlot->SetVerticalAlignment(VAlign_Center);
		LSlot->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
	}

	TipDivider = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TipDivider"));
	USizeBox* DivSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("TipDividerSize"));
	DivSize->SetWidthOverride(2.f);
	DivSize->SetHeightOverride(22.f);
	DivSize->AddChild(TipDivider);
	if (UHorizontalBoxSlot* DSlot = TipRow->AddChildToHorizontalBox(DivSize))
	{
		DSlot->SetVerticalAlignment(VAlign_Center);
		DSlot->SetPadding(FMargin(0.f, 0.f, 14.f, 0.f));
	}

	TipKey = WidgetTree->ConstructWidget<UMordecaiKeycapWidget>(
		UMordecaiKeycapWidget::StaticClass(), TEXT("TipKey"));
	TipKey->SetUseCenteredFrontEndPadding(true);
	TipKey->SetVisibility(ESlateVisibility::Collapsed);
	TipKeySizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("TipKeySizeBox"));
	TipKeySizeBox->SetMinDesiredWidth(32.f);
	TipKeySizeBox->SetHeightOverride(32.f);
	TipKeySizeBox->SetVisibility(ESlateVisibility::Collapsed);
	TipKeySizeBox->AddChild(TipKey);
	if (UHorizontalBoxSlot* KSlot = TipRow->AddChildToHorizontalBox(TipKeySizeBox))
	{
		KSlot->SetVerticalAlignment(VAlign_Center);
		KSlot->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
	}

	TipText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TipText"));
	MordecaiUITypography::Apply(TipText, TEXT("ui_body"));
	if (UHorizontalBoxSlot* TSlot = TipRow->AddChildToHorizontalBox(TipText))
	{
		TSlot->SetVerticalAlignment(VAlign_Center);
	}

	// Apply default Diorama theme tokens immediately (before NativeConstruct / no-player boot)
	CurrentTheme = EMordecaiUITheme::Diorama;
	CurrentThemeColors = FMordecaiUIThemeColors::MakeDiorama();
	ApplyTheme(CurrentTheme, CurrentThemeColors);

	// Try optional cooked DT_LoadingTips if no explicit table was assigned; pick a random non-repeating tip (D5).
	if (!LoadingTipsTable)
	{
		LoadingTipsTable = FindObject<UDataTable>(nullptr, TEXT("/MordecaiCore/UI/TinTally/DT_LoadingTips.DT_LoadingTips"));
		if (!LoadingTipsTable && FPackageName::DoesPackageExist(TEXT("/MordecaiCore/UI/TinTally/DT_LoadingTips")))
		{
			LoadingTipsTable = LoadObject<UDataTable>(nullptr, TEXT("/MordecaiCore/UI/TinTally/DT_LoadingTips.DT_LoadingTips"));
		}
	}
	SelectNextRandomTip();
}

void UMordecaiLoadingScreenWidget::ConfigureThrobberAtlas()
{
	if (!TallyThrobber)
	{
		return;
	}
	UTexture2D* Atlas = LoadObject<UTexture2D>(
		nullptr,
		TEXT("/MordecaiCore/UI/TinTally/Textures/T_UI_TallyAtlas.T_UI_TallyAtlas"));
	if (!Atlas)
	{
		return;
	}

	const FVector2D BundleSize(32.f, 32.f);
	TArray<FSlateBrush> LitFrames;
	TArray<FSlateBrush> GhostFrames;
	LitFrames.Reserve(6);
	GhostFrames.Reserve(6);
	for (int32 Frame = 0; Frame < 6; ++Frame)
	{
		FSlateBrush LitBrush = MordecaiLoadingScreen::MakeTallyAtlasSlice(Atlas, Frame, BundleSize);
		if (Frame == 0)
		{
			// Blank frame draws no lit strokes so only the dotted capacity ghost underneath is visible (V7).
			LitBrush.DrawAs = ESlateBrushDrawType::NoDrawType;
		}
		LitFrames.Add(LitBrush);
		// Frame 0 in T_UI_TallyAtlas is the dotted 5-stroke capacity ghost (keeps unlit strokes dotted in High Contrast, V7).
		GhostFrames.Add(MordecaiLoadingScreen::MakeTallyAtlasSlice(Atlas, 0, BundleSize));
	}
	FSlateBrush CapDot;
	CapDot.DrawAs = ESlateBrushDrawType::NoDrawType;
	TallyThrobber->SetFrameBrushes(LitFrames, GhostFrames, CapDot);
}

void UMordecaiLoadingScreenWidget::UpdateThrobberDisplay()
{
	if (TallyThrobber)
	{
		TallyThrobber->SetCountAndMax(FMath::Clamp(ThrobberFrameIndex, 0, 5), 5);
	}
}

void UMordecaiLoadingScreenWidget::ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	CurrentTheme = Theme;
	CurrentThemeColors = Colors;

	if (Background)
	{
		FLinearColor OpaquePlate = Colors.Plate;
		OpaquePlate.A = 1.f;
		Background->SetBrushColor(OpaquePlate);
	}
	if (TitleText)
	{
		TitleText->SetColorAndOpacity(FSlateColor(Colors.Text));
		TitleText->SetShadowColorAndOpacity(Colors.Ink);
	}
	if (StatusText)
	{
		StatusText->SetColorAndOpacity(FSlateColor(Colors.TextMuted));
	}
	if (TipBorder)
	{
		TipBorder->SetBrush(MordecaiLoadingScreen::MakeLoadingRoundedBrush(
			Colors.PlateRaised,
			10.f,
			Colors.Lip,
			2.f));
	}
	if (TipLabelText)
	{
		TipLabelText->SetColorAndOpacity(FSlateColor(Colors.TextMuted));
	}
	if (TipDivider)
	{
		TipDivider->SetBrushColor(Colors.Lip);
	}
	if (TipText)
	{
		TipText->SetColorAndOpacity(FSlateColor(Colors.Text));
	}
	if (TipKey)
	{
		TipKey->ApplyExplicitTheme(Theme, Colors);
	}
	if (TallyThrobber)
	{
		TallyThrobber->ApplyExplicitTheme(Theme, Colors);
	}
}

#undef LOCTEXT_NAMESPACE
