// Project Mordecai — Tin Tally Expedition Select Screen (US-112)

#include "Mordecai/UI/MordecaiExpeditionSelectScreen.h"

#include "Blueprint/WidgetTree.h"
#include "CommonButtonBase.h"
#include "CommonSessionSubsystem.h"
#include "CommonTextBlock.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ContentWidget.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/PanelWidget.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/AssetManager.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "GameModes/LyraUserFacingExperienceDefinition.h"
#include "Input/CommonUIInputTypes.h"
#include "InputCoreTypes.h"
#include "Mordecai/UI/MordecaiBoundActionBar.h"
#include "Mordecai/UI/MordecaiFrontEndPrimitives.h"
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
		Brush.OutlineSettings.bUseBrushTransparency = false;
		return Brush;
	}

	UTexture2D* LoadExpLockGlyph()
	{
		return LoadObject<UTexture2D>(
			nullptr,
			TEXT("/MordecaiCore/UI/TinTally/Textures/Glyphs/T_UI_Glyph_lock.T_UI_Glyph_lock"));
	}

	bool ParseTruthyMetadataValue(const FString& Value)
	{
		return Value.Equals(TEXT("1"))
			|| Value.Equals(TEXT("true"), ESearchCase::IgnoreCase)
			|| Value.Equals(TEXT("yes"), ESearchCase::IgnoreCase);
	}

	bool HasFocusableDescendantRecursive(const UWidget* Node)
	{
		if (!Node || Node->GetVisibility() == ESlateVisibility::Collapsed || Node->GetVisibility() == ESlateVisibility::Hidden)
		{
			return false;
		}
		if (const UButton* NativeBtn = Cast<UButton>(Node))
		{
			if (NativeBtn->GetIsEnabled() && NativeBtn->GetIsFocusable())
			{
				return true;
			}
		}
		if (const UCommonButtonBase* CommonBtn = Cast<UCommonButtonBase>(Node))
		{
			if (CommonBtn->GetIsEnabled() && CommonBtn->GetIsFocusable())
			{
				return true;
			}
		}
		if (const UUserWidget* UserW = Cast<UUserWidget>(Node))
		{
			if (UserW->GetIsEnabled() && UserW->IsFocusable())
			{
				return true;
			}
			if (UserW->WidgetTree && UserW->WidgetTree->RootWidget)
			{
				if (HasFocusableDescendantRecursive(UserW->WidgetTree->RootWidget))
				{
					return true;
				}
			}
		}
		if (const UContentWidget* ContentW = Cast<UContentWidget>(Node))
		{
			if (HasFocusableDescendantRecursive(ContentW->GetContent()))
			{
				return true;
			}
		}
		if (const UPanelWidget* Panel = Cast<UPanelWidget>(Node))
		{
			for (int32 i = 0; i < Panel->GetChildrenCount(); ++i)
			{
				if (HasFocusableDescendantRecursive(Panel->GetChildAt(i)))
				{
					return true;
				}
			}
		}
		return false;
	}
}

UMordecaiExpeditionSelectScreen::UMordecaiExpeditionSelectScreen(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// FrontEnd_Back UI action handles Escape / Gamepad B and displays in the bound action bar (P6)
	bIsBackHandler = false;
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
	// D3 (PM call 2026-12-10): ExpeditionSelect/README.md:18 .tt-empty copy is "Coming Soon".
	return LOCTEXT("EmptyState", "Coming Soon");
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
	Desc.SortOrder = GetPlaylistSortOrder(Definition);
	Desc.SourceDefinition = Definition;
	return Desc;
}

int32 UMordecaiExpeditionSelectScreen::GetPlaylistSortOrder(const ULyraUserFacingExperienceDefinition* Definition)
{
	if (!Definition)
	{
		return TNumericLimits<int32>::Max();
	}
	for (const TCHAR* Key : { TEXT("DevSortOrder"), TEXT("SortOrder") })
	{
		if (const FString* FoundVal = Definition->ExtraArgs.Find(Key))
		{
			if (!FoundVal->IsEmpty() && FoundVal->IsNumeric())
			{
				return FCString::Atoi(**FoundVal);
			}
		}
	}
	return TNumericLimits<int32>::Max();
}

bool UMordecaiExpeditionSelectScreen::IsDevOnlyPlaylistAsset(
	const ULyraUserFacingExperienceDefinition* Definition,
	const FAssetData* AssetData)
{
	// P4: dev-only playlists declare ExtraArgs["bIsDevOnly"] = "true" (or "DevOnly") on ULyraUserFacingExperienceDefinition.
	if (Definition)
	{
		for (const TCHAR* Key : { TEXT("DevOnly"), TEXT("bIsDevOnly") })
		{
			if (const FString* FoundVal = Definition->ExtraArgs.Find(Key))
			{
				if (FoundVal->IsEmpty() || ParseTruthyMetadataValue(*FoundVal))
				{
					return true;
				}
			}
		}
	}
	if (AssetData)
	{
		for (const FName TagName : { FName(TEXT("bIsDevOnly")), FName(TEXT("DevOnly")) })
		{
			FString TagVal;
			if (AssetData->GetTagValue(TagName, TagVal) && ParseTruthyMetadataValue(TagVal))
			{
				return true;
			}
		}
	}
	return false;
}

