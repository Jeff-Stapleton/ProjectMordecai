// Project Mordecai — Tin Tally Expedition Select Screen (US-112)

#include "Mordecai/UI/MordecaiExpeditionSelectScreen.h"

#include "Blueprint/WidgetTree.h"
#include "CommonSessionSubsystem.h"
#include "CommonTextBlock.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/AssetManager.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "GameModes/LyraUserFacingExperienceDefinition.h"
#include "InputCoreTypes.h"
#include "Mordecai/UI/TinTally/MordecaiKeycapWidget.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeBinding.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeSubsystem.h"
#include "Mordecai/UI/TinTally/MordecaiUITypography.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiExpeditionSelectScreen)

#define LOCTEXT_NAMESPACE "MordecaiExpeditionSelectScreen"

namespace
{
	FSlateBrush MakeExpRoundedBrush(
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
		Brush.OutlineSettings.bUseBrushTransparency = true;
		return Brush;
	}

	UTexture2D* LoadExpLockGlyph()
	{
		return LoadObject<UTexture2D>(
			nullptr,
			TEXT("/MordecaiCore/UI/TinTally/Textures/Glyphs/T_UI_Glyph_lock.T_UI_Glyph_lock"));
	}
}

UMordecaiExpeditionSelectScreen::UMordecaiExpeditionSelectScreen(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bIsBackHandler = true;
	bIsBackActionDisplayedInActionBar = false;
	ExpeditionCardClass = UMordecaiExpeditionCard::StaticClass();
}

FText UMordecaiExpeditionSelectScreen::GetHeaderCopy()
{
	return LOCTEXT("Header", "Choose an Expedition");
}

FText UMordecaiExpeditionSelectScreen::GetKickerCopy()
{
	return LOCTEXT("Kicker", "EXPEDITION");
}

FText UMordecaiExpeditionSelectScreen::GetStartCopy()
{
	return LOCTEXT("Start", "Start");
}

FText UMordecaiExpeditionSelectScreen::GetMoveCopy()
{
	return LOCTEXT("Move", "Move");
}

FText UMordecaiExpeditionSelectScreen::GetBackCopy()
{
	return LOCTEXT("Back", "Back");
}

FText UMordecaiExpeditionSelectScreen::GetEmptyStateCopy()
{
	return LOCTEXT("EmptyState", "No expeditions available.");
}

bool UMordecaiExpeditionSelectScreen::IsMordecaiPlaylistPath(const FString& AssetPath)
{
	return AssetPath.StartsWith(TEXT("/MordecaiCore/"), ESearchCase::IgnoreCase);
}

TArray<FMordecaiExpeditionDescriptor> UMordecaiExpeditionSelectScreen::FilterMordecaiPlaylists(
	const TArray<FMordecaiExpeditionDescriptor>& Candidates,
	bool bIncludeDevOnly)
{
	TArray<FMordecaiExpeditionDescriptor> Result;
	Result.Reserve(Candidates.Num());
	for (const FMordecaiExpeditionDescriptor& Candidate : Candidates)
	{
		if (!IsMordecaiPlaylistPath(Candidate.AssetPath))
		{
			continue;
		}
		if (!Candidate.bShowInFrontEnd)
		{
			continue;
		}
		if (Candidate.bIsDevOnly && !bIncludeDevOnly)
		{
			continue;
		}
		Result.Add(Candidate);
	}
	return Result;
}

FMordecaiExpeditionDescriptor UMordecaiExpeditionSelectScreen::MakeDescriptorFromDefinition(
	const ULyraUserFacingExperienceDefinition* Definition,
	const FString& AssetPathOverride,
	bool bIsDevOnly)
{
	FMordecaiExpeditionDescriptor Desc;
	if (!Definition)
	{
		return Desc;
	}
	Desc.AssetPath = AssetPathOverride.IsEmpty() ? Definition->GetPathName() : AssetPathOverride;
	Desc.MapID = Definition->MapID;
	Desc.ExperienceID = Definition->ExperienceID;
	Desc.TileTitle = Definition->TileTitle;
	Desc.TileSubTitle = Definition->TileSubTitle;
	Desc.TileDescription = Definition->TileDescription;
	Desc.TileIcon = Definition->TileIcon;
	Desc.bIsDefaultExperience = Definition->bIsDefaultExperience;
	Desc.bShowInFrontEnd = Definition->bShowInFrontEnd;
	Desc.bIsDevOnly = bIsDevOnly;
	Desc.SourceDefinition = Definition;
	return Desc;
}

bool UMordecaiExpeditionSelectScreen::IsDevOnlyPlaylistAsset(
	const ULyraUserFacingExperienceDefinition* Definition,
	const FAssetData* AssetData)
{
	(void)Definition;
	(void)AssetData;
	return false;
}

UCommonSession_HostSessionRequest* UMordecaiExpeditionSelectScreen::CreateOfflineSessionRequest(
	const FMordecaiExpeditionDescriptor& Descriptor) const
{
	(void)Descriptor;
	return nullptr;
}

UMordecaiExpeditionCard* UMordecaiExpeditionSelectScreen::GetFocusedCard() const
{
	return nullptr;
}

UWidget* UMordecaiExpeditionSelectScreen::GetHeaderTagWidget() const { return HeaderTagBorder; }
UWidget* UMordecaiExpeditionSelectScreen::GetRailWidget() const { return RailImage; }
UWidget* UMordecaiExpeditionSelectScreen::GetLockedSlotWidget() const { return LockedSlotBorder; }
UWidget* UMordecaiExpeditionSelectScreen::GetEmptyStateWidget() const { return EmptyStateTag; }

bool UMordecaiExpeditionSelectScreen::Initialize()
{
	const bool bInitializedNow = Super::Initialize();
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	ApplyTheme(CurrentTheme, CurrentThemeColors);
	RebuildCards();
	return bInitializedNow;
}

void UMordecaiExpeditionSelectScreen::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	ApplyTheme(CurrentTheme, CurrentThemeColors);
	RebuildCards();
}

void UMordecaiExpeditionSelectScreen::NativeConstruct()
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

	if (!bHasExplicitExpeditions)
	{
		RefreshPlaylistsFromAssetManager();
	}
	else
	{
		RebuildCards();
	}
}

void UMordecaiExpeditionSelectScreen::NativeDestruct()
{
	MordecaiUIThemeBinding::Unbind(BoundThemeSubsystem, ThemeChangedHandle);
	Super::NativeDestruct();
}

UWidget* UMordecaiExpeditionSelectScreen::NativeGetDesiredFocusTarget() const
{
	for (UMordecaiExpeditionCard* Card : PrimaryCards)
	{
		if (Card && Card->GetExpeditionDescriptor().bIsDefaultExperience)
		{
			return Card;
		}
	}
	if (PrimaryCards.Num() > 0 && PrimaryCards[0])
	{
		return PrimaryCards[0];
	}
	if (DevCardWidgets.Num() > 0 && DevCardWidgets[0])
	{
		return DevCardWidgets[0];
	}
	return nullptr;
}

TOptional<FUIInputConfig> UMordecaiExpeditionSelectScreen::GetDesiredInputConfig() const
{
	return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture, EMouseLockMode::DoNotLock, false);
}

bool UMordecaiExpeditionSelectScreen::NativeOnHandleBackAction()
{
	TriggerBackToTitle();
	return true;
}