UCommonSession_HostSessionRequest* UMordecaiExpeditionSelectScreen::CreateOfflineSessionRequest(
	const FMordecaiExpeditionDescriptor& Descriptor) const
{
	if (!Descriptor.SourceDefinition)
	{
		return nullptr;
	}
	if (UCommonSession_HostSessionRequest* Request = Descriptor.SourceDefinition->CreateHostingRequest(this))
	{
		// Offline single-player start only: no host/join/lobby UI is offered (#60, AC-112.3).
		Request->OnlineMode = ECommonSessionOnlineMode::Offline;
		Request->bUseLobbies = false;
		return Request;
	}
	return nullptr;
}

UMordecaiExpeditionCard* UMordecaiExpeditionSelectScreen::GetFocusedCard() const
{
	return FocusedCard.Get();
}

UWidget* UMordecaiExpeditionSelectScreen::GetHeaderTagWidget() const { return HeaderTagBorder; }
UWidget* UMordecaiExpeditionSelectScreen::GetRailWidget() const { return RailImage; }
UWidget* UMordecaiExpeditionSelectScreen::GetLockedSlotWidget() const { return LockedSlotBorder; }
UWidget* UMordecaiExpeditionSelectScreen::GetEmptyStateWidget() const { return EmptyStateTag; }

UMordecaiKeycapWidget* UMordecaiExpeditionSelectScreen::GetHintMoveLeftKeyWidget() const
{
	return BoundActionBar ? BoundActionBar->FindHintKeycap(TEXT("FrontEnd_MoveHorizontal"), false) : nullptr;
}

UMordecaiKeycapWidget* UMordecaiExpeditionSelectScreen::GetHintMoveRightKeyWidget() const
{
	return BoundActionBar ? BoundActionBar->FindHintKeycap(TEXT("FrontEnd_MoveHorizontal"), true) : nullptr;
}

UMordecaiKeycapWidget* UMordecaiExpeditionSelectScreen::GetHintStartKeyWidget() const
{
	return BoundActionBar ? BoundActionBar->FindHintKeycap(TEXT("FrontEnd_Start"), false) : nullptr;
}

UMordecaiKeycapWidget* UMordecaiExpeditionSelectScreen::GetHintBackKeyWidget() const
{
	return BoundActionBar ? BoundActionBar->FindHintKeycap(TEXT("FrontEnd_Back"), false) : nullptr;
}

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
	RegisterFrontEndUIActions();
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
	RegisterFrontEndUIActions();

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