FReply UMordecaiExpeditionSelectScreen::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
	{
		TriggerBackToTitle();
		return FReply::Handled();
	}
	if (Key == EKeys::Left || Key == EKeys::Gamepad_DPad_Left)
	{
		MoveFocusHorizontal(-1);
		return FReply::Handled();
	}
	if (Key == EKeys::Right || Key == EKeys::Gamepad_DPad_Right)
	{
		MoveFocusHorizontal(+1);
		return FReply::Handled();
	}
	if (Key == EKeys::Up || Key == EKeys::Gamepad_DPad_Up)
	{
		MoveFocusVerticalInDevColumn(-1);
		return FReply::Handled();
	}
	if (Key == EKeys::Down || Key == EKeys::Gamepad_DPad_Down)
	{
		MoveFocusVerticalInDevColumn(+1);
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UMordecaiExpeditionSelectScreen::RefreshPlaylistsFromAssetManager()
{
	TArray<FMordecaiExpeditionDescriptor> Found;
	if (UAssetManager* AssetManager = UAssetManager::GetIfInitialized())
	{
		TArray<FPrimaryAssetId> PlaylistIds;
		AssetManager->GetPrimaryAssetIdList(FPrimaryAssetType(TEXT("LyraUserFacingExperienceDefinition")), PlaylistIds);
		for (const FPrimaryAssetId& AssetId : PlaylistIds)
		{
			FAssetData AssetData;
			if (!AssetManager->GetPrimaryAssetData(AssetId, AssetData))
			{
				continue;
			}
			const FString PackagePath = AssetData.PackageName.ToString();
			if (!IsMordecaiPlaylistPath(PackagePath))
			{
				continue;
			}
			if (const ULyraUserFacingExperienceDefinition* Def =
				Cast<ULyraUserFacingExperienceDefinition>(AssetData.GetAsset()))
			{
				Found.Add(MakeDescriptorFromDefinition(Def, PackagePath, false));
			}
		}
	}

	bHasExplicitExpeditions = true;
	SetExpeditions(Found);
}

void UMordecaiExpeditionSelectScreen::SetExpeditions(const TArray<FMordecaiExpeditionDescriptor>& InDescriptors)
{
	SetExpeditionsDirect(InDescriptors, true);
}

void UMordecaiExpeditionSelectScreen::SetExpeditionsDirect(
	const TArray<FMordecaiExpeditionDescriptor>& InDescriptors,
	bool bApplyPathFilter)
{
	bHasExplicitExpeditions = true;

#if UE_BUILD_SHIPPING
	const bool bIncludeDevOnly = false;
#else
	const bool bIncludeDevOnly = true;
#endif

	if (bApplyPathFilter)
	{
		DisplayedExpeditions = FilterMordecaiPlaylists(InDescriptors, bIncludeDevOnly);
	}
	else
	{
		DisplayedExpeditions.Reset();
		for (const FMordecaiExpeditionDescriptor& Desc : InDescriptors)
		{
			if (!Desc.bShowInFrontEnd)
			{
				continue;
			}
			if (Desc.bIsDevOnly && !bIncludeDevOnly)
			{
				continue;
			}
			DisplayedExpeditions.Add(Desc);
		}
	}

	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	RebuildCards();
}

TArray<UMordecaiExpeditionCard*> UMordecaiExpeditionSelectScreen::GetExpeditionCards() const
{
	TArray<UMordecaiExpeditionCard*> Result;
	for (UMordecaiExpeditionCard* Card : PrimaryCards)
	{
		if (Card)
		{
			Result.Add(Card);
		}
	}
	return Result;
}

TArray<UMordecaiExpeditionCard*> UMordecaiExpeditionSelectScreen::GetDevCards() const
{
	TArray<UMordecaiExpeditionCard*> Result;
	for (UMordecaiExpeditionCard* Card : DevCardWidgets)
	{
		if (Card)
		{
			Result.Add(Card);
		}
	}
	return Result;
}

TArray<FMordecaiFrontEndActionBinding> UMordecaiExpeditionSelectScreen::GetRegisteredActionBindings() const
{
	TArray<FMordecaiFrontEndActionBinding> Bindings;
	for (const FMordecaiExpeditionDescriptor& Desc : DisplayedExpeditions)
	{
		FMordecaiFrontEndActionBinding StartBinding;
		StartBinding.ActionId = FName(*FString::Printf(TEXT("Start_%s"), *Desc.TileTitle.ToString()));
		StartBinding.DisplayLabel = Desc.TileTitle;
		StartBinding.RouteTarget = TEXT("MordecaiExpeditionStart");
		StartBinding.bEnabled = true;
		StartBinding.bFocusable = true;
		Bindings.Add(StartBinding);
	}

	FMordecaiFrontEndActionBinding BackBinding;
	BackBinding.ActionId = TEXT("Back");
	BackBinding.DisplayLabel = GetBackCopy();
	BackBinding.RouteTarget = TEXT("MordecaiTitleScreen");
	BackBinding.bEnabled = true;
	BackBinding.bFocusable = true;
	Bindings.Add(BackBinding);

	return Bindings;
}

void UMordecaiExpeditionSelectScreen::TriggerStartForDescriptor(const FMordecaiExpeditionDescriptor& Descriptor)
{
	LastStartedDescriptor = Descriptor;
	bHasStartedExpedition = true;
	OnExpeditionStartRequested.Broadcast(Descriptor);
	OnExpeditionStartRequestedNative.Broadcast(Descriptor);
	HandleExpeditionStartRequested(Descriptor);
}

void UMordecaiExpeditionSelectScreen::HandleExpeditionStartRequested(const FMordecaiExpeditionDescriptor& Descriptor)
{
	if (bSuppressDefaultSessionStart)
	{
		return;
	}
	if (!Descriptor.SourceDefinition)
	{
		return;
	}
	UGameInstance* GameInstance = GetGameInstance();
	UCommonSessionSubsystem* SessionSubsystem = GameInstance ? GameInstance->GetSubsystem<UCommonSessionSubsystem>() : nullptr;
	if (!SessionSubsystem)
	{
		return;
	}
	if (UCommonSession_HostSessionRequest* Request = Descriptor.SourceDefinition->CreateHostingRequest(this))
	{
		// Offline single-player start only: no host/join/lobby UI is offered (#60)
		Request->OnlineMode = ECommonSessionOnlineMode::Offline;
		Request->bUseLobbies = false;
		bDefaultSessionStartAttempted = true;
		SessionSubsystem->HostSession(GetOwningPlayer(), Request);
	}
}

void UMordecaiExpeditionSelectScreen::TriggerBackToTitle()
{
	OnBackRequestedNative.Broadcast();
	DeactivateWidget();
}

bool UMordecaiExpeditionSelectScreen::IsEmptyStateVisible() const
{
	return EmptyStateTag && EmptyStateTag->GetVisibility() != ESlateVisibility::Collapsed
		&& EmptyStateTag->GetVisibility() != ESlateVisibility::Hidden;
}

bool UMordecaiExpeditionSelectScreen::IsDevColumnVisible() const
{
	return DevColumn && DevColumn->GetVisibility() != ESlateVisibility::Collapsed
		&& DevColumn->GetVisibility() != ESlateVisibility::Hidden;
}

bool UMordecaiExpeditionSelectScreen::IsLockedSlotFocusable() const
{
	return LockedSlotBorder ? LockedSlotBorder->GetIsEnabled() : false;
}

void UMordecaiExpeditionSelectScreen::ApplyExplicitTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	ApplyTheme(Theme, Colors);
}

void UMordecaiExpeditionSelectScreen::BuildDefaultLayout()
{
	if (!WidgetTree)
	{
		return;
	}

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ExpeditionRootCanvas"));
	WidgetTree->RootWidget = Root;

	// Veil backdrop (never blurred, covers screen)
	VeilBackground = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("VeilBackground"));
	if (UCanvasPanelSlot* VeilSlot = Root->AddChildToCanvas(VeilBackground))
	{
		VeilSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		VeilSlot->SetOffsets(FMargin(0.f));
	}

	// Single light cord from top edge into header eyelet at centre (182, 104)
	HeaderCordImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("HeaderCordImage"));
	if (UCanvasPanelSlot* CordSlot = Root->AddChildToCanvas(HeaderCordImage))
	{
		CordSlot->SetPosition(FVector2D(179.f, 0.f));
		CordSlot->SetSize(FVector2D(6.f, 104.f));
	}

	// Header tag at (160, 72), height 64
	HeaderTagBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("HeaderTagBorder"));
	HeaderTagBorder->SetPadding(FMargin(56.f, 12.f, 28.f, 12.f));
	if (UCanvasPanelSlot* HeaderSlot = Root->AddChildToCanvas(HeaderTagBorder))
	{
		HeaderSlot->SetPosition(FVector2D(160.f, 72.f));
		HeaderSlot->SetAutoSize(true);
	}

	HeaderText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("HeaderText"));
	MordecaiUITypography::Apply(HeaderText, TEXT("tally_heading"));
	HeaderText->SetText(GetHeaderCopy());
	HeaderTagBorder->AddChild(HeaderText);

	// Rail at (136, 200), 1648 x 20 with overhanging caps to x 120..1800
	RailCapLeft = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("RailCapLeft"));
	if (UCanvasPanelSlot* CapL = Root->AddChildToCanvas(RailCapLeft))
	{
		CapL->SetPosition(FVector2D(120.f, 196.f));
		CapL->SetSize(FVector2D(24.f, 28.f));
	}
	RailCapRight = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("RailCapRight"));
	if (UCanvasPanelSlot* CapR = Root->AddChildToCanvas(RailCapRight))
	{
		CapR->SetPosition(FVector2D(1776.f, 196.f));
		CapR->SetSize(FVector2D(24.f, 28.f));
	}
	RailImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("RailImage"));
	if (UCanvasPanelSlot* RailSlot = Root->AddChildToCanvas(RailImage))
	{
		RailSlot->SetPosition(FVector2D(136.f, 200.f));
		RailSlot->SetSize(FVector2D(1648.f, 20.f));
	}

	// Primary playlist CardRow at (160, 252)
	UHorizontalBox* CardRowBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("CardRow"));
	CardRow = CardRowBox;
	if (UCanvasPanelSlot* RowSlot = Root->AddChildToCanvas(CardRowBox))
	{
		RowSlot->SetPosition(FVector2D(160.f, 252.f));
		RowSlot->SetAutoSize(true);
	}

	// Empty state (.tt-empty enamel tag, no grommet) shown inside CardRow when 0 playlists exist
	EmptyStateTag = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("EmptyStateTag"));
	EmptyStateTag->SetPadding(FMargin(28.f, 18.f));
	EmptyStateTag->SetVisibility(ESlateVisibility::Collapsed);
	EmptyStateText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("EmptyStateText"));
	MordecaiUITypography::Apply(EmptyStateText, TEXT("ui_title"));
	EmptyStateText->SetText(GetEmptyStateCopy());
	EmptyStateTag->AddChild(EmptyStateText);
	CardRowBox->AddChildToHorizontalBox(EmptyStateTag);

	// Locked Continue / New Game slot at (800, 252), 360 x 604 — non-focusable, disabled
	LockedSlotBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("LockedSlotBorder"));
	LockedSlotBorder->SetIsEnabled(false);
	LockedSlotBorder->SetPadding(FMargin(0.f));
	if (UCanvasPanelSlot* LockedSlot = Root->AddChildToCanvas(LockedSlotBorder))
	{
		LockedSlot->SetPosition(FVector2D(800.f, 252.f));
		LockedSlot->SetSize(FVector2D(360.f, 604.f));
	}

	UVerticalBox* LockedCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("LockedSlotColumn"));
	LockedSlotBorder->AddChild(LockedCol);

	LockedStubBand = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("LockedStubBand"));
	LockedStubBand->SetPadding(FMargin(20.f, 16.f));
	LockedKickerText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("LockedKickerText"));
	MordecaiUITypography::Apply(LockedKickerText, TEXT("kicker"));
	LockedKickerText->SetText(LOCTEXT("SaveKicker", "SAVE"));
	LockedStubBand->AddChild(LockedKickerText);
	LockedCol->AddChildToVerticalBox(LockedStubBand);

	UVerticalBox* LockedBody = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("LockedBody"));
	if (UVerticalBoxSlot* BodySlot = LockedCol->AddChildToVerticalBox(LockedBody))
	{
		BodySlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		BodySlot->SetPadding(FMargin(24.f, 28.f));
	}

	UTexture2D* LockTex = LoadExpLockGlyph();

	LockedBigGlyph = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("LockedBigGlyph"));
	if (LockTex)
	{
		FSlateBrush BigLockBrush;
		BigLockBrush.SetResourceObject(LockTex);
		BigLockBrush.ImageSize = FVector2D(64.f, 64.f);
		LockedBigGlyph->SetBrush(BigLockBrush);
	}
	if (UVerticalBoxSlot* BigGlyphSlot = LockedBody->AddChildToVerticalBox(LockedBigGlyph))
	{
		BigGlyphSlot->SetHorizontalAlignment(HAlign_Center);
		BigGlyphSlot->SetPadding(FMargin(0.f, 24.f, 0.f, 36.f));
	}

	auto AddLockedRow = [this, LockedBody, LockTex](const TCHAR* Name, const FText& Text, TObjectPtr<UImage>& OutGlyph, TObjectPtr<UCommonTextBlock>& OutText)
	{
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), FName(*FString::Printf(TEXT("LockedRow_%s"), Name)));
		OutGlyph = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), FName(*FString::Printf(TEXT("LockedGlyph_%s"), Name)));
		if (LockTex)
		{
			FSlateBrush SmallLock;
			SmallLock.SetResourceObject(LockTex);
			SmallLock.ImageSize = FVector2D(24.f, 24.f);
			OutGlyph->SetBrush(SmallLock);
		}
		if (UHorizontalBoxSlot* GSlot = Row->AddChildToHorizontalBox(OutGlyph))
		{
			GSlot->SetVerticalAlignment(VAlign_Center);
			GSlot->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
		}
		OutText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), FName(*FString::Printf(TEXT("LockedText_%s"), Name)));
		MordecaiUITypography::Apply(OutText, TEXT("tally_heading"));
		OutText->SetText(Text);
		if (UHorizontalBoxSlot* TSlot = Row->AddChildToHorizontalBox(OutText))
		{
			TSlot->SetVerticalAlignment(VAlign_Center);
		}
		if (UVerticalBoxSlot* RSlot = LockedBody->AddChildToVerticalBox(Row))
		{
			RSlot->SetHorizontalAlignment(HAlign_Center);
			RSlot->SetPadding(FMargin(0.f, 8.f));
		}
	};

	AddLockedRow(TEXT("Continue"), LOCTEXT("Continue", "Continue"), LockedContinueGlyph, LockedContinueText);
	AddLockedRow(TEXT("NewGame"), LOCTEXT("NewGame", "New Game"), LockedNewGameGlyph, LockedNewGameText);

	// .tt-empty "Coming Soon" enamel tag centered in the remainder of the locked slot
	LockedComingSoonTag = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("LockedComingSoonTag"));
	LockedComingSoonTag->SetPadding(FMargin(22.f, 10.f));
	LockedComingSoonText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("LockedComingSoonText"));
	MordecaiUITypography::Apply(LockedComingSoonText, TEXT("ui_label"));
	LockedComingSoonText->SetText(LOCTEXT("ComingSoon", "Coming Soon"));
	LockedComingSoonTag->AddChild(LockedComingSoonText);
	if (UVerticalBoxSlot* TagSlot = LockedBody->AddChildToVerticalBox(LockedComingSoonTag))
	{
		TagSlot->SetHorizontalAlignment(HAlign_Center);
		TagSlot->SetPadding(FMargin(0.f, 48.f, 0.f, 0.f));
	}

	// Dev column threaded cord at x = 1222 (behind DevColumn), hidden in Shipping
	DevCordImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("DevCordImage"));
	DevCordImage->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* DevCordSlot = Root->AddChildToCanvas(DevCordImage))
	{
		DevCordSlot->SetPosition(FVector2D(1219.f, 210.f));
		DevCordSlot->SetSize(FVector2D(6.f, 670.f));
	}
	DevCordKnotImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("DevCordKnotImage"));
	DevCordKnotImage->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* DevKnotSlot = Root->AddChildToCanvas(DevCordKnotImage))
	{
		DevKnotSlot->SetPosition(FVector2D(1215.f, 874.f));
		DevKnotSlot->SetSize(FVector2D(14.f, 14.f));
	}

	// DevColumn at (1200, 252)
	UVerticalBox* DevColBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("DevColumn"));
	DevColumn = DevColBox;
	DevColumn->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* DevSlot = Root->AddChildToCanvas(DevColBox))
	{
		DevSlot->SetPosition(FVector2D(1200.f, 252.f));
		DevSlot->SetAutoSize(true);
	}

	// Bottom-right Hint bar (-32, -32), height 52
	HintBarPlate = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ActionBar"));
	ActionBar = HintBarPlate;
	HintBarPlate->SetPadding(FMargin(18.f, 10.f));
	if (UCanvasPanelSlot* HintSlot = Root->AddChildToCanvas(HintBarPlate))
	{
		HintSlot->SetAnchors(FAnchors(1.f, 1.f, 1.f, 1.f));
		HintSlot->SetAlignment(FVector2D(1.f, 1.f));
		HintSlot->SetPosition(FVector2D(-32.f, -32.f));
		HintSlot->SetAutoSize(true);
	}

	UHorizontalBox* HintRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HintRow"));
	HintBarPlate->AddChild(HintRow);

	HintMoveLeftKey = WidgetTree->ConstructWidget<UMordecaiKeycapWidget>(UMordecaiKeycapWidget::StaticClass(), TEXT("HintMoveLeftKey"));
	HintMoveLeftKey->SetKeyBindings(EKeys::Left, EKeys::Gamepad_DPad_Left);
	if (UHorizontalBoxSlot* S = HintRow->AddChildToHorizontalBox(HintMoveLeftKey))
	{
		S->SetVerticalAlignment(VAlign_Center);
		S->SetPadding(FMargin(0.f, 0.f, 4.f, 0.f));
	}
	HintMoveRightKey = WidgetTree->ConstructWidget<UMordecaiKeycapWidget>(UMordecaiKeycapWidget::StaticClass(), TEXT("HintMoveRightKey"));
	HintMoveRightKey->SetKeyBindings(EKeys::Right, EKeys::Gamepad_DPad_Right);
	if (UHorizontalBoxSlot* S = HintRow->AddChildToHorizontalBox(HintMoveRightKey))
	{
		S->SetVerticalAlignment(VAlign_Center);
		S->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
	}
	HintMoveLabel = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("HintMoveLabel"));
	MordecaiUITypography::Apply(HintMoveLabel, TEXT("ui_label"));
	HintMoveLabel->SetText(GetMoveCopy());
	if (UHorizontalBoxSlot* S = HintRow->AddChildToHorizontalBox(HintMoveLabel))
	{
		S->SetVerticalAlignment(VAlign_Center);
		S->SetPadding(FMargin(0.f, 0.f, 20.f, 0.f));
	}

	HintStartKey = WidgetTree->ConstructWidget<UMordecaiKeycapWidget>(UMordecaiKeycapWidget::StaticClass(), TEXT("HintStartKey"));
	HintStartKey->SetKeyBindings(EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom);
	if (UHorizontalBoxSlot* S = HintRow->AddChildToHorizontalBox(HintStartKey))
	{
		S->SetVerticalAlignment(VAlign_Center);
		S->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
	}
	HintStartLabel = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("HintStartLabel"));
	MordecaiUITypography::Apply(HintStartLabel, TEXT("ui_label"));
	HintStartLabel->SetText(GetStartCopy());
	if (UHorizontalBoxSlot* S = HintRow->AddChildToHorizontalBox(HintStartLabel))
	{
		S->SetVerticalAlignment(VAlign_Center);
		S->SetPadding(FMargin(0.f, 0.f, 20.f, 0.f));
	}

	HintBackKey = WidgetTree->ConstructWidget<UMordecaiKeycapWidget>(UMordecaiKeycapWidget::StaticClass(), TEXT("HintBackKey"));
	HintBackKey->SetKeyBindings(EKeys::Escape, EKeys::Gamepad_FaceButton_Right);
	if (UHorizontalBoxSlot* S = HintRow->AddChildToHorizontalBox(HintBackKey))
	{
		S->SetVerticalAlignment(VAlign_Center);
		S->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
	}
	HintBackLabel = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("HintBackLabel"));
	MordecaiUITypography::Apply(HintBackLabel, TEXT("ui_label"));
	HintBackLabel->SetText(GetBackCopy());
	if (UHorizontalBoxSlot* S = HintRow->AddChildToHorizontalBox(HintBackLabel))
	{
		S->SetVerticalAlignment(VAlign_Center);
	}
}