void UMordecaiExpeditionSelectScreen::NativeOnActivated()
{
	Super::NativeOnActivated();
	if (HintBarPlate)
	{
		HintBarPlate->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
	UMordecaiExpeditionCard* Target = FocusedCard.Get();
	if (!Target)
	{
		Target = Cast<UMordecaiExpeditionCard>(NativeGetDesiredFocusTarget());
	}
	if (Target)
	{
		SetFocusedCard(Target);
	}
}

void UMordecaiExpeditionSelectScreen::NativeOnDeactivated()
{
	if (HintBarPlate)
	{
		HintBarPlate->SetVisibility(ESlateVisibility::Collapsed);
	}
	Super::NativeOnDeactivated();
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

FReply UMordecaiExpeditionSelectScreen::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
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
	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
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
				const bool bDevOnly = IsDevOnlyPlaylistAsset(Def, &AssetData);
				Found.Add(MakeDescriptorFromDefinition(Def, PackagePath, bDevOnly));
			}
		}
	}

	// Deterministic order: primary before dev, default experience first, then explicit SortOrder, then title.
	Found.Sort([](const FMordecaiExpeditionDescriptor& A, const FMordecaiExpeditionDescriptor& B)
	{
		if (A.bIsDevOnly != B.bIsDevOnly)
		{
			return !A.bIsDevOnly;
		}
		if (A.bIsDefaultExperience != B.bIsDefaultExperience)
		{
			return A.bIsDefaultExperience;
		}
		if (A.SortOrder != B.SortOrder)
		{
			return A.SortOrder < B.SortOrder;
		}
		return A.TileTitle.ToString() < B.TileTitle.ToString();
	});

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
	UCommonSession_HostSessionRequest* Request = CreateOfflineSessionRequest(Descriptor);
	LastHostSessionRequest = Request;
	if (bSuppressDefaultSessionStart)
	{
		return;
	}
	UGameInstance* GameInstance = GetGameInstance();
	UCommonSessionSubsystem* SessionSubsystem = GameInstance ? GameInstance->GetSubsystem<UCommonSessionSubsystem>() : nullptr;
	if (!SessionSubsystem)
	{
		return;
	}
	if (Request)
	{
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
	// M3: inspect real focusable descendants inside LockedSlotBorder rather than Border::GetIsEnabled.
	return HasFocusableDescendantRecursive(LockedSlotBorder);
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

	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ExpeditionRootCanvas"));
	WidgetTree->RootWidget = RootCanvas;

	// Veil backdrop (never blurred, covers screen; theme-invariant Diorama veil so HC never recolours backdrop, V6)
	VeilBackground = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("VeilBackground"));
	if (UCanvasPanelSlot* VeilSlot = RootCanvas->AddChildToCanvas(VeilBackground))
	{
		VeilSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		VeilSlot->SetOffsets(FMargin(0.f));
	}

	// Header tag at (160, 72), height 64 with eyelet grommet at (22, 32) and vertical dashed perforation at x=44 (V4, V5)
	HeaderTagBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("HeaderTagBorder"));
	HeaderTagBorder->SetPadding(FMargin(0.f));
	if (UCanvasPanelSlot* HeaderSlot = RootCanvas->AddChildToCanvas(HeaderTagBorder))
	{
		HeaderSlot->SetPosition(FVector2D(160.f, 72.f));
		HeaderSlot->SetSize(FVector2D(440.f, 64.f));
	}

	UCanvasPanel* HeaderCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("HeaderTagCanvas"));
	HeaderTagBorder->AddChild(HeaderCanvas);

	HeaderGrommetOuter = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("HeaderGrommetOuter"));
	HeaderGrommetOuter->SetPadding(FMargin(3.f));
	if (UCanvasPanelSlot* HGSlot = HeaderCanvas->AddChildToCanvas(HeaderGrommetOuter))
	{
		HGSlot->SetAnchors(FAnchors(0.f, 0.5f, 0.f, 0.5f));
		HGSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		HGSlot->SetPosition(FVector2D(22.f, 0.f));
		HGSlot->SetSize(FVector2D(18.f, 18.f));
	}
	HeaderGrommetHole = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("HeaderGrommetHole"));
	HeaderGrommetOuter->AddChild(HeaderGrommetHole);

	HeaderPerforation = WidgetTree->ConstructWidget<UMordecaiDashedLineWidget>(
		UMordecaiDashedLineWidget::StaticClass(), TEXT("HeaderPerforation"));
	HeaderPerforation->ConfigureDash(EMordecaiDashShape::VerticalLine, CurrentThemeColors.InkMuted, 2.f, 6.f, 5.f);
	if (UCanvasPanelSlot* HPerfSlot = HeaderCanvas->AddChildToCanvas(HeaderPerforation))
	{
		HPerfSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 1.f));
		HPerfSlot->SetOffsets(FMargin(44.f, 10.f, 2.f, 10.f));
	}

	HeaderText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("HeaderText"));
	MordecaiUITypography::Apply(HeaderText, TEXT("tally_heading"));
	HeaderText->SetText(GetHeaderCopy());
	if (UCanvasPanelSlot* HTextSlot = HeaderCanvas->AddChildToCanvas(HeaderText))
	{
		HTextSlot->SetAnchors(FAnchors(0.f, 0.5f, 0.f, 0.5f));
		HTextSlot->SetAlignment(FVector2D(0.f, 0.5f));
		HTextSlot->SetPosition(FVector2D(60.f, 0.f));
		HTextSlot->SetAutoSize(true);
	}

	// Single light cord from top edge in front of header stub into header eyelet at centre (182, 104) (V5)
	HeaderCordImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("HeaderCordImage"));
	if (UCanvasPanelSlot* CordSlot = RootCanvas->AddChildToCanvas(HeaderCordImage))
	{
		CordSlot->SetPosition(FVector2D(179.f, 0.f));
		CordSlot->SetSize(FVector2D(6.f, 104.f));
		CordSlot->SetZOrder(5);
	}

	// Rail at (136, 200), 1648 x 20 with overhanging caps to x 120..1800
	RailCapLeft = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("RailCapLeft"));
	if (UCanvasPanelSlot* CapL = RootCanvas->AddChildToCanvas(RailCapLeft))
	{
		CapL->SetPosition(FVector2D(120.f, 196.f));
		CapL->SetSize(FVector2D(24.f, 28.f));
	}
	RailCapRight = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("RailCapRight"));
	if (UCanvasPanelSlot* CapR = RootCanvas->AddChildToCanvas(RailCapRight))
	{
		CapR->SetPosition(FVector2D(1776.f, 196.f));
		CapR->SetSize(FVector2D(24.f, 28.f));
	}
	RailImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("RailImage"));
	if (UCanvasPanelSlot* RailSlot = RootCanvas->AddChildToCanvas(RailImage))
	{
		RailSlot->SetPosition(FVector2D(136.f, 200.f));
		RailSlot->SetSize(FVector2D(1648.f, 20.f));
	}

	// Primary playlist CardRow at (160, 252)
	UHorizontalBox* CardRowBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("CardRow"));
	CardRow = CardRowBox;
	if (UCanvasPanelSlot* RowSlot = RootCanvas->AddChildToCanvas(CardRowBox))
	{
		RowSlot->SetPosition(FVector2D(160.f, 252.f));
		RowSlot->SetAutoSize(true);
	}

	// Empty state (.tt-empty enamel tag, no grommet, exact "Coming Soon" copy per D3) shown when 0 playlists exist
	EmptyStateTag = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("EmptyStateTag"));
	EmptyStateTag->SetPadding(FMargin(28.f, 18.f));
	EmptyStateTag->SetVisibility(ESlateVisibility::Collapsed);
	EmptyStateText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("EmptyStateText"));
	MordecaiUITypography::Apply(EmptyStateText, TEXT("ui_title"));
	EmptyStateText->SetText(GetEmptyStateCopy());
	EmptyStateTag->AddChild(EmptyStateText);
	CardRowBox->AddChildToHorizontalBox(EmptyStateTag);

	// Locked Continue / New Game slot at (800, 252), 360 x 604 — non-focusable, HitTestInvisible, NOT SetIsEnabled(false)
	// so the enamel .tt-empty "Coming Soon" tag renders cleanly without Slate disabled greying (M3, V5).
	LockedSlotBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("LockedSlotBorder"));
	LockedSlotBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
	LockedSlotBorder->SetPadding(FMargin(0.f));
	if (UCanvasPanelSlot* LockedSlot = RootCanvas->AddChildToCanvas(LockedSlotBorder))
	{
		LockedSlot->SetPosition(FVector2D(800.f, 252.f));
		LockedSlot->SetSize(FVector2D(360.f, 604.f));
	}

	UOverlay* LockedOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("LockedSlotOverlay"));
	LockedSlotBorder->AddChild(LockedOverlay);

	UVerticalBox* LockedCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("LockedSlotColumn"));
	if (UOverlaySlot* ColSlot = LockedOverlay->AddChildToOverlay(LockedCol))
	{
		ColSlot->SetHorizontalAlignment(HAlign_Fill);
		ColSlot->SetVerticalAlignment(VAlign_Fill);
		ColSlot->SetPadding(FMargin(2.f));
	}

	// 4-sided dashed lip border drawn around the locked slot (V5)
	LockedSlotDashedFrame = WidgetTree->ConstructWidget<UMordecaiDashedLineWidget>(
		UMordecaiDashedLineWidget::StaticClass(), TEXT("LockedSlotDashedFrame"));
	LockedSlotDashedFrame->ConfigureDash(EMordecaiDashShape::BoxBorder, CurrentThemeColors.Lip, 2.f, 8.f, 6.f, 6.f);
	if (UOverlaySlot* DashSlot = LockedOverlay->AddChildToOverlay(LockedSlotDashedFrame))
	{
		DashSlot->SetHorizontalAlignment(HAlign_Fill);
		DashSlot->SetVerticalAlignment(VAlign_Fill);
	}

	// 56px locked stub with SAVE kicker and top-center grommet (Lip ring + Well hole)
	LockedStubBand = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("LockedStubBand"));
	LockedStubBand->SetPadding(FMargin(0.f));
	if (UVerticalBoxSlot* StubSlot = LockedCol->AddChildToVerticalBox(LockedStubBand))
	{
		StubSlot->SetHorizontalAlignment(HAlign_Fill);
	}
	USizeBox* LockedStubSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("LockedStubSize"));
	LockedStubSize->SetHeightOverride(56.f);
	LockedStubBand->AddChild(LockedStubSize);

	UCanvasPanel* LockedStubCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("LockedStubCanvas"));
	LockedStubSize->AddChild(LockedStubCanvas);

	LockedKickerText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("LockedKickerText"));
	MordecaiUITypography::Apply(LockedKickerText, TEXT("kicker"));
	LockedKickerText->SetText(LOCTEXT("SaveKicker", "SAVE"));
	if (UCanvasPanelSlot* KSlot = LockedStubCanvas->AddChildToCanvas(LockedKickerText))
	{
		KSlot->SetAnchors(FAnchors(0.f, 0.5f, 0.f, 0.5f));
		KSlot->SetAlignment(FVector2D(0.f, 0.5f));
		KSlot->SetPosition(FVector2D(20.f, 0.f));
		KSlot->SetAutoSize(true);
	}

	LockedGrommetOuter = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("LockedGrommetOuter"));
	LockedGrommetOuter->SetPadding(FMargin(3.f));
	if (UCanvasPanelSlot* LGSlot = LockedStubCanvas->AddChildToCanvas(LockedGrommetOuter))
	{
		LGSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
		LGSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		LGSlot->SetSize(FVector2D(18.f, 18.f));
	}
	LockedGrommetHole = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("LockedGrommetHole"));
	LockedGrommetOuter->AddChild(LockedGrommetHole);

	// Horizontal dashed perforation under locked stub (V4, V5)
	LockedStubPerforation = WidgetTree->ConstructWidget<UMordecaiDashedLineWidget>(
		UMordecaiDashedLineWidget::StaticClass(), TEXT("LockedStubPerforation"));
	LockedStubPerforation->ConfigureDash(EMordecaiDashShape::HorizontalLine, CurrentThemeColors.Lip, 2.f, 7.f, 6.f, 10.f);
	USizeBox* LockedPerfSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("LockedPerfSize"));
	LockedPerfSize->SetHeightOverride(2.f);
	LockedPerfSize->AddChild(LockedStubPerforation);
	LockedCol->AddChildToVerticalBox(LockedPerfSize);

	UVerticalBox* LockedBody = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("LockedBody"));
	if (UVerticalBoxSlot* BodySlot = LockedCol->AddChildToVerticalBox(LockedBody))
	{
		BodySlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		BodySlot->SetPadding(FMargin(24.f, 20.f));
	}

	UTexture2D* LockTex = LoadExpLockGlyph();

	// Dashed well box around the 64px lock glyph (ExpeditionSelect.css:34-40)
	USizeBox* WellSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("LockedWellSize"));
	WellSize->SetHeightOverride(196.f);
	if (UVerticalBoxSlot* WellSlot = LockedBody->AddChildToVerticalBox(WellSize))
	{
		WellSlot->SetHorizontalAlignment(HAlign_Fill);
		WellSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 24.f));
	}

	UOverlay* WellOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("LockedWellOverlay"));
	WellSize->AddChild(WellOverlay);

	LockedWellBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("LockedWellBorder"));
	LockedWellBorder->SetHorizontalAlignment(HAlign_Center);
	LockedWellBorder->SetVerticalAlignment(VAlign_Center);
	if (UOverlaySlot* WBSlot = WellOverlay->AddChildToOverlay(LockedWellBorder))
	{
		WBSlot->SetHorizontalAlignment(HAlign_Fill);
		WBSlot->SetVerticalAlignment(VAlign_Fill);
	}

	LockedBigGlyph = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("LockedBigGlyph"));
	if (LockTex)
	{
		FSlateBrush BigLockBrush;
		BigLockBrush.SetResourceObject(LockTex);
		BigLockBrush.ImageSize = FVector2D(64.f, 64.f);
		LockedBigGlyph->SetBrush(BigLockBrush);
	}
	LockedWellBorder->AddChild(LockedBigGlyph);

	LockedWellDashedFrame = WidgetTree->ConstructWidget<UMordecaiDashedLineWidget>(
		UMordecaiDashedLineWidget::StaticClass(), TEXT("LockedWellDashedFrame"));
	LockedWellDashedFrame->ConfigureDash(EMordecaiDashShape::BoxBorder, CurrentThemeColors.Lip, 2.f, 7.f, 6.f, 4.f);
	if (UOverlaySlot* WDSlot = WellOverlay->AddChildToOverlay(LockedWellDashedFrame))
	{
		WDSlot->SetHorizontalAlignment(HAlign_Fill);
		WDSlot->SetVerticalAlignment(VAlign_Fill);
	}

	auto AddLockedRow = [this, LockedBody, LockTex](const TCHAR* Name, const FText& Text, TObjectPtr<UImage>& OutGlyph, TObjectPtr<UCommonTextBlock>& OutText)
	{
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), FName(*FString::Printf(TEXT("LockedRow_%s"), Name)));
		OutGlyph = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), FName(*FString::Printf(TEXT("LockedGlyph_%s"), Name)));
		if (LockTex)
		{
			FSlateBrush SmallLock;
			SmallLock.SetResourceObject(LockTex);
			SmallLock.ImageSize = FVector2D(22.f, 22.f);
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

	// .tt-empty "Coming Soon" enamel tag centered in the remainder of the locked slot (full-opacity enamel, V5)
	LockedComingSoonTag = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("LockedComingSoonTag"));
	LockedComingSoonTag->SetPadding(FMargin(24.f, 10.f));
	LockedComingSoonText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("LockedComingSoonText"));
	MordecaiUITypography::Apply(LockedComingSoonText, TEXT("ui_label"));
	LockedComingSoonText->SetText(LOCTEXT("ComingSoon", "Coming Soon"));
	LockedComingSoonTag->AddChild(LockedComingSoonText);
	if (UVerticalBoxSlot* TagSlot = LockedBody->AddChildToVerticalBox(LockedComingSoonTag))
	{
		TagSlot->SetHorizontalAlignment(HAlign_Center);
		TagSlot->SetPadding(FMargin(0.f, 36.f, 0.f, 0.f));
	}

	// Front cord from rail (y=200) into locked slot eyelet at centre (980, 280) (V5)
	LockedFrontCordImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("LockedFrontCordImage"));
	if (UCanvasPanelSlot* LockedCordSlot = RootCanvas->AddChildToCanvas(LockedFrontCordImage))
	{
		LockedCordSlot->SetPosition(FVector2D(977.f, 200.f));
		LockedCordSlot->SetSize(FVector2D(6.f, 80.f));
		LockedCordSlot->SetZOrder(5);
	}

	// Dev column threaded cord at x = 1222 (behind DevColumn), hidden in Shipping
	DevCordImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("DevCordImage"));
	DevCordImage->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* DevCordSlot = RootCanvas->AddChildToCanvas(DevCordImage))
	{
		DevCordSlot->SetPosition(FVector2D(1219.f, 210.f));
		DevCordSlot->SetSize(FVector2D(6.f, 670.f));
	}
	DevCordKnotImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("DevCordKnotImage"));
	DevCordKnotImage->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* DevKnotSlot = RootCanvas->AddChildToCanvas(DevCordKnotImage))
	{
		DevKnotSlot->SetPosition(FVector2D(1215.f, 874.f));
		DevKnotSlot->SetSize(FVector2D(14.f, 14.f));
	}

	// DevColumn at (1200, 252)
	UVerticalBox* DevColBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("DevColumn"));
	DevColumn = DevColBox;
	DevColumn->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* DevSlot = RootCanvas->AddChildToCanvas(DevColBox))
	{
		DevSlot->SetPosition(FVector2D(1200.f, 252.f));
		DevSlot->SetAutoSize(true);
	}

	// Bottom-right Hint bar (-32, -32), height 52: UCommonBoundActionBar (P6 / AC-118.7)
	HintBarPlate = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ActionBar"));
	ActionBar = HintBarPlate;
	HintBarPlate->SetPadding(FMargin(18.f, 10.f));
	if (UCanvasPanelSlot* HintSlot = RootCanvas->AddChildToCanvas(HintBarPlate))
	{
		HintSlot->SetAnchors(FAnchors(1.f, 1.f, 1.f, 1.f));
		HintSlot->SetAlignment(FVector2D(1.f, 1.f));
		HintSlot->SetPosition(FVector2D(-32.f, -32.f));
		HintSlot->SetAutoSize(true);
		HintSlot->SetZOrder(10);
	}

	BoundActionBar = WidgetTree->ConstructWidget<UMordecaiBoundActionBar>(
		UMordecaiBoundActionBar::StaticClass(), TEXT("ExpeditionBoundActionBar"));
	BoundActionBar->SetFallbackHints({
		{ TEXT("FrontEnd_MoveHorizontal"), GetMoveCopy(), EKeys::Left, EKeys::Gamepad_DPad_Left, EKeys::Right, EKeys::Gamepad_DPad_Right },
		{ TEXT("FrontEnd_Start"), GetStartCopy(), EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom, FKey(), FKey() },
		{ TEXT("FrontEnd_Back"), GetBackCopy(), EKeys::Escape, EKeys::Gamepad_FaceButton_Right, FKey(), FKey() },
	});
	HintBarPlate->AddChild(BoundActionBar);
}

void UMordecaiExpeditionSelectScreen::RegisterFrontEndUIActions()
{
	if (bUIActionsRegistered)
	{
		return;
	}
	UDataTable* ActionTable = UMordecaiBoundActionBar::GetFrontEndActionsDataTable();
	if (!ActionTable)
	{
		return;
	}
	FrontEndActionsTable = ActionTable;
	bUIActionsRegistered = true;

	auto RegisterRow = [this, ActionTable](FName RowName, bool bDisplayInBar, const FText& Label, FSimpleDelegate Callback)
	{
		FDataTableRowHandle Handle;
		Handle.DataTable = ActionTable;
		Handle.RowName = RowName;
		FBindUIActionArgs Args(Handle, bDisplayInBar, Callback);
		Args.OverrideDisplayName = Label;
		RegisterUIActionBinding(Args);
	};

	RegisterRow(TEXT("FrontEnd_MoveHorizontal"), true, GetMoveCopy(),
		FSimpleDelegate::CreateWeakLambda(this, [this]() { MoveFocusHorizontal(-1); }));
	RegisterRow(TEXT("FrontEnd_MoveRight"), false, GetMoveCopy(),
		FSimpleDelegate::CreateWeakLambda(this, [this]() { MoveFocusHorizontal(+1); }));
	RegisterRow(TEXT("FrontEnd_MoveVertical"), false, GetMoveCopy(),
		FSimpleDelegate::CreateWeakLambda(this, [this]() { MoveFocusVerticalInDevColumn(-1); }));
	RegisterRow(TEXT("FrontEnd_MoveDown"), false, GetMoveCopy(),
		FSimpleDelegate::CreateWeakLambda(this, [this]() { MoveFocusVerticalInDevColumn(+1); }));
	RegisterRow(TEXT("FrontEnd_Start"), true, GetStartCopy(),
		FSimpleDelegate::CreateUObject(this, &ThisClass::ActivateFocusedCard));
	RegisterRow(TEXT("FrontEnd_Back"), true, GetBackCopy(),
		FSimpleDelegate::CreateUObject(this, &ThisClass::TriggerBackToTitle));
}