void UMordecaiExpeditionSelectScreen::RebuildCards()
{
	PrimaryCards.Reset();
	DevCardWidgets.Reset();

	if (CardRow)
	{
		CardRow->ClearChildren();
	}
	if (DevColumn)
	{
		DevColumn->ClearChildren();
	}

	UClass* CardCls = ExpeditionCardClass ? ExpeditionCardClass.Get() : UMordecaiExpeditionCard::StaticClass();

	for (int32 Index = 0; Index < DisplayedExpeditions.Num(); ++Index)
	{
		const FMordecaiExpeditionDescriptor& Desc = DisplayedExpeditions[Index];
		UMordecaiExpeditionCard* Card = WidgetTree
			? WidgetTree->ConstructWidget<UMordecaiExpeditionCard>(
				CardCls, FName(*FString::Printf(TEXT("ExpeditionCard_%d"), Index)))
			: nullptr;
		if (!Card)
		{
			continue;
		}
		Card->SetCompactDevCard(Desc.bIsDevOnly);
		Card->SetExpeditionDescriptor(Desc);
		Card->ApplyExplicitTheme(CurrentTheme, CurrentThemeColors);
		Card->OnExpeditionCardClicked.AddUObject(this, &ThisClass::TriggerStartForDescriptor);

		if (Desc.bIsDevOnly)
		{
			DevCardWidgets.Add(Card);
			if (UVerticalBox* DevVBox = Cast<UVerticalBox>(DevColumn))
			{
				if (UVerticalBoxSlot* DevSlot = DevVBox->AddChildToVerticalBox(Card))
				{
					DevSlot->SetPadding(FMargin(0.f, DevCardWidgets.Num() > 1 ? 60.f : 0.f, 0.f, 0.f));
				}
			}
			else if (DevColumn)
			{
				DevColumn->AddChild(Card);
			}
		}
		else
		{
			PrimaryCards.Add(Card);
			if (UHorizontalBox* RowHBox = Cast<UHorizontalBox>(CardRow))
			{
				if (UHorizontalBoxSlot* CardSlot = RowHBox->AddChildToHorizontalBox(Card))
				{
					CardSlot->SetPadding(FMargin(PrimaryCards.Num() > 1 ? 32.f : 0.f, 0.f, 0.f, 0.f));
				}
			}
			else if (CardRow)
			{
				CardRow->AddChild(Card);
			}
		}
	}

	// Empty state shown when 0 primary playlists exist
	if (EmptyStateTag)
	{
		const bool bShowEmpty = PrimaryCards.Num() == 0;
		EmptyStateTag->SetVisibility(bShowEmpty ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (bShowEmpty && CardRow && !EmptyStateTag->GetParent())
		{
			CardRow->AddChild(EmptyStateTag);
		}
	}

	// Dev column visibility (never visible in Shipping or when empty)
#if UE_BUILD_SHIPPING
	const bool bShowDev = false;
#else
	const bool bShowDev = DevCardWidgets.Num() > 0;
#endif
	if (DevColumn)
	{
		DevColumn->SetVisibility(bShowDev ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (DevCordImage)
	{
		DevCordImage->SetVisibility(bShowDev ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (DevCordKnotImage)
	{
		DevCordKnotImage->SetVisibility(bShowDev ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UMordecaiExpeditionSelectScreen::ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	CurrentTheme = Theme;
	CurrentThemeColors = Colors;
	const float OutlineWidth = Theme == EMordecaiUITheme::HighContrast ? 4.f : 3.f;

	if (VeilBackground)
	{
		VeilBackground->SetBrushColor(Colors.Veil);
	}
	if (HeaderCordImage)
	{
		HeaderCordImage->SetBrush(MakeExpRoundedBrush(Colors.Rim, 1.f, Colors.Ink, 1.f));
	}
	if (HeaderTagBorder)
	{
		HeaderTagBorder->SetBrush(MakeExpRoundedBrush(Colors.Enamel, 10.f, Colors.Ink, OutlineWidth));
	}
	if (HeaderText)
	{
		HeaderText->SetColorAndOpacity(FSlateColor(Colors.Ink));
	}
	if (RailImage)
	{
		RailImage->SetBrush(MakeExpRoundedBrush(Colors.Plate, 10.f, Colors.Ink, OutlineWidth));
	}
	if (RailCapLeft)
	{
		RailCapLeft->SetBrush(MakeExpRoundedBrush(Colors.PlateRaised, 8.f, Colors.Ink, OutlineWidth));
	}
	if (RailCapRight)
	{
		RailCapRight->SetBrush(MakeExpRoundedBrush(Colors.PlateRaised, 8.f, Colors.Ink, OutlineWidth));
	}
	if (DevCordImage)
	{
		DevCordImage->SetBrush(MakeExpRoundedBrush(Colors.Rim, 1.f, Colors.Ink, 1.f));
	}
	if (DevCordKnotImage)
	{
		DevCordKnotImage->SetBrush(MakeExpRoundedBrush(Colors.Rim, 7.f, Colors.Ink, 2.f));
	}
	if (EmptyStateTag)
	{
		EmptyStateTag->SetBrush(MakeExpRoundedBrush(Colors.Enamel, 8.f, Colors.Ink, 2.f));
	}
	if (EmptyStateText)
	{
		EmptyStateText->SetColorAndOpacity(FSlateColor(Colors.Ink));
	}
	if (LockedSlotBorder)
	{
		LockedSlotBorder->SetBrush(MakeExpRoundedBrush(Colors.Plate, 12.f, Colors.Lip, 2.f));
	}
	if (LockedStubBand)
	{
		LockedStubBand->SetBrushColor(Colors.PlateRaised);
	}
	if (LockedKickerText)
	{
		LockedKickerText->SetColorAndOpacity(FSlateColor(Colors.TextMuted));
	}
	if (LockedContinueText)
	{
		LockedContinueText->SetColorAndOpacity(FSlateColor(Colors.TextDisabled));
	}
	if (LockedNewGameText)
	{
		LockedNewGameText->SetColorAndOpacity(FSlateColor(Colors.TextDisabled));
	}
	if (LockedBigGlyph)
	{
		LockedBigGlyph->SetColorAndOpacity(Colors.TextDisabled);
	}
	if (LockedContinueGlyph)
	{
		LockedContinueGlyph->SetColorAndOpacity(Colors.TextDisabled);
	}
	if (LockedNewGameGlyph)
	{
		LockedNewGameGlyph->SetColorAndOpacity(Colors.TextDisabled);
	}
	if (LockedComingSoonTag)
	{
		LockedComingSoonTag->SetBrush(MakeExpRoundedBrush(Colors.Enamel, 8.f, Colors.Ink, 2.f));
	}
	if (LockedComingSoonText)
	{
		LockedComingSoonText->SetColorAndOpacity(FSlateColor(Colors.Ink));
	}
	if (HintBarPlate)
	{
		HintBarPlate->SetBrush(MakeExpRoundedBrush(Colors.Plate, 10.f, Colors.Ink, OutlineWidth));
	}
	if (HintMoveLabel)
	{
		HintMoveLabel->SetColorAndOpacity(FSlateColor(Colors.Text));
	}
	if (HintStartLabel)
	{
		HintStartLabel->SetColorAndOpacity(FSlateColor(Colors.Text));
	}
	if (HintBackLabel)
	{
		HintBackLabel->SetColorAndOpacity(FSlateColor(Colors.Text));
	}
	for (UMordecaiKeycapWidget* Cap : { HintMoveLeftKey.Get(), HintMoveRightKey.Get(), HintStartKey.Get(), HintBackKey.Get() })
	{
		if (Cap)
		{
			Cap->ApplyExplicitTheme(Theme, Colors);
		}
	}
	for (UMordecaiExpeditionCard* Card : PrimaryCards)
	{
		if (Card)
		{
			Card->ApplyExplicitTheme(Theme, Colors);
		}
	}
	for (UMordecaiExpeditionCard* Card : DevCardWidgets)
	{
		if (Card)
		{
			Card->ApplyExplicitTheme(Theme, Colors);
		}
	}
}

TArray<UMordecaiExpeditionCard*> UMordecaiExpeditionSelectScreen::GetAllFocusableCards() const
{
	TArray<UMordecaiExpeditionCard*> All;
	for (UMordecaiExpeditionCard* Card : PrimaryCards)
	{
		if (Card && Card->GetIsEnabled() && Card->GetIsFocusable())
		{
			All.Add(Card);
		}
	}
	for (UMordecaiExpeditionCard* Card : DevCardWidgets)
	{
		if (Card && Card->GetIsEnabled() && Card->GetIsFocusable())
		{
			All.Add(Card);
		}
	}
	return All;
}

void UMordecaiExpeditionSelectScreen::MoveFocusHorizontal(int32 Direction)
{
	const TArray<UMordecaiExpeditionCard*> Cards = GetAllFocusableCards();
	if (Cards.Num() == 0)
	{
		return;
	}
	int32 CurrentIdx = 0;
	for (int32 i = 0; i < Cards.Num(); ++i)
	{
		if (Cards[i]->HasKeyboardFocus() || Cards[i]->HasVisualFocus())
		{
			CurrentIdx = i;
			break;
		}
	}
	const int32 NextIdx = FMath::Clamp(CurrentIdx + (Direction >= 0 ? 1 : -1), 0, Cards.Num() - 1);
	if (Cards[NextIdx])
	{
		Cards[NextIdx]->SetKeyboardFocus();
	}
}

void UMordecaiExpeditionSelectScreen::MoveFocusVerticalInDevColumn(int32 Direction)
{
	if (DevCardWidgets.Num() < 2)
	{
		return;
	}
	int32 CurrentIdx = INDEX_NONE;
	for (int32 i = 0; i < DevCardWidgets.Num(); ++i)
	{
		if (DevCardWidgets[i] && (DevCardWidgets[i]->HasKeyboardFocus() || DevCardWidgets[i]->HasVisualFocus()))
		{
			CurrentIdx = i;
			break;
		}
	}
	if (CurrentIdx == INDEX_NONE)
	{
		return;
	}
	const int32 NextIdx = FMath::Clamp(CurrentIdx + (Direction >= 0 ? 1 : -1), 0, DevCardWidgets.Num() - 1);
	if (DevCardWidgets[NextIdx])
	{
		DevCardWidgets[NextIdx]->SetKeyboardFocus();
	}
}

#undef LOCTEXT_NAMESPACE