void UMordecaiExpeditionSelectScreen::ActivateFocusedCard()
{
	UMordecaiExpeditionCard* Target = FocusedCard.Get();
	if (!Target)
	{
		Target = Cast<UMordecaiExpeditionCard>(NativeGetDesiredFocusTarget());
	}
	if (Target && Target->GetIsEnabled())
	{
		TriggerStartForDescriptor(Target->GetExpeditionDescriptor());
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

	// V5: Rebuild front cords from rail to primary card eyelet(s) and apply default focus on open
	RebuildFrontCords();

	UMordecaiExpeditionCard* DefaultCard = nullptr;
	for (UMordecaiExpeditionCard* Card : PrimaryCards)
	{
		if (Card && Card->GetExpeditionDescriptor().bIsDefaultExperience)
		{
			DefaultCard = Card;
			break;
		}
	}
	if (!DefaultCard && PrimaryCards.Num() > 0)
	{
		DefaultCard = PrimaryCards[0];
	}
	else if (!DefaultCard && DevCardWidgets.Num() > 0)
	{
		DefaultCard = DevCardWidgets[0];
	}
	LastFocusedDevIndex = 0;
	SetFocusedCard(DefaultCard);
}

void UMordecaiExpeditionSelectScreen::RebuildFrontCords()
{
	for (UImage* Cord : PrimaryFrontCords)
	{
		if (Cord)
		{
			Cord->RemoveFromParent();
		}
	}
	PrimaryFrontCords.Reset();

	if (!RootCanvas || !WidgetTree)
	{
		return;
	}

	const FSlateBrush CordBrush = MakeExpRoundedBrush(CurrentThemeColors.Rim, 1.f, CurrentThemeColors.Ink, 1.f);
	for (int32 i = 0; i < PrimaryCards.Num(); ++i)
	{
		// Card i sits at x = 160 + i * (600 + 32), width 600 => eyelet centre x = 160 + i*632 + 300, y = 252 + 28 = 280.
		const float CordX = 160.f + static_cast<float>(i) * 632.f + 300.f - 3.f;
		UImage* Cord = WidgetTree->ConstructWidget<UImage>(
			UImage::StaticClass(), FName(*FString::Printf(TEXT("PrimaryFrontCord_%d"), i)));
		Cord->SetBrush(CordBrush);
		if (UCanvasPanelSlot* CSlot = RootCanvas->AddChildToCanvas(Cord))
		{
			CSlot->SetPosition(FVector2D(CordX, 200.f));
			CSlot->SetSize(FVector2D(6.f, 80.f));
			CSlot->SetZOrder(5);
		}
		PrimaryFrontCords.Add(Cord);
	}
}

void UMordecaiExpeditionSelectScreen::SetFocusedCard(UMordecaiExpeditionCard* Target)
{
	FocusedCard = Target;
	for (UMordecaiExpeditionCard* Card : PrimaryCards)
	{
		if (Card)
		{
			Card->SetVisualFocusForPreview(Card == Target);
		}
	}
	for (int32 i = 0; i < DevCardWidgets.Num(); ++i)
	{
		if (DevCardWidgets[i])
		{
			const bool bMatch = (DevCardWidgets[i] == Target);
			DevCardWidgets[i]->SetVisualFocusForPreview(bMatch);
			if (bMatch)
			{
				LastFocusedDevIndex = i;
			}
		}
	}
	if (Target)
	{
		Target->SetKeyboardFocus();
	}
}

void UMordecaiExpeditionSelectScreen::ApplyTheme(EMordecaiUITheme Theme, const FMordecaiUIThemeColors& Colors)
{
	CurrentTheme = Theme;
	CurrentThemeColors = Colors;
	const float OutlineWidth = Theme == EMordecaiUITheme::HighContrast ? 4.f : 3.f;

	if (VeilBackground)
	{
		// D8: Restore Colors.Veil from tokens (High Contrast veil is black 0.85 per tokens.json).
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
	if (HeaderGrommetOuter)
	{
		HeaderGrommetOuter->SetBrush(MakeExpRoundedBrush(Colors.Rim, 9.f, Colors.Ink, 2.f));
	}
	if (HeaderGrommetHole)
	{
		HeaderGrommetHole->SetBrush(MakeExpRoundedBrush(Colors.Well, 6.f, FLinearColor::Transparent, 0.f));
	}
	if (HeaderPerforation)
	{
		HeaderPerforation->SetDashColor(Colors.InkMuted);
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
	for (UImage* FrontCord : PrimaryFrontCords)
	{
		if (FrontCord)
		{
			FrontCord->SetBrush(MakeExpRoundedBrush(Colors.Rim, 1.f, Colors.Ink, 1.f));
		}
	}
	if (LockedFrontCordImage)
	{
		LockedFrontCordImage->SetBrush(MakeExpRoundedBrush(Colors.Lip, 1.f, Colors.Ink, 1.f));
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
		// Solid plate ground inside; outer dashed lip border drawn by LockedSlotDashedFrame (V5).
		LockedSlotBorder->SetBrush(MakeExpRoundedBrush(Colors.Plate, 12.f, FLinearColor::Transparent, 0.f));
	}
	if (LockedSlotDashedFrame)
	{
		LockedSlotDashedFrame->SetDashColor(Colors.Lip);
	}
	if (LockedStubBand)
	{
		LockedStubBand->SetBrushColor(Colors.PlateRaised);
	}
	if (LockedGrommetOuter)
	{
		LockedGrommetOuter->SetBrush(MakeExpRoundedBrush(Colors.Lip, 9.f, Colors.Ink, 2.f));
	}
	if (LockedGrommetHole)
	{
		LockedGrommetHole->SetBrush(MakeExpRoundedBrush(Colors.Well, 6.f, FLinearColor::Transparent, 0.f));
	}
	if (LockedStubPerforation)
	{
		LockedStubPerforation->SetDashColor(Colors.Lip);
	}
	if (LockedWellBorder)
	{
		LockedWellBorder->SetBrush(MakeExpRoundedBrush(Colors.Well, 8.f, FLinearColor::Transparent, 0.f));
	}
	if (LockedWellDashedFrame)
	{
		LockedWellDashedFrame->SetDashColor(Colors.Lip);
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
	if (BoundActionBar)
	{
		BoundActionBar->ApplyExplicitTheme(Theme, Colors);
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
	// M1 (ExpeditionSelect/README.md:36): Left/Right moves between columns (Primary cards -> Dev column, skipping locked slot).
	// Up/Down moves within the Dev column. Never wraps.
	const bool bHasDev = IsDevColumnVisible() && DevCardWidgets.Num() > 0;
	UMordecaiExpeditionCard* Current = FocusedCard.Get();
	if (!Current)
	{
		for (UMordecaiExpeditionCard* Card : PrimaryCards)
		{
			if (Card && (Card->HasKeyboardFocus() || Card->HasVisualFocus())) { Current = Card; break; }
		}
		if (!Current)
		{
			for (UMordecaiExpeditionCard* Card : DevCardWidgets)
			{
				if (Card && (Card->HasKeyboardFocus() || Card->HasVisualFocus())) { Current = Card; break; }
			}
		}
	}

	const int32 DevIdx = Current ? DevCardWidgets.IndexOfByKey(Current) : INDEX_NONE;
	if (DevIdx != INDEX_NONE)
	{
		// Currently in the Dev column: Left returns to the rightmost Primary card; Right stays in Dev column.
		if (Direction < 0 && PrimaryCards.Num() > 0)
		{
			SetFocusedCard(PrimaryCards.Last());
		}
		return;
	}

	const int32 PrimaryIdx = Current ? PrimaryCards.IndexOfByKey(Current) : INDEX_NONE;
	if (PrimaryIdx != INDEX_NONE)
	{
		if (Direction >= 0)
		{
			if (PrimaryIdx + 1 < PrimaryCards.Num())
			{
				SetFocusedCard(PrimaryCards[PrimaryIdx + 1]);
			}
			else if (bHasDev)
			{
				const int32 TargetDev = FMath::Clamp(LastFocusedDevIndex, 0, DevCardWidgets.Num() - 1);
				SetFocusedCard(DevCardWidgets[TargetDev]);
			}
		}
		else if (PrimaryIdx > 0)
		{
			SetFocusedCard(PrimaryCards[PrimaryIdx - 1]);
		}
		return;
	}

	if (PrimaryCards.Num() > 0)
	{
		SetFocusedCard(PrimaryCards[0]);
	}
	else if (bHasDev)
	{
		SetFocusedCard(DevCardWidgets[0]);
	}
}

void UMordecaiExpeditionSelectScreen::MoveFocusVerticalInDevColumn(int32 Direction)
{
	// M1: Up/Down moves ONLY within the Dev column (clamped, no wrap); does nothing when focused on a Primary card.
	if (!IsDevColumnVisible() || DevCardWidgets.Num() < 2)
	{
		return;
	}
	UMordecaiExpeditionCard* Current = FocusedCard.Get();
	int32 CurrentIdx = Current ? DevCardWidgets.IndexOfByKey(Current) : INDEX_NONE;
	if (CurrentIdx == INDEX_NONE)
	{
		for (int32 i = 0; i < DevCardWidgets.Num(); ++i)
		{
			if (DevCardWidgets[i] && (DevCardWidgets[i]->HasKeyboardFocus() || DevCardWidgets[i]->HasVisualFocus()))
			{
				CurrentIdx = i;
				break;
			}
		}
	}
	if (CurrentIdx == INDEX_NONE)
	{
		return;
	}
	const int32 NextIdx = FMath::Clamp(CurrentIdx + (Direction >= 0 ? 1 : -1), 0, DevCardWidgets.Num() - 1);
	if (DevCardWidgets[NextIdx])
	{
		SetFocusedCard(DevCardWidgets[NextIdx]);
	}
}

#undef LOCTEXT_NAMESPACE
