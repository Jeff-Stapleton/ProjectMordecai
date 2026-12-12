// Project Mordecai — packaged Tin Tally visual acceptance gallery (US-103)

#include "Mordecai/UI/TinTally/MordecaiTinTallyGallerySubsystem.h"

#include "Blueprint/WidgetTree.h"
#include "AbilitySystemComponent.h"
#include "CommonTextBlock.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/DynamicEntryBoxBase.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/EngineVersion.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Mordecai/UI/TinTally/MordecaiKeycapWidget.h"
#include "Mordecai/UI/TinTally/MordecaiTallyWidget.h"
#include "Mordecai/UI/TinTally/MordecaiUIPrimitives.h"
#include "Mordecai/UI/TinTally/MordecaiUITheme.h"
#include "Mordecai/UI/TinTally/MordecaiUIThemeSubsystem.h"
#include "Mordecai/AbilitySystem/MordecaiAttributeSet.h"
#include "Mordecai/Magic/MordecaiSpellDataAsset.h"
#include "Mordecai/UI/MordecaiCombatHUDWidget.h"
#include "Mordecai/UI/MordecaiCombatFeedbackWidget.h"
#include "Mordecai/UI/MordecaiComboCounterWidget.h"
#include "Mordecai/UI/MordecaiDamagePopComponent.h"
#include "Mordecai/UI/MordecaiDamagePopWidget.h"
#include "Mordecai/UI/MordecaiEnemyIndicatorWidget.h"
#include "Mordecai/UI/MordecaiHUDConstants.h"
#include "Mordecai/UI/MordecaiEquippedWeaponWidget.h"
#include "Mordecai/UI/MordecaiHealthBarWidget.h"
#include "Mordecai/UI/MordecaiPickupLabelWidget.h"
#include "Mordecai/UI/MordecaiPickupPromptWidget.h"
#include "Mordecai/UI/MordecaiSpellCooldownWidget.h"
#include "Mordecai/UI/MordecaiStaminaBarWidget.h"
#include "Mordecai/UI/MordecaiStatusEffectBarWidget.h"
#include "Mordecai/UI/MordecaiStatusEffectIndicatorWidget.h"
#include "Mordecai/UI/MordecaiDeathScreenWidget.h"
#include "Mordecai/UI/MordecaiConfirmationDialog.h"
#include "Mordecai/UI/MordecaiControllerDisconnectedScreen.h"
#include "Mordecai/UI/MordecaiItemCardWidget.h"
#include "Mordecai/UI/MordecaiSpellCardWidget.h"
#include "Mordecai/UI/MordecaiStatusTooltipWidget.h"
#include "GameModes/LyraUserFacingExperienceDefinition.h"
#include "Mordecai/UI/MordecaiBoundActionBar.h"
#include "Mordecai/UI/MordecaiBoundActionButton.h"
#include "Mordecai/UI/MordecaiExpeditionCard.h"
#include "Mordecai/UI/MordecaiExpeditionSelectScreen.h"
#include "Mordecai/UI/MordecaiLoadingScreenWidget.h"
#include "Mordecai/UI/MordecaiMenuTagButton.h"
#include "Mordecai/UI/MordecaiTitleScreenWidget.h"
#include "Messaging/CommonGameDialog.h"
#include "Mordecai/MordecaiGameplayTags.h"
#include "Mordecai/Weapons/MordecaiWeaponDataAsset.h"
#include "Serialization/JsonSerializer.h"
#include "UnrealClient.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiTinTallyGallerySubsystem)

namespace
{
	FString GalleryValue(const TCHAR* Key, const TCHAR* DefaultValue)
	{
		FString Value;
		return FParse::Value(FCommandLine::Get(), Key, Value) ? Value : FString(DefaultValue);
	}

	UCanvasPanelSlot* Place(
		UCanvasPanel* Canvas,
		UWidget* Widget,
		float X,
		float Y,
		float Width,
		float Height)
	{
		if (UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Widget))
		{
			Slot->SetPosition(FVector2D(X, Y));
			Slot->SetSize(FVector2D(Width, Height));
			return Slot;
		}
		return nullptr;
	}

	UTextBlock* AddText(
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FString& Value,
		const TCHAR* StyleName,
		const FLinearColor& Color,
		float X,
		float Y,
		float Width,
		float Height,
		ETextJustify::Type Justification = ETextJustify::Left,
		bool bAutoWrap = false)
	{
		UTextBlock* Text = Tree->ConstructWidget<UTextBlock>();
		Text->SetText(FText::FromString(Value));
		Text->SetJustification(Justification);
		Text->SetAutoWrapText(bAutoWrap);
		if (bAutoWrap)
		{
			Text->SetWrapTextAt(Width);
		}
		const FString ClassPath = FString::Printf(
			TEXT("/MordecaiCore/UI/TinTally/Fonts/Styles/TS_Tally_%s.TS_Tally_%s_C"),
			StyleName,
			StyleName);
		if (UClass* StyleClass = LoadClass<UCommonTextStyle>(nullptr, *ClassPath))
		{
			const UCommonTextStyle* Style = GetDefault<UCommonTextStyle>(StyleClass);
			FSlateFontInfo Font;
			Style->GetFont(Font);
			Text->SetFont(Font);
			Text->SetLineHeightPercentage(Style->GetLineHeightPercentage());
		}
		Text->SetColorAndOpacity(FSlateColor(Color));
		Place(Canvas, Text, X, Y, Width, Height);
		return Text;
	}

	FSlateBrush RoundedBrush(
		const FLinearColor& Fill,
		float Radius,
		const FLinearColor& Outline = FLinearColor::Transparent,
		float OutlineWidth = 0.f)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Fill);
		Brush.OutlineSettings =
			FSlateBrushOutlineSettings(FVector4(Radius), FSlateColor(Outline), OutlineWidth);
		Brush.OutlineSettings.bUseBrushTransparency = (Fill.A < 0.999f);
		return Brush;
	}

	UBorder* AddBox(
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FLinearColor& Fill,
		float X,
		float Y,
		float Width,
		float Height,
		float Radius = 0.f,
		const FLinearColor& Outline = FLinearColor::Transparent,
		float OutlineWidth = 0.f,
		FName Name = NAME_None)
	{
		UBorder* Border = Tree->ConstructWidget<UBorder>(
			UBorder::StaticClass(), Name);
		Border->SetBrush(RoundedBrush(Fill, Radius, Outline, OutlineWidth));
		Border->SetPadding(FMargin(0.f));
		Border->SetVisibility(ESlateVisibility::HitTestInvisible);
		Place(Canvas, Border, X, Y, Width, Height);
		return Border;
	}

	void AddMarker(
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		int32 Number,
		float X,
		float Y,
		bool bLightGround = true)
	{
		const FLinearColor Fill = bLightGround ? Colors.Enamel : Colors.Plate;
		const FLinearColor TextColor = bLightGround ? Colors.Ink : Colors.Text;
		AddBox(Tree, Canvas, Fill, X, Y, 30.f, 30.f, 15.f, Colors.Ink, 3.f);
		AddText(
			Tree,
			Canvas,
			FString::FromInt(Number),
			TEXT("num_s"),
			TextColor,
			X,
			Y + 3.f,
			30.f,
			24.f,
			ETextJustify::Center);
	}

	UOverlay* AddPrimitive(
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIPrimitiveSpec& Spec,
		const FString& Name,
		float X,
		float Y,
		float Width,
		float Height)
	{
		UOverlay* Primitive = FMordecaiUIPrimitiveBuilder::Build(Tree, Spec, FName(*Name));
		Place(Canvas, Primitive, X, Y, Width, Height);
		return Primitive;
	}

	void AddKeycap(
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		const FString& Name,
		const FString& Label,
		float X,
		float Y,
		float Width = 40.f,
		float Height = 40.f,
		EMordecaiKeycapShape Shape = EMordecaiKeycapShape::Square)
	{
		AddPrimitive(
			Tree,
			Canvas,
			FMordecaiUIPrimitiveBuilder::Keycap(Colors, Shape),
			Name,
			X,
			Y,
			Width,
			Height);
		if (!Label.IsEmpty())
		{
			UTextBlock* LabelText = AddText(
				Tree,
				Canvas,
				Label,
				TEXT("num_s"),
				Colors.Ink,
				X,
				Y + 7.f,
				Width,
				24.f,
				ETextJustify::Center);
			FSlateFontInfo Font = LabelText->GetFont();
			Font.TypefaceFontName = TEXT("ExtraBold");
			Font.Size = Height <= 32.f ? 15 : 17;
			LabelText->SetFont(Font);
		}
	}

	void AddMouseCap(
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		const FString& Name,
		float X,
		float Y,
		int32 LitSection)
	{
		AddKeycap(
			Tree,
			Canvas,
			Colors,
			Name,
			TEXT(""),
			X,
			Y,
			40.f,
			40.f,
			EMordecaiKeycapShape::Square);
		const float MouseX = X + 10.f;
		const float MouseY = Y + 4.f;
		AddBox(Tree, Canvas, Colors.Enamel, MouseX, MouseY, 20.f, 27.f, 10.f, Colors.Ink, 2.f);
		AddBox(Tree, Canvas, Colors.Ink, MouseX, MouseY + 10.f, 20.f, 2.f);
		AddBox(Tree, Canvas, Colors.Ink, MouseX + 9.f, MouseY, 2.f, 11.f);
		if (LitSection == 0)
		{
			AddBox(Tree, Canvas, Colors.Ink, MouseX + 2.f, MouseY + 2.f, 7.f, 8.f, 6.f);
		}
		else if (LitSection == 2)
		{
			AddBox(Tree, Canvas, Colors.Ink, MouseX + 11.f, MouseY + 2.f, 7.f, 8.f, 6.f);
		}
		else
		{
			AddBox(Tree, Canvas, Colors.Ink, MouseX + 7.f, MouseY + 2.f, 6.f, 8.f, 3.f);
		}
	}

	void AddFacePosition(
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		float X,
		float Y)
	{
		AddKeycap(
			Tree, Canvas, Colors, TEXT("FacePosition"), TEXT(""), X, Y, 40.f, 40.f,
			EMordecaiKeycapShape::Round);
		const FVector2D Positions[] = {
			FVector2D(15.f, 5.f), FVector2D(23.f, 13.f),
			FVector2D(15.f, 21.f), FVector2D(7.f, 13.f)
		};
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Positions); ++Index)
		{
			AddBox(
				Tree,
				Canvas,
				Index == 2 ? Colors.Ink : FLinearColor::Transparent,
				X + Positions[Index].X,
				Y + Positions[Index].Y,
				10.f,
				10.f,
				5.f,
				Colors.Ink,
				2.f);
		}
	}

	void AddDPad(
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		float X,
		float Y,
		float Size)
	{
		const float Arm = Size * 0.38f;
		AddBox(Tree, Canvas, Colors.Ink, X + (Size - Arm) * 0.5f, Y, Arm, Size, 2.f);
		AddBox(Tree, Canvas, Colors.Ink, X, Y + (Size - Arm) * 0.5f, Size, Arm, 2.f);
		AddBox(
			Tree,
			Canvas,
			Colors.Enamel,
			X + (Size - Arm + 4.f) * 0.5f,
			Y + 2.f,
			Arm - 2.f,
			Size - 4.f,
			1.f);
		AddBox(
			Tree,
			Canvas,
			Colors.Enamel,
			X + 2.f,
			Y + (Size - Arm + 4.f) * 0.5f,
			Size - 4.f,
			Arm - 2.f,
			1.f);
		AddBox(
			Tree,
			Canvas,
			Colors.Ink,
			X + Size * 0.40f,
			Y + 3.f,
			Size * 0.20f,
			Size * 0.20f,
			1.f);
	}

	UImage* AddTexture(
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		UObject* Resource,
		const FLinearColor& Tint,
		float X,
		float Y,
		float Width,
		float Height)
	{
		UImage* Image = Tree->ConstructWidget<UImage>();
		FSlateBrush Brush;
		Brush.SetResourceObject(Resource);
		Brush.DrawAs = ESlateBrushDrawType::Image;
		Brush.ImageSize = FVector2D(Width, Height);
		Image->SetBrush(Brush);
		Image->SetColorAndOpacity(Tint);
		Image->SetVisibility(ESlateVisibility::HitTestInvisible);
		Place(Canvas, Image, X, Y, Width, Height);
		return Image;
	}

	UImage* AddBrush(
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FSlateBrush& Brush,
		const FLinearColor& Tint,
		float X,
		float Y,
		float Width,
		float Height)
	{
		UImage* Image = Tree->ConstructWidget<UImage>();
		Image->SetBrush(Brush);
		Image->SetColorAndOpacity(Tint);
		Image->SetVisibility(ESlateVisibility::HitTestInvisible);
		Place(Canvas, Image, X, Y, Width, Height);
		return Image;
	}

	UImage* AddGlyph(
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FString& GlyphName,
		const FLinearColor& Tint,
		float X,
		float Y,
		float Size)
	{
		const FString AssetName = GlyphName.Replace(TEXT("-"), TEXT("_"));
		const FString Path = FString::Printf(
			TEXT("/MordecaiCore/UI/TinTally/Textures/Glyphs/T_UI_Glyph_%s.T_UI_Glyph_%s"),
			*AssetName,
			*AssetName);
		return AddTexture(
			Tree, Canvas, LoadObject<UTexture2D>(nullptr, *Path), Tint, X, Y, Size, Size);
	}

	struct FGalleryFloorTileKey
	{
		uint32 BaseRGBA = 0;
		uint32 LineRGBA = 0;
		bool bGrid = false;
		int32 TileSize = 32;
		int32 RadiusTenths = 36;

		bool operator==(const FGalleryFloorTileKey& Other) const
		{
			return BaseRGBA == Other.BaseRGBA
				&& LineRGBA == Other.LineRGBA
				&& bGrid == Other.bGrid
				&& TileSize == Other.TileSize
				&& RadiusTenths == Other.RadiusTenths;
		}
	};

	uint32 GetTypeHash(const FGalleryFloorTileKey& K)
	{
		uint32 H = ::GetTypeHash(K.BaseRGBA);
		H = HashCombine(H, ::GetTypeHash(K.LineRGBA));
		H = HashCombine(H, ::GetTypeHash(K.bGrid));
		H = HashCombine(H, ::GetTypeHash(K.TileSize));
		return HashCombine(H, ::GetTypeHash(K.RadiusTenths));
	}

	UTexture2D* GetOrCreateFloorPatternTexture(
		const FLinearColor& BaseColor,
		const FLinearColor& LineColor)
	{
		static const FMordecaiUIThemeColors RefColors = FMordecaiUIThemeColors::MakeDiorama();
		const bool bIsBlockout = BaseColor.Equals(RefColors.WorldBlockout, 0.03f);
		int32 TilePx = 32;
		float DotFraction = 0.18f;
		if (bIsBlockout)
		{
			TilePx = 96;
		}
		else if (BaseColor.Equals(RefColors.WorldGrass, 0.03f))
		{
			TilePx = 28; DotFraction = 0.18f;
		}
		else if (BaseColor.Equals(RefColors.WorldSand, 0.03f))
		{
			TilePx = 34; DotFraction = 0.16f;
		}
		else if (BaseColor.Equals(RefColors.WorldMire, 0.03f))
		{
			TilePx = 40; DotFraction = 0.22f;
		}
		else if (BaseColor.Equals(RefColors.WorldNight, 0.03f))
		{
			TilePx = 36; DotFraction = 0.20f;
		}
		else if (BaseColor.Equals(RefColors.WorldSnow, 0.03f))
		{
			TilePx = 30; DotFraction = 0.18f;
		}

		const float DotRadius = DotFraction * (static_cast<float>(TilePx) * 0.5f * 1.41421356f);
		const FGalleryFloorTileKey Key{
			BaseColor.ToFColor(true).DWColor(),
			LineColor.ToFColor(true).DWColor(),
			bIsBlockout,
			TilePx,
			FMath::RoundToInt(DotRadius * 10.f)
		};

		static TMap<FGalleryFloorTileKey, TWeakObjectPtr<UTexture2D>> TileCache;
		if (const TWeakObjectPtr<UTexture2D>* Found = TileCache.Find(Key))
		{
			if (UTexture2D* Existing = Found->Get())
			{
				return Existing;
			}
		}

		UTexture2D* Tex = UTexture2D::CreateTransient(TilePx, TilePx, PF_B8G8R8A8);
		if (!Tex || !Tex->GetPlatformData() || Tex->GetPlatformData()->Mips.Num() == 0)
		{
			return nullptr;
		}
		Tex->SRGB = true;
		Tex->Filter = TF_Bilinear;
		Tex->AddressX = TA_Wrap;
		Tex->AddressY = TA_Wrap;

		const FColor BasePx = BaseColor.ToFColor(true);
		const FColor LinePx = LineColor.ToFColor(true);
		const float Center = static_cast<float>(TilePx) * 0.5f;

		FTexture2DMipMap& Mip = Tex->GetPlatformData()->Mips[0];
		FColor* Pixels = static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
		if (Pixels)
		{
			for (int32 y = 0; y < TilePx; ++y)
			{
				for (int32 x = 0; x < TilePx; ++x)
				{
					if (bIsBlockout)
					{
						// _core.css:35: 96x96 grid with 2px lines
						Pixels[y * TilePx + x] = (x < 2 || y < 2) ? LinePx : BasePx;
					}
					else
					{
						// _core.css:36-40: radial dot grid centered in tile
						const float dx = (static_cast<float>(x) + 0.5f) - Center;
						const float dy = (static_cast<float>(y) + 0.5f) - Center;
						const float Dist = FMath::Sqrt(dx * dx + dy * dy);
						const float Alpha = FMath::Clamp(DotRadius - Dist + 0.5f, 0.f, 1.f);
						Pixels[y * TilePx + x] = FColor(
							static_cast<uint8>(FMath::RoundToInt(FMath::Lerp(static_cast<float>(BasePx.R), static_cast<float>(LinePx.R), Alpha))),
							static_cast<uint8>(FMath::RoundToInt(FMath::Lerp(static_cast<float>(BasePx.G), static_cast<float>(LinePx.G), Alpha))),
							static_cast<uint8>(FMath::RoundToInt(FMath::Lerp(static_cast<float>(BasePx.B), static_cast<float>(LinePx.B), Alpha))),
							255);
					}
				}
			}
			Mip.BulkData.Unlock();
		}
		Tex->UpdateResource();
		TileCache.Add(Key, Tex);
		return Tex;
	}

	void AddWorldDotGrid(
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FLinearColor& BaseColor,
		const FLinearColor& LineColor,
		float X,
		float Y,
		float Width,
		float Height,
		const FVector4& CornerRadii = FVector4(0.f, 0.f, 0.f, 0.f))
	{
		UTexture2D* TileTex = GetOrCreateFloorPatternTexture(BaseColor, LineColor);
		if (!TileTex)
		{
			return;
		}
		FSlateBrush Brush;
		Brush.SetResourceObject(TileTex);
		Brush.Tiling = ESlateBrushTileType::Both;
		Brush.ImageSize = FVector2D(static_cast<float>(TileTex->GetSizeX()), static_cast<float>(TileTex->GetSizeY()));
		const bool bRounded = (CornerRadii.X > 0.f || CornerRadii.Y > 0.f
			|| CornerRadii.Z > 0.f || CornerRadii.W > 0.f);
		if (bRounded)
		{
			Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
			Brush.OutlineSettings.CornerRadii = CornerRadii;
			Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
			Brush.OutlineSettings.Width = 0.f;
		}
		else
		{
			Brush.DrawAs = ESlateBrushDrawType::Image;
		}
		AddBrush(Tree, Canvas, Brush, FLinearColor::White, X, Y, Width, Height);
	}

	void AddPattern(
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FLinearColor& BaseColor,
		const FLinearColor& LineColor,
		float X,
		float Y,
		float Width,
		float Height,
		const FVector4& CornerRadii = FVector4(0.f, 0.f, 0.f, 0.f))
	{
		UMaterialInterface* Pattern = LoadObject<UMaterialInterface>(
			nullptr,
			TEXT("/MordecaiCore/UI/TinTally/Materials/M_UI_PatternFill.M_UI_PatternFill"));
		UMaterialInstanceDynamic* Instance =
			Pattern ? UMaterialInstanceDynamic::Create(Pattern, Canvas) : nullptr;
		if (!Instance)
		{
			return;
		}
		Instance->SetVectorParameterValue(TEXT("Base"), BaseColor);
		Instance->SetVectorParameterValue(TEXT("Line"), LineColor);
		Instance->SetScalarParameterValue(TEXT("Period"), 16.f);
		Instance->SetScalarParameterValue(TEXT("Angle"), 0.f);
		Instance->SetScalarParameterValue(TEXT("LineWidth"), 1.f);
		FSlateBrush Brush;
		Brush.SetResourceObject(Instance);
		Brush.ImageSize = FVector2D(Width, Height);
		const bool bRounded = (CornerRadii.X > 0.f || CornerRadii.Y > 0.f
			|| CornerRadii.Z > 0.f || CornerRadii.W > 0.f);
		if (bRounded)
		{
			Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
			Brush.OutlineSettings.CornerRadii = CornerRadii;
			Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
			Brush.OutlineSettings.Width = 0.f;
		}
		else
		{
			Brush.DrawAs = ESlateBrushDrawType::Image;
		}
		AddBrush(Tree, Canvas, Brush, FLinearColor::White, X, Y, Width, Height);
	}

	FSlateBrush TallyAtlasBrush(UTexture2D* Atlas, int32 Frame, const FVector2D& Size)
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

	void AddAtlasFrame(
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		int32 Frame,
		const FLinearColor& Tint,
		float X,
		float Y,
		float Width,
		float Height)
	{
		UTexture2D* Atlas = LoadObject<UTexture2D>(
			nullptr,
			TEXT("/MordecaiCore/UI/TinTally/Textures/T_UI_TallyAtlas.T_UI_TallyAtlas"));
		AddBrush(
			Tree, Canvas, TallyAtlasBrush(Atlas, Frame, FVector2D(Width, Height)),
			Tint, X, Y, Width, Height);
	}

	void AddRarityBadge(
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		int32 StrokeCount,
		const FLinearColor& Color,
		const FMordecaiUIThemeColors& Colors,
		float X,
		float Y,
		float Size)
	{
		(void)Colors;
		if (StrokeCount == 0)
		{
			AddBox(
				Tree, Canvas, FLinearColor::Transparent, X, Y, Size, Size,
				Size * 0.5f, Color, 3.f);
		}
		else
		{
			AddAtlasFrame(
				Tree, Canvas, FMath::Clamp(StrokeCount, 1, 5), Color,
				X + Size * 0.10f, Y + Size * 0.10f, Size * 0.80f, Size * 0.80f);
		}
	}

	void AddSeal(
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		float X,
		float Y,
		float Size)
	{
		AddBox(Tree, Canvas, Colors.Plate, X, Y, Size, Size, Size * 0.5f, Colors.Rim, 4.f);
		AddBox(
			Tree, Canvas, FLinearColor::Transparent,
			X + 7.f, Y + 7.f, Size - 14.f, Size - 14.f,
			(Size - 14.f) * 0.5f, Colors.Rim, 2.f);
		AddAtlasFrame(
			Tree, Canvas, 5, Colors.Rim,
			X + Size * 0.22f, Y + Size * 0.25f, Size * 0.56f, Size * 0.50f);
	}

	void AddCapDot(
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FLinearColor& Tint,
		float X,
		float Y,
		float Radius = 4.f)
	{
		AddBox(Tree, Canvas, Tint, X - Radius, Y - Radius, Radius * 2.f, Radius * 2.f, Radius);
	}

	UMordecaiTallyWidget* AddTally(
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		int32 Count,
		int32 Max,
		EMordecaiTallyUsage Usage,
		float X,
		float Y,
		float Width,
		float Height)
	{
		UTexture2D* Atlas = LoadObject<UTexture2D>(
			nullptr,
			TEXT("/MordecaiCore/UI/TinTally/Textures/T_UI_TallyAtlas.T_UI_TallyAtlas"));
		const int32 BundleCount = FMath::Max(1, FMath::DivideAndRoundUp(Max, 5));
		const FVector2D FrameSize(Width / BundleCount, Height);
		TArray<FSlateBrush> FillFrames;
		TArray<FSlateBrush> GhostFrames;
		FillFrames.Reserve(6);
		GhostFrames.Reserve(6);
		for (int32 Frame = 0; Frame < 6; ++Frame)
		{
			FSlateBrush Fill = TallyAtlasBrush(Atlas, Frame, FrameSize);
			if (Frame == 0)
			{
				Fill.DrawAs = ESlateBrushDrawType::NoDrawType;
			}
			FillFrames.Add(Fill);
			FSlateBrush Ghost = TallyAtlasBrush(Atlas, 0, FrameSize);
			Ghost.SetUVRegion(FBox2D(FVector2D(0.f, 0.f), FVector2D(1.f / 6.f, 1.f)));
			GhostFrames.Add(Ghost);
		}
		FSlateBrush CapDot;
		CapDot.DrawAs = ESlateBrushDrawType::NoDrawType;
		UMordecaiTallyWidget* Tally = Tree->ConstructWidget<UMordecaiTallyWidget>();
		Tally->SetUsage(Usage);
		Tally->SetFrameBrushes(FillFrames, GhostFrames, CapDot);
		Tally->SetCountAndMax(Count, Max);
		Place(Canvas, Tally, X, Y, Width, Height);
		return Tally;
	}

	void BuildPlateFixture(
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme)
	{
		AddText(
			Tree, Canvas, TEXT("ANATOMY AT 4X · ONE PLATE ACROSS A LIGHT AND A DARK FLOOR"),
			TEXT("kicker"), Colors.TextMuted, 24.f, 22.f, 912.f, 28.f);
		AddBox(Tree, Canvas, Colors.WorldBlockout, 24.f, 60.f, 200.f, 236.f, 10.f);
		AddPattern(
			Tree, Canvas, Colors.WorldBlockout, Colors.WorldBlockoutLine,
			24.f, 60.f, 200.f, 236.f);
		AddBox(Tree, Canvas, Colors.WorldNight, 224.f, 60.f, 200.f, 236.f, 10.f);
		AddPattern(
			Tree, Canvas, Colors.WorldNight, Colors.WorldNightDot,
			224.f, 60.f, 200.f, 236.f);
		AddPrimitive(
			Tree,
			Canvas,
			FMordecaiUIPrimitiveBuilder::Plate(Colors, EMordecaiUIPrintDepth::HUD, Theme),
			TEXT("PlateAnatomy"),
			80.f,
			82.f,
			288.f,
			168.f);
		// The runtime primitive supplies the production layers. These enlarged
		// overlays preserve the preview's exact 4x radius and outside outline.
		constexpr float PlateRadius4x = 48.f;
		constexpr float OutlineRadius4x = 60.f;
		AddBox(
			Tree, Canvas, FLinearColor(Colors.Ink.R, Colors.Ink.G, Colors.Ink.B, 0.55f),
			80.f, 98.f, 288.f, 168.f, OutlineRadius4x);
		AddBox(
			Tree, Canvas, Colors.Plate,
			80.f, 82.f, 288.f, 168.f, OutlineRadius4x, Colors.Ink, 12.f);
		AddBox(
			Tree, Canvas, FLinearColor::Transparent,
			88.f, 90.f, 272.f, 152.f, PlateRadius4x, Colors.Rim, 8.f);
		const FVector2D MarkerPositions[] = {
			FVector2D(53.f, 151.f), FVector2D(159.f, 71.f), FVector2D(349.f, 227.f),
			FVector2D(209.f, 151.f), FVector2D(141.f, 259.f), FVector2D(81.f, 83.f)
		};
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(MarkerPositions); ++Index)
		{
			AddMarker(
				Tree, Canvas, Colors, Index + 1,
				MarkerPositions[Index].X, MarkerPositions[Index].Y);
		}
		const TCHAR* Legend[] = {
			TEXT("Ink outline · 3 px outside"),
			TEXT("Rim · top and left"),
			TEXT("Rim shade · bottom and right"),
			TEXT("Fill · always opaque"),
			TEXT("Print · hard 0, 4 offset"),
			TEXT("Radius · 12, outline 15")
		};
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Legend); ++Index)
		{
			const float RowY = 64.f + Index * 36.f;
			AddMarker(Tree, Canvas, Colors, Index + 1, 456.f, RowY);
			AddText(
				Tree, Canvas, Legend[Index], TEXT("ui_label"), Colors.Text,
				498.f, RowY + 2.f, 416.f, 28.f);
		}

		AddText(
			Tree, Canvas, TEXT("DEPTH LADDER · WORLD, PLATE, INSET, WELL"),
			TEXT("kicker"), Colors.TextMuted, 24.f, 326.f, 912.f, 28.f);
		AddBox(Tree, Canvas, Colors.WorldBlockout, 24.f, 366.f, 400.f, 340.f, 10.f);
		AddPattern(
			Tree, Canvas, Colors.WorldBlockout, Colors.WorldBlockoutLine,
			24.f, 366.f, 400.f, 340.f);
		AddPrimitive(
			Tree,
			Canvas,
			FMordecaiUIPrimitiveBuilder::Plate(Colors, EMordecaiUIPrintDepth::HUD, Theme),
			TEXT("PlateRailHead"),
			56.f,
			394.f,
			320.f,
			56.f);
		AddText(
			Tree, Canvas, TEXT("Kills: 12"), TEXT("num_l"), Colors.Text,
			74.f, 402.f, 278.f, 40.f);
		const TCHAR* SpellNames[] = { TEXT("Fireball"), TEXT("Blink"), TEXT("Stone Skin") };
		const TCHAR* SpellGlyphs[] = { TEXT("fireball"), TEXT("blink"), TEXT("stoneskin") };
		for (int32 Slot = 0; Slot < 3; ++Slot)
		{
			const float SlotX = 54.f + Slot * 106.f;
			AddPrimitive(
				Tree,
				Canvas,
				FMordecaiUIPrimitiveBuilder::Plate(
					Colors, EMordecaiUIPrintDepth::HUD, Theme),
				FString::Printf(TEXT("SpellPlate%d"), Slot),
				SlotX,
				472.f,
				78.f,
				78.f);
			AddPrimitive(
				Tree,
				Canvas,
				FMordecaiUIPrimitiveBuilder::Well(Colors, false),
				FString::Printf(TEXT("SpellWell%d"), Slot),
				SlotX + 8.f,
				480.f,
				62.f,
				62.f);
			AddGlyph(
				Tree, Canvas, SpellGlyphs[Slot], Colors.Text,
				SlotX + 15.f, 487.f, 48.f);
			const int32 PipCount = Slot == 0 ? 3 : Slot == 1 ? 2 : 0;
			const float PipStartX = SlotX + 72.f - (PipCount * 14.f + FMath::Max(0, PipCount - 1) * 3.f);
			for (int32 Pip = 0; Pip < PipCount; ++Pip)
			{
				AddBox(
					Tree, Canvas, Colors.SpellPoints,
					PipStartX + Pip * 17.f, 463.f, 14.f, 14.f, 7.f, Colors.Ink, 2.f);
			}
			AddKeycap(
				Tree,
				Canvas,
				Colors,
				FString::Printf(TEXT("SpellKey%d"), Slot),
				Slot == 0 ? TEXT("Q") : Slot == 1 ? TEXT("E") : TEXT("R"),
				SlotX - 4.f,
				536.f,
				32.f,
				32.f);
			AddText(
				Tree, Canvas, SpellNames[Slot], TEXT("ui_label"), Colors.Ink,
				SlotX - 8.f, 578.f, 96.f, 28.f, ETextJustify::Center);
		}

		AddPrimitive(
			Tree,
			Canvas,
			FMordecaiUIPrimitiveBuilder::Plate(Colors, EMordecaiUIPrintDepth::Menu, Theme),
			TEXT("StoredResources"),
			444.f,
			366.f,
			492.f,
			340.f);
		AddText(
			Tree, Canvas, TEXT("Stored Resources"), TEXT("ui_title"), Colors.Text,
			470.f, 390.f, 440.f, 40.f);
		AddBox(Tree, Canvas, Colors.Rim, 470.f, 438.f, 440.f, 2.f);
		AddPrimitive(
			Tree,
			Canvas,
			FMordecaiUIPrimitiveBuilder::InsetCardWell(Colors),
			TEXT("StoredInset"),
			470.f,
			462.f,
			278.f,
			180.f);
		AddText(
			Tree, Canvas, TEXT("Iron Ore"), TEXT("ui_body"), Colors.Text,
			490.f, 482.f, 160.f, 32.f);
		AddText(
			Tree, Canvas, TEXT("x1"), TEXT("num_s"), Colors.Text,
			672.f, 482.f, 54.f, 28.f, ETextJustify::Right);
		AddText(
			Tree, Canvas, TEXT("Town Stone"), TEXT("ui_body"), Colors.Text,
			490.f, 544.f, 160.f, 32.f);
		AddText(
			Tree, Canvas, TEXT("x1"), TEXT("num_s"), Colors.Text,
			672.f, 544.f, 54.f, 28.f, ETextJustify::Right);
		AddPrimitive(
			Tree,
			Canvas,
			FMordecaiUIPrimitiveBuilder::Well(Colors, false),
			TEXT("OreWell"),
			780.f,
			462.f,
			112.f,
			112.f);
		AddGlyph(Tree, Canvas, TEXT("ore"), Colors.Text, 812.f, 494.f, 48.f);
	}

	void BuildTagFixture(
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme)
	{
		AddText(
			Tree, Canvas, TEXT("ANATOMY AT 2X"),
			TEXT("kicker"), Colors.TextMuted, 24.f, 22.f, 912.f, 28.f);
		AddBox(Tree, Canvas, Colors.WorldBlockout, 24.f, 60.f, 912.f, 184.f, 10.f);
		AddPattern(
			Tree, Canvas, Colors.WorldBlockout, Colors.WorldBlockoutLine,
			24.f, 60.f, 912.f, 184.f);
		AddPrimitive(
			Tree,
			Canvas,
			FMordecaiUIPrimitiveBuilder::Tag(Colors, EMordecaiUIPrintDepth::HUD, Theme),
			TEXT("TagAnatomy"),
			220.f,
			98.f,
			600.f,
			104.f);
		// The anatomy specimen is the canonical 300 x 52 tag rendered at 2x.
		UTextBlock* TagTitle = AddText(
			Tree, Canvas, TEXT("Upgrade Key"), TEXT("ui_title"), Colors.Ink,
			308.f, 116.f, 190.f, 34.f);
		FWidgetTransform TagTitleTransform;
		TagTitleTransform.Scale = FVector2D(2.f, 2.f);
		TagTitle->SetRenderTransformPivot(FVector2D::ZeroVector);
		TagTitle->SetRenderTransform(TagTitleTransform);
		// Eyelet: 12 px well, 3 px enamel-shade and 2 px ink, all at 2x.
		AddBox(Tree, Canvas, Colors.Ink, 242.f, 128.f, 44.f, 44.f, 22.f);
		AddBox(Tree, Canvas, Colors.EnamelShade, 246.f, 132.f, 36.f, 36.f, 18.f);
		AddBox(Tree, Canvas, Colors.Well, 252.f, 138.f, 24.f, 24.f, 12.f);
		AddBox(Tree, Canvas, Colors.Ink, 726.f, 118.f, 58.f, 64.f, 12.f);
		AddRarityBadge(Tree, Canvas, 2, Colors.RarityBlue, Colors, 736.f, 131.f, 38.f);
		const FVector2D MarkerPositions[] = {
			FVector2D(249.f, 67.f), FVector2D(545.f, 195.f), FVector2D(657.f, 135.f),
			FVector2D(747.f, 67.f), FVector2D(199.f, 191.f), FVector2D(843.f, 135.f)
		};
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(MarkerPositions); ++Index)
		{
			AddMarker(
				Tree, Canvas, Colors, Index + 1,
				MarkerPositions[Index].X, MarkerPositions[Index].Y, false);
		}
		const TCHAR* Legend[] = {
			TEXT("Eyelet · well hole and double ring"),
			TEXT("Outline · ink plus hard print"),
			TEXT("Face · enamel, ink text"),
			TEXT("Socket · holds rarity badge"),
			TEXT("Corners · square eyelet end"),
			TEXT("Height · 52 min, padded")
		};
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Legend); ++Index)
		{
			const int32 Column = Index % 2;
			const int32 Row = Index / 2;
			const float MarkerX = 38.f + Column * 450.f;
			const float RowY = 256.f + Row * 30.f;
			AddMarker(Tree, Canvas, Colors, Index + 1, MarkerX, RowY, false);
			AddText(
				Tree, Canvas, Legend[Index], TEXT("ui_label"), Colors.Text,
				MarkerX + 42.f, RowY + 2.f, 390.f, 26.f);
		}

		AddText(
			Tree, Canvas, TEXT("HUNG · THREADED UNDER THE RAIL HEAD, OR FROM A PLATE"),
			TEXT("kicker"), Colors.TextMuted, 24.f, 350.f, 912.f, 28.f);
		AddBox(Tree, Canvas, Colors.WorldBlockout, 24.f, 390.f, 400.f, 316.f, 10.f);
		AddPattern(
			Tree, Canvas, Colors.WorldBlockout, Colors.WorldBlockoutLine,
			24.f, 390.f, 400.f, 316.f);
		AddPrimitive(
			Tree,
			Canvas,
			FMordecaiUIPrimitiveBuilder::Plate(Colors, EMordecaiUIPrintDepth::HUD, Theme),
			TEXT("TagRailHead"),
			56.f,
			408.f,
			320.f,
			56.f);
		AddText(
			Tree, Canvas, TEXT("Kills: 12"), TEXT("num_l"), Colors.Text,
			74.f, 416.f, 278.f, 40.f);
		AddBox(Tree, Canvas, Colors.Ink, 88.f, 458.f, 2.f, 218.f);
		const TCHAR* Labels[] = { TEXT("Iron Ore"), TEXT("Health Potion"), TEXT("Upgrade Key") };
		for (int32 Row = 0; Row < 3; ++Row)
		{
			const float RowY = 478.f + Row * 66.f;
			AddPrimitive(
				Tree,
				Canvas,
				FMordecaiUIPrimitiveBuilder::Tag(
					Colors, EMordecaiUIPrintDepth::HUD, Theme),
				FString::Printf(TEXT("HungTag%d"), Row),
				68.f,
				RowY,
				300.f,
				52.f);
			AddText(
				Tree, Canvas, Labels[Row], TEXT("ui_body"), Colors.Ink,
				116.f, RowY + 10.f, 174.f, 32.f);
			if (Row == 0)
			{
				AddText(
					Tree, Canvas, TEXT("x3"), TEXT("num_s"), Colors.Ink,
					306.f, RowY + 10.f, 42.f, 28.f, ETextJustify::Right);
			}
			else
			{
				AddBox(Tree, Canvas, Colors.Well, 314.f, RowY + 8.f, 36.f, 36.f, 6.f);
				AddRarityBadge(
					Tree, Canvas, Row == 1 ? 0 : 2,
					Row == 1 ? Colors.RarityCommon : Colors.RarityBlue,
					Colors, 319.f, RowY + 13.f, 26.f);
			}
		}

		AddBox(Tree, Canvas, Colors.WorldMire, 444.f, 390.f, 492.f, 316.f, 10.f);
		AddPattern(
			Tree, Canvas, Colors.WorldMire, Colors.WorldMireDot,
			444.f, 390.f, 492.f, 316.f);
		AddPrimitive(
			Tree,
			Canvas,
			FMordecaiUIPrimitiveBuilder::Plate(Colors, EMordecaiUIPrintDepth::HUD, Theme),
			TEXT("GaugePlate"),
			474.f,
			410.f,
			432.f,
			178.f);
		AddText(
			Tree, Canvas, TEXT("HP"), TEXT("ui_label"), Colors.TextMuted,
			500.f, 435.f, 50.f, 30.f);
		AddPrimitive(
			Tree, Canvas, FMordecaiUIPrimitiveBuilder::Well(Colors, true),
			TEXT("HPWell"), 548.f, 438.f, 316.f, 22.f);
		AddBox(Tree, Canvas, Colors.Vital, 552.f, 442.f, 126.f, 14.f, 5.f);
		AddText(
			Tree, Canvas, TEXT("ST"), TEXT("ui_label"), Colors.TextMuted,
			500.f, 484.f, 50.f, 30.f);
		AddPrimitive(
			Tree, Canvas, FMordecaiUIPrimitiveBuilder::Well(Colors, true),
			TEXT("STWell"), 548.f, 487.f, 316.f, 22.f);
		AddBox(Tree, Canvas, Colors.Danger, 552.f, 491.f, 220.f, 14.f, 5.f);
		AddText(
			Tree, Canvas, TEXT("x0.5"), TEXT("num_s"), Colors.DangerText,
			790.f, 480.f, 74.f, 34.f, ETextJustify::Right);
		AddBox(Tree, Canvas, Colors.Rim, 530.f, 584.f, 4.f, 38.f);
		AddPrimitive(
			Tree,
			Canvas,
			FMordecaiUIPrimitiveBuilder::Tag(Colors, EMordecaiUIPrintDepth::HUD, Theme),
			TEXT("ExhaustedTag"),
			500.f,
			614.f,
			382.f,
			66.f);
		AddText(
			Tree, Canvas, TEXT("Exhausted: every action at ×0.5"), TEXT("ui_label"), Colors.Ink,
			550.f, 630.f, 312.f, 30.f);
	}

	void BuildKeycapFixture(
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme)
	{
		AddText(
			Tree, Canvas, TEXT("SHAPE TELLS THE DEVICE"), TEXT("kicker"), Colors.TextMuted,
			24.f, 22.f, 912.f, 28.f);
		AddPrimitive(
			Tree,
			Canvas,
			FMordecaiUIPrimitiveBuilder::Plate(Colors, EMordecaiUIPrintDepth::Menu, Theme),
			TEXT("KeyboardPanel"),
			24.f,
			58.f,
			912.f,
			202.f);
		AddText(
			Tree, Canvas, TEXT("Keyboard and mouse · square caps"), TEXT("ui_title"), Colors.Text,
			46.f, 72.f, 470.f, 38.f);
		AddText(
			Tree, Canvas, TEXT("Radius 8 · 40 x 40 · words use --wide"),
			TEXT("ui_label"), Colors.TextMuted, 520.f, 76.f, 380.f, 32.f, ETextJustify::Right);
		const TCHAR* Keys[] = {
			TEXT("F"), TEXT("I"), TEXT("Q"), TEXT("E"), TEXT("R"), TEXT("1"),
			TEXT("Tab"), TEXT("Esc"), TEXT("Shift"), TEXT("Alt"), TEXT("Space")
		};
		float KeyX = 48.f;
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Keys); ++Index)
		{
			const float Width =
				Index == 10 ? 104.f :
				Index == 8 ? 84.f :
				Index >= 6 ? 72.f :
				40.f;
			AddKeycap(
				Tree, Canvas, Colors, FString::Printf(TEXT("KeyboardKey%d"), Index),
				Keys[Index], KeyX, 116.f, Width, 40.f);
			KeyX += Width + 12.f;
		}
		AddMouseCap(Tree, Canvas, Colors, TEXT("MouseLeft"), 50.f, 180.f, 0);
		AddMouseCap(Tree, Canvas, Colors, TEXT("MouseRight"), 132.f, 180.f, 2);
		AddMouseCap(Tree, Canvas, Colors, TEXT("MouseMiddle"), 214.f, 180.f, 1);
		AddText(
			Tree, Canvas, TEXT("LMB"), TEXT("ui_label"), Colors.TextMuted,
			42.f, 224.f, 56.f, 28.f, ETextJustify::Center);
		AddText(
			Tree, Canvas, TEXT("RMB"), TEXT("ui_label"), Colors.TextMuted,
			124.f, 224.f, 56.f, 28.f, ETextJustify::Center);
		AddText(
			Tree, Canvas, TEXT("MMB"), TEXT("ui_label"), Colors.TextMuted,
			206.f, 224.f, 56.f, 28.f, ETextJustify::Center);
		AddText(
			Tree, Canvas, TEXT("Mouse buttons are drawn, not spelled: the lit button is solid ink."),
			TEXT("ui_label"), Colors.TextMuted, 330.f, 184.f, 540.f, 40.f);

		AddPrimitive(
			Tree,
			Canvas,
			FMordecaiUIPrimitiveBuilder::Plate(Colors, EMordecaiUIPrintDepth::Menu, Theme),
			TEXT("GamepadPanel"),
			24.f,
			278.f,
			912.f,
			230.f);
		AddText(
			Tree, Canvas, TEXT("Gamepad · round, pill, cross"), TEXT("ui_title"), Colors.Text,
			46.f, 292.f, 480.f, 38.f);
		AddText(
			Tree, Canvas, TEXT("Plain letters, no brand colours"), TEXT("ui_label"), Colors.TextMuted,
			560.f, 296.f, 340.f, 32.f, ETextJustify::Right);
		const TCHAR* FaceKeys[] = { TEXT("A"), TEXT("B"), TEXT("X"), TEXT("Y") };
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(FaceKeys); ++Index)
		{
			AddKeycap(
				Tree, Canvas, Colors, FString::Printf(TEXT("Face%d"), Index),
				FaceKeys[Index], 48.f + Index * 50.f, 344.f, 40.f, 40.f,
				EMordecaiKeycapShape::Round);
		}
		AddText(
			Tree, Canvas, TEXT("Face buttons"), TEXT("ui_label"), Colors.TextMuted,
			48.f, 390.f, 190.f, 28.f, ETextJustify::Center);
		AddFacePosition(Tree, Canvas, Colors, 258.f, 344.f);
		AddText(
			Tree, Canvas, TEXT("Position"), TEXT("ui_label"), Colors.TextMuted,
			248.f, 390.f, 60.f, 28.f, ETextJustify::Center);
		AddKeycap(
			Tree, Canvas, Colors, TEXT("LB"), TEXT("LB"), 326.f, 344.f, 66.f, 40.f,
			EMordecaiKeycapShape::Pill);
		AddKeycap(
			Tree, Canvas, Colors, TEXT("RB"), TEXT("RB"), 402.f, 344.f, 66.f, 40.f,
			EMordecaiKeycapShape::Pill);
		AddKeycap(
			Tree, Canvas, Colors, TEXT("LT"), TEXT("LT"), 500.f, 338.f, 58.f, 48.f,
			EMordecaiKeycapShape::Pill);
		AddKeycap(
			Tree, Canvas, Colors, TEXT("RT"), TEXT("RT"), 568.f, 338.f, 58.f, 48.f,
			EMordecaiKeycapShape::Pill);
		AddKeycap(
			Tree, Canvas, Colors, TEXT("StickL"), TEXT("L"), 660.f, 338.f, 48.f, 48.f,
			EMordecaiKeycapShape::Round);
		AddKeycap(
			Tree, Canvas, Colors, TEXT("StickR"), TEXT("R"), 718.f, 338.f, 48.f, 48.f,
			EMordecaiKeycapShape::Round);
		AddText(
			Tree, Canvas, TEXT("Shoulders"), TEXT("ui_label"), Colors.TextMuted,
			324.f, 394.f, 146.f, 28.f, ETextJustify::Center);
		AddText(
			Tree, Canvas, TEXT("Triggers"), TEXT("ui_label"), Colors.TextMuted,
			498.f, 394.f, 130.f, 28.f, ETextJustify::Center);
		AddText(
			Tree, Canvas, TEXT("Stick clicks"), TEXT("ui_label"), Colors.TextMuted,
			658.f, 394.f, 110.f, 28.f, ETextJustify::Center);
		for (int32 Index = 0; Index < 4; ++Index)
		{
			AddDPad(Tree, Canvas, Colors, 48.f + Index * 54.f, 438.f, 40.f);
		}
		AddDPad(Tree, Canvas, Colors, 288.f, 446.f, 32.f);
		AddDPad(Tree, Canvas, Colors, 334.f, 446.f, 32.f);
		AddKeycap(
			Tree, Canvas, Colors, TEXT("MenuKey"), TEXT("Menu"), 430.f, 438.f, 76.f, 40.f,
			EMordecaiKeycapShape::Pill);
		AddKeycap(
			Tree, Canvas, Colors, TEXT("ViewKey"), TEXT("View"), 518.f, 438.f, 76.f, 40.f,
			EMordecaiKeycapShape::Pill);
		AddText(
			Tree, Canvas, TEXT("D-pad up, right, down, left     32 px     Start, Select"),
			TEXT("ui_label"), Colors.TextMuted, 48.f, 480.f, 650.f, 26.f);

		AddText(
			Tree, Canvas, TEXT("STATES"), TEXT("kicker"), Colors.TextMuted,
			24.f, 530.f, 912.f, 28.f);
		AddPrimitive(
			Tree,
			Canvas,
			FMordecaiUIPrimitiveBuilder::Plate(Colors, EMordecaiUIPrintDepth::Menu, Theme),
			TEXT("KeyStates"),
			24.f,
			566.f,
			912.f,
			154.f);
		AddText(
			Tree, Canvas, TEXT("Normal"), TEXT("ui_label"), Colors.TextMuted,
			44.f, 640.f, 100.f, 32.f);
		const TCHAR* StateHeaders[] = {
			TEXT("Key"), TEXT("Wide"), TEXT("Mouse"), TEXT("Face"),
			TEXT("Shoulder"), TEXT("Trigger"), TEXT("Stick"), TEXT("D-pad")
		};
		const float HeaderX[] = {
			152.f, 244.f, 326.f, 430.f, 513.f, 606.f, 703.f, 799.f
		};
		const float HeaderWidth[] = {
			80.f, 80.f, 84.f, 80.f, 100.f, 94.f, 80.f, 90.f
		};
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(StateHeaders); ++Index)
		{
			AddText(
				Tree, Canvas, StateHeaders[Index], TEXT("ui_label"), Colors.TextMuted,
				HeaderX[Index], 586.f, HeaderWidth[Index], 30.f, ETextJustify::Center);
		}
		AddKeycap(Tree, Canvas, Colors, TEXT("StateQ"), TEXT("Q"), 172.f, 632.f);
		AddKeycap(Tree, Canvas, Colors, TEXT("StateEsc"), TEXT("Esc"), 248.f, 632.f, 72.f);
		AddMouseCap(Tree, Canvas, Colors, TEXT("StateMouse"), 348.f, 630.f, 0);
		AddKeycap(
			Tree, Canvas, Colors, TEXT("StateA"), TEXT("A"), 450.f, 632.f, 40.f, 40.f,
			EMordecaiKeycapShape::Round);
		AddKeycap(
			Tree, Canvas, Colors, TEXT("StateLB"), TEXT("LB"), 532.f, 632.f, 62.f, 40.f,
			EMordecaiKeycapShape::Pill);
		AddKeycap(
			Tree, Canvas, Colors, TEXT("StateRT"), TEXT("RT"), 626.f, 628.f, 54.f, 46.f,
			EMordecaiKeycapShape::Pill);
		AddKeycap(
			Tree, Canvas, Colors, TEXT("StateL"), TEXT("L"), 720.f, 628.f, 46.f, 46.f,
			EMordecaiKeycapShape::Round);
		AddDPad(Tree, Canvas, Colors, 824.f, 632.f, 40.f);
	}

	void BuildTallyFixture(
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme)
	{
		AddText(
			Tree, Canvas, TEXT("ONE MARK, EXACTLY THREE JOBS · NOTHING ELSE DRAWS STROKES"),
			TEXT("kicker"), Colors.TextMuted, 24.f, 22.f, 912.f, 28.f);
		const TCHAR* Titles[] = { TEXT("Skill ranks"), TEXT("Rarity"), TEXT("Seal, throbber") };
		for (int32 Index = 0; Index < 3; ++Index)
		{
			const float PanelX = 24.f + Index * 304.f;
			AddPrimitive(
				Tree,
				Canvas,
				FMordecaiUIPrimitiveBuilder::Plate(
					Colors, EMordecaiUIPrintDepth::Menu, Theme),
				FString::Printf(TEXT("TallyUse%d"), Index),
				PanelX,
				58.f,
				288.f,
				272.f);
			AddText(
				Tree, Canvas, FString::FromInt(Index + 1), TEXT("num_l"), Colors.TextMuted,
				PanelX + 18.f, 81.f, 32.f, 40.f);
			AddText(
				Tree, Canvas, Titles[Index], TEXT("ui_title"), Colors.Text,
				PanelX + 56.f, 83.f, 210.f, 38.f);
		}
		AddTally(
			Tree, Canvas, 12, 20, EMordecaiTallyUsage::SkillRank,
			44.f, 148.f, 148.f, 32.f);
		AddCapDot(Tree, Canvas, Colors.Text, 51.f, 152.f, 3.f);
		AddText(
			Tree, Canvas, TEXT("12 / 20"), TEXT("num_m"), Colors.Text,
			198.f, 148.f, 88.f, 32.f, ETextJustify::Right);
		const FLinearColor RarityColors[] = {
			Colors.RarityCommon, Colors.RarityGreen, Colors.RarityBlue,
			Colors.RarityPurple, Colors.RarityRed, Colors.RarityGold
		};
		const float RarityX[] = { 376.f, 411.f, 433.f, 460.f, 495.f, 533.f };
		const float RaritySize[] = { 24.f, 24.f, 24.f, 24.f, 24.f, 30.f };
		for (int32 Rank = 0; Rank < 6; ++Rank)
		{
			AddRarityBadge(
				Tree, Canvas, Rank, RarityColors[Rank], Colors,
				RarityX[Rank], 150.f, RaritySize[Rank]);
		}
		AddSeal(Tree, Canvas, Colors, 650.f, 136.f, 56.f);
		AddTally(
			Tree, Canvas, 3, 5, EMordecaiTallyUsage::LoadingThrobber,
			724.f, 144.f, 48.f, 40.f);
		AddText(
			Tree, Canvas,
			TEXT("20 strokes in text; slashes on milestones 5, 10, 15, 20; rank 1 wears a cap dot."),
			TEXT("ui_label"), Colors.TextMuted, 44.f, 204.f, 244.f, 106.f,
			ETextJustify::Left, true);
		AddText(
			Tree, Canvas,
			TEXT("A ring, then 1 to 4 strokes, then the full bundle: gold means rarity Gold only."),
			TEXT("ui_label"), Colors.TextMuted, 348.f, 204.f, 244.f, 106.f,
			ETextJustify::Left, true);
		AddText(
			Tree, Canvas,
			TEXT("The seal marks titles and receipts; the throbber is for the loading screen only."),
			TEXT("ui_label"), Colors.TextMuted, 652.f, 204.f, 252.f, 106.f,
			ETextJustify::Left, true);

		AddText(
			Tree, Canvas, TEXT("ANATOMY, ENLARGED · RANK 7 OF 10"),
			TEXT("kicker"), Colors.TextMuted, 24.f, 364.f, 912.f, 28.f);
		AddPrimitive(
			Tree,
			Canvas,
			FMordecaiUIPrimitiveBuilder::Plate(Colors, EMordecaiUIPrintDepth::Menu, Theme),
			TEXT("TallyAnatomy"),
			24.f,
			402.f,
			330.f,
			200.f);
		AddTally(
			Tree, Canvas, 7, 10, EMordecaiTallyUsage::SkillRank,
			64.f, 454.f, 246.f, 96.f);
		AddCapDot(Tree, Canvas, Colors.Text, 87.f, 465.f, 6.f);
		const FVector2D AnatomyMarkers[] = {
			FVector2D(72.f, 417.f), FVector2D(113.f, 561.f),
			FVector2D(169.f, 421.f), FVector2D(271.f, 561.f)
		};
		const TCHAR* AnatomyText[] = {
			TEXT("Cap dot on rank 1"),
			TEXT("Four upright strokes"),
			TEXT("Slash closes every five"),
			TEXT("Dotted ghosts show capacity")
		};
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(AnatomyText); ++Index)
		{
			const float RowY = 404.f + Index * 48.f;
			AddMarker(
				Tree, Canvas, Colors, Index + 1,
				AnatomyMarkers[Index].X, AnatomyMarkers[Index].Y);
			AddMarker(Tree, Canvas, Colors, Index + 1, 390.f, RowY);
			AddText(
				Tree, Canvas, AnatomyText[Index], TEXT("ui_label"), Colors.Text,
				432.f, RowY + 2.f, 460.f, 28.f);
		}

		AddText(
			Tree, Canvas, TEXT("SKILL RANKS · THE SKILLS TAB ROW (148 x 24) AND DETAIL (180 x 32)"),
			TEXT("kicker"), Colors.TextMuted, 24.f, 688.f, 912.f, 28.f);
		AddPrimitive(
			Tree,
			Canvas,
			FMordecaiUIPrimitiveBuilder::Plate(Colors, EMordecaiUIPrintDepth::Menu, Theme),
			TEXT("RankList"),
			24.f,
			724.f,
			500.f,
			180.f);
		AddPrimitive(
			Tree,
			Canvas,
			FMordecaiUIPrimitiveBuilder::Plate(Colors, EMordecaiUIPrintDepth::Menu, Theme),
			TEXT("RankDetail"),
			544.f,
			724.f,
			392.f,
			180.f);
		AddText(
			Tree, Canvas, TEXT("Longswords"), TEXT("ui_title"), Colors.Text,
			566.f, 738.f, 250.f, 36.f);
		const TCHAR* Names[] = {
			TEXT("Parrying"), TEXT("Fireball"), TEXT("Blink"),
			TEXT("Stone Skin"), TEXT("Longswords"), TEXT("Dodging")
		};
		const int32 Counts[] = { 0, 1, 4, 5, 12, 20 };
		for (int32 Row = 0; Row < 6; ++Row)
		{
			const float RowY = 732.f + Row * 27.f;
			AddText(
				Tree, Canvas, Names[Row], TEXT("ui_body"),
				Row == 0 ? Colors.TextDisabled : Colors.Text,
				44.f, RowY, 148.f, 28.f);
			AddTally(
				Tree, Canvas, Counts[Row], 20, EMordecaiTallyUsage::SkillRank,
				202.f, RowY + 1.f, 148.f, 24.f);
			if (Counts[Row] > 0)
			{
				AddCapDot(Tree, Canvas, Colors.Text, 205.f, RowY + 4.f, 2.f);
			}
			AddText(
				Tree, Canvas, FString::Printf(TEXT("%d / 20"), Counts[Row]), TEXT("num_m"),
				Row == 0 ? Colors.TextDisabled : Colors.Text,
				376.f, RowY, 126.f, 28.f, ETextJustify::Right);
		}
		AddTally(
			Tree, Canvas, 12, 20, EMordecaiTallyUsage::SkillRank,
			566.f, 782.f, 180.f, 32.f);
		AddCapDot(Tree, Canvas, Colors.Text, 570.f, 786.f, 3.f);
		AddText(
			Tree, Canvas, TEXT("12 / 20"), TEXT("num_m"), Colors.Text,
			806.f, 782.f, 104.f, 32.f, ETextJustify::Right);
		AddText(
			Tree, Canvas, TEXT("1     5      10      15      20"), TEXT("num_s"), Colors.TextMuted,
			562.f, 824.f, 202.f, 26.f);
		AddText(
			Tree, Canvas, TEXT("Detail size · milestone numbers sit under the marks."),
			TEXT("ui_label"), Colors.TextMuted, 566.f, 862.f, 340.f, 30.f);
	}

	void BuildGlyphFixture(
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors)
	{
		static const TCHAR* StatusNames[] = {
			TEXT("burning"), TEXT("bleeding"), TEXT("poisoned"), TEXT("frostbitten"),
			TEXT("frozen"), TEXT("shocked"), TEXT("weakened"), TEXT("brittle"),
			TEXT("silenced"), TEXT("rooted"), TEXT("blinded"), TEXT("fear"),
			TEXT("cursed"), TEXT("exposed"), TEXT("corroded"), TEXT("drenched"),
			TEXT("focused"), TEXT("stoneskin"), TEXT("fireward"), TEXT("blessed"),
			TEXT("restoration"), TEXT("enchanted"), TEXT("blurred"), TEXT("resolved"),
			TEXT("sleeping")
		};
		AddText(
			Tree, Canvas, TEXT("STATUS · 25"), TEXT("kicker"), Colors.TextMuted,
			24.f, 22.f, 912.f, 28.f);
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(StatusNames); ++Index)
		{
			const int32 Column = Index % 6;
			const int32 Row = Index / 6;
			const float CellX = 24.f + Column * 152.f;
			const float CellY = 56.f + Row * 100.f;
			const FString GlyphName(StatusNames[Index]);
			AddBox(
				Tree, Canvas, Colors.PlateRaised, CellX, CellY, 144.f, 92.f,
				8.f, Colors.Lip, 2.f);
			AddGlyph(
				Tree, Canvas, GlyphName, Colors.Text,
				CellX + 23.f, CellY + 14.f, 32.f);
			AddBox(
				Tree, Canvas, Colors.Enamel, CellX + 74.f, CellY + 8.f, 62.f, 44.f,
				6.f);
			AddGlyph(
				Tree, Canvas, GlyphName, Colors.Ink,
				CellX + 95.f, CellY + 20.f, 20.f);
			AddText(
				Tree, Canvas, GlyphName, TEXT("ui_label"), Colors.TextMuted,
				CellX + 4.f, CellY + 58.f, 136.f, 28.f, ETextJustify::Center);
		}
		AddText(
			Tree, Canvas, TEXT("DAMAGE · 16"), TEXT("kicker"), Colors.TextMuted,
			24.f, 576.f, 912.f, 28.f);
		static const TCHAR* DamageNames[] = {
			TEXT("physical"), TEXT("slash"), TEXT("pierce"), TEXT("blunt"),
			TEXT("fire"), TEXT("frost"), TEXT("lightning"), TEXT("poison"),
			TEXT("corrosive"), TEXT("arcane"), TEXT("shadow"), TEXT("radiant"),
			TEXT("heal"), TEXT("crit"), TEXT("block"), TEXT("immune")
		};
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(DamageNames); ++Index)
		{
			const int32 Column = Index % 6;
			const int32 Row = Index / 6;
			const float CellX = 24.f + Column * 152.f;
			const float CellY = 604.f + Row * 100.f;
			const FString GlyphName(DamageNames[Index]);
			AddBox(
				Tree, Canvas, Colors.PlateRaised, CellX, CellY, 144.f, 92.f,
				8.f, Colors.Lip, 2.f);
			AddGlyph(
				Tree, Canvas, GlyphName, Colors.Text,
				CellX + 23.f, CellY + 14.f, 32.f);
			AddBox(
				Tree, Canvas, Colors.Enamel, CellX + 74.f, CellY + 8.f, 62.f, 44.f,
				6.f);
			AddGlyph(
				Tree, Canvas, GlyphName, Colors.Ink,
				CellX + 95.f, CellY + 20.f, 20.f);
			AddText(
				Tree, Canvas, GlyphName, TEXT("ui_label"), Colors.TextMuted,
				CellX + 4.f, CellY + 58.f, 136.f, 28.f, ETextJustify::Center);
		}
	}

	template <typename WidgetType>
	WidgetType* EmbedShippedWidget(
		UMordecaiTinTallyGalleryWidget* Owner,
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FName Name,
		const FVector2D Position,
		const FVector2D Size)
	{
		WidgetType* Widget = Tree->ConstructWidget<WidgetType>(
			WidgetType::StaticClass(), Name);
		if (Owner->GetPlayerContext().IsValid())
		{
			Widget->SetPlayerContext(Owner->GetPlayerContext());
		}
		Widget->Initialize();
		Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
		Place(Canvas, Widget, Position.X, Position.Y, Size.X, Size.Y);
		return Widget;
	}

	void SeedGallerySpells(
		UMordecaiTinTallyGalleryWidget* Owner,
		UMordecaiCombatHUDWidget* HUD,
		UAbilitySystemComponent* ASC)
	{
		const TCHAR* SpellIds[] = {
			TEXT("fireball"), TEXT("blink"), TEXT("stoneskin"), TEXT("restoration")
		};
		const int32 Costs[] = { 3, 2, 4, 3 };
		TArray<TObjectPtr<UMordecaiSpellDataAsset>> Spells;
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(SpellIds); ++Index)
		{
			UMordecaiSpellDataAsset* Spell = NewObject<UMordecaiSpellDataAsset>(Owner);
			Spell->SpellId = FName(SpellIds[Index]);
			Spell->SpellPointCost = Costs[Index];
			Spells.Add(Spell);
		}
		HUD->BindSpellCooldownSlots(ASC, Spells);
		if (UMordecaiSpellCooldownWidget* Cooling =
			Cast<UMordecaiSpellCooldownWidget>(
				HUD->GetNamedWidget(HUD, TEXT("SpellCooldownB"))))
		{
			Cooling->SetPreviewCooldownFraction(0.6f);
		}
	}

	UMordecaiCombatHUDWidget* EmbedGaugeHUD(
		UMordecaiTinTallyGalleryWidget* Owner,
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FName Name,
		float X,
		float Y,
		float Health,
		float Stamina,
		float SpellPoints)
	{
		UCanvasPanel* Clip = Tree->ConstructWidget<UCanvasPanel>(
			UCanvasPanel::StaticClass(),
			FName(*FString::Printf(TEXT("%s_Clip"), *Name.ToString())));
		Clip->SetClipping(EWidgetClipping::ClipToBounds);
		Place(Canvas, Clip, X, Y, 456.f, 152.f);
		UMordecaiCombatHUDWidget* HUD = Tree->ConstructWidget<UMordecaiCombatHUDWidget>(
			UMordecaiCombatHUDWidget::StaticClass(), Name);
		if (Owner->GetPlayerContext().IsValid())
		{
			HUD->SetPlayerContext(Owner->GetPlayerContext());
		}
		HUD->Initialize();
		HUD->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UCanvasPanelSlot* HUDSlot = Clip->AddChildToCanvas(HUD))
		{
			HUDSlot->SetPosition(FVector2D(-32.f));
			HUDSlot->SetSize(FVector2D(1920.f, 1080.f));
		}
		UAbilitySystemComponent* ASC =
			Owner->CreateFixtureASC(Health, Stamina, 0.7f, SpellPoints, 13.f);
		HUD->BindToASC(ASC);
		SeedGallerySpells(Owner, HUD, ASC);
		return HUD;
	}

	void BuildHUDLayoutFixture(
		UMordecaiTinTallyGalleryWidget* Owner,
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme)
	{
		AddBox(Tree, Canvas, Colors.WorldBlockout, 0.f, 0.f, 1920.f, 1080.f);
		AddPattern(Tree, Canvas, Colors.WorldBlockout, Colors.WorldBlockoutLine,
			0.f, 0.f, 1920.f, 1080.f);
		UMordecaiCombatHUDWidget* HUD = EmbedShippedWidget<UMordecaiCombatHUDWidget>(
			Owner, Tree, Canvas, TEXT("GalleryRealCombatHUD"),
			FVector2D::ZeroVector, FVector2D(1920.f, 1080.f));
		UAbilitySystemComponent* ASC =
			Owner->CreateFixtureASC(0.64f, 0.52f, 0.7f, 5.f, 13.f);
		HUD->BindToASC(ASC);
		SeedGallerySpells(Owner, HUD, ASC);
		if (UMordecaiStatusEffectBarWidget* StatusBar =
			Cast<UMordecaiStatusEffectBarWidget>(
				HUD->GetNamedWidget(HUD, TEXT("StatusEffectBar"))))
		{
			StatusBar->SetGalleryPreviewStatuses({
				MordecaiGameplayTags::Status_Frostbitten,
				MordecaiGameplayTags::Status_Focused,
				MordecaiGameplayTags::Status_Burning,
				MordecaiGameplayTags::Status_StoneSkin });
		}
		if (UMordecaiCombatFeedbackWidget* Callout =
			Cast<UMordecaiCombatFeedbackWidget>(
				HUD->GetNamedWidget(HUD, TEXT("CombatFeedback"))))
		{
			Callout->FeedbackDisplayDuration = 30.f;
			Callout->ShowFeedback(TEXT("Parried!"), Colors.Good);
		}
		if (UMordecaiComboCounterWidget* Combo =
			Cast<UMordecaiComboCounterWidget>(
				HUD->GetNamedWidget(HUD, TEXT("ComboCounter"))))
		{
			Combo->SetComboIndex(4);
			Combo->SetComboVisible(true);
		}
	}

	void BuildGaugePlateFixture(
		UMordecaiTinTallyGalleryWidget* Owner,
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme)
	{
		AddText(Tree, Canvas, TEXT("GAUGE PLATE · ALWAYS-ON PLAYER STATE"),
			TEXT("kicker"), Colors.TextMuted, 24.f, 22.f, 912.f, 28.f);
		EmbedGaugeHUD(Owner, Tree, Canvas, TEXT("GalleryRealGaugeHUD_0"),
			24.f, 62.f, 1.f, 0.82f, 13.f);
		EmbedGaugeHUD(Owner, Tree, Canvas, TEXT("GalleryRealGaugeHUD_1"),
			504.f, 62.f, 0.22f, -0.19f, 3.f);
		AddText(Tree, Canvas, TEXT("DAMAGE, HEAL LEAD, TIERS, DEBT AND TOKENS"),
			TEXT("kicker"), Colors.TextMuted, 24.f, 248.f, 912.f, 28.f);
		EmbedGaugeHUD(Owner, Tree, Canvas, TEXT("GalleryRealGaugeHUD_2"),
			252.f, 292.f, 0.64f, 0.52f, 5.f);
		AddText(Tree, Canvas, TEXT("FIXTURES · LOW HEALTH AND EXHAUSTED"),
			TEXT("kicker"), Colors.TextMuted, 24.f, 488.f, 912.f, 28.f);
		EmbedGaugeHUD(Owner, Tree, Canvas, TEXT("GalleryRealGaugeHUD_3"),
			24.f, 530.f, 0.25f, 0.2f, 0.f);
		EmbedGaugeHUD(Owner, Tree, Canvas, TEXT("GalleryRealGaugeHUD_4"),
			504.f, 530.f, 0.72f, -0.37f, 14.f);
	}

	void BuildBarFixture(
		UMordecaiTinTallyGalleryWidget* Owner,
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme)
	{
		AddText(Tree, Canvas, TEXT("BAR · WELL, LIP, FILL, TRAIL, LEAD AND NOTCHES"),
			TEXT("kicker"), Colors.TextMuted, 24.f, 22.f, 912.f, 28.f);
		const float Values[] = { 1.f, 0.76f, 0.35f, 0.18f };
		for (int32 Row = 0; Row < 4; ++Row)
		{
			const float Y = 72.f + Row * 92.f;
			AddBox(Tree, Canvas, Colors.WorldBlockout,
				24.f, Y - 10.f, 912.f, 64.f, 10.f, Colors.Ink, 2.f,
				FName(*FString::Printf(TEXT("GalleryBarStage%d"), Row)));
			AddPattern(Tree, Canvas, Colors.WorldBlockout, Colors.WorldBlockoutLine,
				24.f, Y - 10.f, 912.f, 64.f);
			UMordecaiHealthBarWidget* Bar = EmbedShippedWidget<UMordecaiHealthBarWidget>(
				Owner, Tree, Canvas,
				FName(*FString::Printf(TEXT("GalleryRealHealthBar_%d"), Row)),
				FVector2D(80.f, Y), FVector2D(424.f, 34.f));
			Bar->BindToASC(Owner->CreateFixtureASC(
				Values[Row], 1.f, 0.7f, 5.f, 13.f));
		}
		AddText(Tree, Canvas, TEXT("EXHAUSTED DEBT · LEFT-ANCHORED"), TEXT("kicker"),
			Colors.TextMuted, 24.f, 462.f, 912.f, 28.f);
		UMordecaiStaminaBarWidget* Debt = EmbedShippedWidget<UMordecaiStaminaBarWidget>(
			Owner, Tree, Canvas, TEXT("GalleryRealStaminaDebt_0"),
			FVector2D(80.f, 514.f), FVector2D(424.f, 28.f));
		Debt->BindToASC(Owner->CreateFixtureASC(1.f, -0.194f, 0.7f, 5.f, 13.f));
		AddPrimitive(Tree, Canvas,
			FMordecaiUIPrimitiveBuilder::Plate(
				Colors, EMordecaiUIPrintDepth::HUD, Theme),
			TEXT("GalleryBarScalePanel"), 24.f, 580.f, 912.f, 128.f);
		AddText(Tree, Canvas, TEXT("PLAYER · ENEMY · BOSS · POSTURE"),
			TEXT("kicker"), Colors.TextMuted, 44.f, 594.f, 872.f, 28.f);
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const float X = 48.f + Index * 218.f;
			AddPrimitive(Tree, Canvas, FMordecaiUIPrimitiveBuilder::Well(Colors, true),
				FString::Printf(TEXT("GalleryBarScale%d"), Index), X, 644.f, 184.f, 22.f);
			AddBox(Tree, Canvas,
				Index == 0 ? Colors.Vital : Index == 1 ? Colors.Foe
				: Index == 2 ? Colors.Good : Colors.Posture,
				X + 2.f, 646.f, 116.f + Index * 12.f, 18.f, 3.f);
			AddText(Tree, Canvas,
				Index == 0 ? TEXT("Health") : Index == 1 ? TEXT("Enemy")
				: Index == 2 ? TEXT("Boss") : TEXT("Posture"),
				TEXT("ui_label"), Colors.TextMuted,
				X, 674.f, 184.f, 26.f, ETextJustify::Center);
		}
	}

	void BuildSpellSlotFixture(
		UMordecaiTinTallyGalleryWidget* Owner,
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme)
	{
		AddText(Tree, Canvas, TEXT("SPELL SLOTS · Q E R 1"), TEXT("kicker"),
			Colors.TextMuted, 24.f, 22.f, 912.f, 28.f);
		AddBox(Tree, Canvas, Colors.WorldBlockout,
			24.f, 62.f, 912.f, 148.f, 10.f, Colors.Ink, 2.f,
			FName(TEXT("GallerySpellStage0")));
		AddPattern(Tree, Canvas, Colors.WorldBlockout, Colors.WorldBlockoutLine,
			24.f, 62.f, 912.f, 148.f);
		const TCHAR* Keys[] = { TEXT("Q"), TEXT("E"), TEXT("R"), TEXT("1") };
		const TCHAR* Glyphs[] = { TEXT("fireball"), TEXT("blink"), TEXT("stoneskin"), TEXT("restoration") };
		const int32 Costs[] = { 3, 2, 4, 3 };
		for (int32 Index = 0; Index < 4; ++Index)
		{
			UMordecaiSpellCooldownWidget* Slot =
				EmbedShippedWidget<UMordecaiSpellCooldownWidget>(
					Owner, Tree, Canvas,
					FName(*FString::Printf(TEXT("GalleryRealSpellSlot_%d"), Index)),
					FVector2D(80.f + Index * 178.f, 90.f), FVector2D(78.f));
			UMordecaiSpellDataAsset* Spell = NewObject<UMordecaiSpellDataAsset>(Owner);
			Spell->SpellId = FName(Glyphs[Index]);
			Spell->SpellPointCost = Costs[Index];
			Slot->SetSlotKeyLabel(FText::FromString(Keys[Index]));
			Slot->ConfigureFromSpellData(Spell);
			Slot->SetPreviewCooldownFraction(Index * 0.24f);
		}
		AddText(Tree, Canvas, TEXT("READY · COOLING · UNAFFORDABLE · BLOCKED"),
			TEXT("kicker"), Colors.TextMuted, 24.f, 238.f, 912.f, 28.f);
		AddBox(Tree, Canvas, Colors.WorldBlockout,
			24.f, 260.f, 912.f, 150.f, 10.f, Colors.Ink, 2.f,
			FName(TEXT("GallerySpellStage1")));
		AddPattern(Tree, Canvas, Colors.WorldBlockout, Colors.WorldBlockoutLine,
			24.f, 260.f, 912.f, 150.f);
		for (int32 Index = 0; Index < 4; ++Index)
		{
			UMordecaiSpellCooldownWidget* Slot =
				EmbedShippedWidget<UMordecaiSpellCooldownWidget>(
					Owner, Tree, Canvas,
					FName(*FString::Printf(TEXT("GalleryRealSpellSlot_%d"), Index + 4)),
					FVector2D(80.f + Index * 178.f, 302.f), FVector2D(78.f));
			UMordecaiSpellDataAsset* Spell = NewObject<UMordecaiSpellDataAsset>(Owner);
			Spell->SpellId = FName(Glyphs[Index]);
			Spell->SpellPointCost = Costs[Index];
			Slot->SetSlotKeyLabel(FText::FromString(Keys[Index]));
			Slot->ConfigureFromSpellData(Spell);
			Slot->SetPreviewCooldownFraction(Index == 0 ? 0.f : 0.75f);
		}
		AddPrimitive(Tree, Canvas,
			FMordecaiUIPrimitiveBuilder::Plate(
				Colors, EMordecaiUIPrintDepth::HUD, Theme),
			TEXT("GallerySpellStates"), 24.f, 470.f, 912.f, 230.f);
		AddText(Tree, Canvas, TEXT("SHUTTER HEIGHT = REMAINING / TOTAL"),
			TEXT("kicker"), Colors.TextMuted, 44.f, 486.f, 872.f, 28.f);
		for (int32 Index = 0; Index < 4; ++Index)
		{
			UMordecaiSpellCooldownWidget* Slot =
				EmbedShippedWidget<UMordecaiSpellCooldownWidget>(
					Owner, Tree, Canvas,
					FName(*FString::Printf(TEXT("GalleryRealSpellSlot_%d"), Index + 8)),
					FVector2D(92.f + Index * 212.f, 548.f), FVector2D(78.f));
			UMordecaiSpellDataAsset* Spell = NewObject<UMordecaiSpellDataAsset>(Owner);
			Spell->SpellId = FName(Glyphs[Index]);
			Spell->SpellPointCost = Costs[Index];
			Slot->SetSlotKeyLabel(FText::FromString(Keys[Index]));
			Slot->ConfigureFromSpellData(Spell);
			Slot->SetPreviewCooldownFraction(Index == 0 ? 0.f : Index * 0.25f);
			AddText(Tree, Canvas,
				Index == 0 ? TEXT("Ready") : Index == 1 ? TEXT("Cooling")
				: Index == 2 ? TEXT("Low SP") : TEXT("Silenced"),
				TEXT("ui_label"), Colors.TextMuted,
				62.f + Index * 212.f, 658.f, 138.f, 28.f, ETextJustify::Center);
		}
	}

	void AddSpecBand(
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		float TopY,
		float Height,
		const TCHAR* Title0, const TCHAR* Body0,
		const TCHAR* Title1, const TCHAR* Body1,
		const TCHAR* Title2, const TCHAR* Body2)
	{
		AddBox(Tree, Canvas, Colors.Plate, 0.f, TopY, 960.f, Height, 0.f);
		AddBox(Tree, Canvas, Colors.Lip, 0.f, TopY, 960.f, 2.f, 0.f);
		const TCHAR* Titles[3] = { Title0, Title1, Title2 };
		const TCHAR* Bodies[3] = { Body0, Body1, Body2 };
		const float ColW = 296.f;
		const float ColGap = 12.f;
		for (int32 i = 0; i < 3; ++i)
		{
			const float X = 24.f + i * (ColW + ColGap);
			AddText(Tree, Canvas, Titles[i], TEXT("ui_label"), Colors.Text, X, TopY + 18.f, ColW, 26.f);
			AddText(Tree, Canvas, Bodies[i], TEXT("ui_label"), Colors.TextMuted, X, TopY + 48.f, ColW, Height - 60.f, ETextJustify::Left, /*bWrap=*/true);
		}
	}

	void BuildEnemyTagFixture(
		UMordecaiTinTallyGalleryWidget* Owner,
		UWidgetTree* Tree,
		UCanvasPanel* TopCanvas,
		UCanvasPanel* BottomCanvas,
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme)
	{
		// Full 960x1266 EnemyTag preview card split across TopCanvas (0..686) and BottomCanvas (686..1266):
		//   TopCanvas:
		//     Section 1 (y 0..289): 4 equal cols on WorldBlockout + captions (y 289..343, Plate probe at (12, 315))
		//     Section 2 (y 343..632): 3 cols (1fr 1.2fr 1fr) on WorldSand + captions (y 632..686)
		//   BottomCanvas (local y = card y - 686):
		//     Section 3 (local y 0..290): 4 cols (1fr 1fr 1.6fr 0.9fr) on WorldMire + captions (local y 290..344)
		//     SpecBand (local y 344..580): 3 spec items on Plate
		AddBox(Tree, TopCanvas, Colors.WorldBlockout, 0.f, 0.f, 960.f, 289.f, 0.f);
		AddWorldDotGrid(Tree, TopCanvas, Colors.WorldBlockout, Colors.WorldBlockoutLine, 0.f, 0.f, 960.f, 289.f);
		AddBox(Tree, TopCanvas, Colors.Plate, 0.f, 289.f, 960.f, 54.f, 0.f);

		AddBox(Tree, TopCanvas, Colors.WorldSand, 0.f, 343.f, 960.f, 289.f, 0.f);
		AddWorldDotGrid(Tree, TopCanvas, Colors.WorldSand, Colors.WorldSandDot, 0.f, 343.f, 960.f, 289.f);
		AddBox(Tree, TopCanvas, Colors.Plate, 0.f, 632.f, 960.f, 54.f, 0.f);

		AddBox(Tree, BottomCanvas, Colors.WorldMire, 0.f, 0.f, 960.f, 290.f, 0.f);
		AddWorldDotGrid(Tree, BottomCanvas, Colors.WorldMire, Colors.WorldMireDot, 0.f, 0.f, 960.f, 290.f);
		AddBox(Tree, BottomCanvas, Colors.Plate, 0.f, 290.f, 960.f, 54.f, 0.f);

		const FLinearColor BodyBasic(0.32f, 0.19f, 0.12f, 1.f);
		const FLinearColor BodyElite(0.18f, 0.23f, 0.29f, 1.f);
		const FLinearColor BodySteel(0.35f, 0.34f, 0.31f, 1.f);
		const FLinearColor BodyGhost(0.31f, 0.50f, 0.56f, 1.f);

		auto PlaceEnemyStandin = [Owner, Tree, Theme, &Colors](
			UCanvasPanel* TargetCanvas,
			const TCHAR* Name,
			float CenterX,
			float FloorBottomY,
			float BodyW,
			float BodyH,
			const FLinearColor& BodyColor,
			EMordecaiEnemyTier Tier,
			const FString& DisplayName,
			float HealthPct,
			float TrailPct,
			float PosturePct,
			const TArray<FGameplayTag>& Statuses,
			bool bBroken = false,
			bool bKnockedDown = false,
			bool bFar = false,
			float ShadowW = 76.f,
			float ShadowH = 20.f,
			bool bShowCritWindow = false)
		{
			const float ShadowY = FloorBottomY - ShadowH;
			const float BodyBottomY = ShadowY + ShadowH * 0.5f;
			const float BodyTopY = BodyBottomY - BodyH;
			AddBox(Tree, TargetCanvas, Colors.WorldShade, CenterX - ShadowW * 0.5f, ShadowY, ShadowW, ShadowH, ShadowH * 0.5f);
			AddBox(Tree, TargetCanvas, BodyColor, CenterX - BodyW * 0.5f, BodyTopY, BodyW, BodyH, FMath::Min(BodyW, BodyH) * 0.45f);

			UMordecaiEnemyIndicatorWidget* Tag = Tree->ConstructWidget<UMordecaiEnemyIndicatorWidget>(
				UMordecaiEnemyIndicatorWidget::StaticClass(), FName(Name));
			if (!Tag)
			{
				return;
			}
			if (Owner && Owner->GetPlayerContext().IsValid())
			{
				Tag->SetPlayerContext(Owner->GetPlayerContext());
			}
			Tag->Initialize();
			const float TagGapY = bFar ? 10.f : 14.f;
			const float HalfBoundsW = FMath::Max(BodyW * 0.5f, ShadowW * 0.45f);
			Tag->SetPreviewEnemyBounds(FBox2D(
				FVector2D(-HalfBoundsW, TagGapY),
				FVector2D(HalfBoundsW, TagGapY + BodyH)));
			Tag->ConfigurePreviewState(
				Tier, FText::FromString(DisplayName), HealthPct, TrailPct, PosturePct,
				bBroken, bKnockedDown, Statuses, bFar, Theme, bShowCritWindow);
			if (UCanvasPanelSlot* Slot = TargetCanvas->AddChildToCanvas(Tag))
			{
				Slot->SetAlignment(FVector2D(0.5f, 1.0f));
				Slot->SetPosition(FVector2D(CenterX, BodyTopY - TagGapY));
				Slot->SetAutoSize(true);
			}
		};

		const TArray<FGameplayTag> NoStatuses;
		const TArray<FGameplayTag> BleedingOnly = { MordecaiGameplayTags::Status_Bleeding };
		const TArray<FGameplayTag> FourStatuses = {
			MordecaiGameplayTags::Status_Burning,
			MordecaiGameplayTags::Status_Exposed,
			MordecaiGameplayTags::Status_Poisoned,
			MordecaiGameplayTags::Status_Bleeding,
		};
		const TArray<FGameplayTag> WeakenedOnly = { MordecaiGameplayTags::Status_Weakened };
		const TArray<FGameplayTag> FocusedOnly  = { MordecaiGameplayTags::Status_Focused };

		// Section 1: 4 equal columns (centers 120, 360, 600, 840; floor bottom 267)
		PlaceEnemyStandin(TopCanvas, TEXT("ET_Basic"), 120.f, 267.f, 46.f,  92.f, BodyBasic, EMordecaiEnemyTier::Basic, TEXT("Frontliner"),        1.00f, 1.00f, 1.00f, NoStatuses);
		PlaceEnemyStandin(TopCanvas, TEXT("ET_Hit"),   360.f, 267.f, 38.f,  70.f, BodyBasic, EMordecaiEnemyTier::Basic, TEXT("Goblin Skirmisher"), 0.58f, 0.72f, 0.64f, BleedingOnly);
		PlaceEnemyStandin(TopCanvas, TEXT("ET_Low25"), 600.f, 267.f, 46.f,  92.f, BodySteel, EMordecaiEnemyTier::Basic, TEXT("Skeletal Archer"),   0.21f, 0.21f, 1.00f, FourStatuses);
		PlaceEnemyStandin(TopCanvas, TEXT("ET_Elite"), 840.f, 267.f, 58.f, 108.f, BodyElite, EMordecaiEnemyTier::Elite, TEXT("Corrupted Knight"),  0.86f, 0.86f, 0.42f, WeakenedOnly);

		AddText(Tree, TopCanvas, TEXT("Basic \u00B7 after aggro"),    TEXT("ui_label"), Colors.TextMuted,   8.f, 299.f, 224.f, 28.f, ETextJustify::Center);
		AddText(Tree, TopCanvas, TEXT("Hit \u00B7 DamageTrail"),      TEXT("ui_label"), Colors.TextMuted, 248.f, 299.f, 224.f, 28.f, ETextJustify::Center);
		AddText(Tree, TopCanvas, TEXT("Under 25% \u00B7 3 + N"),      TEXT("ui_label"), Colors.TextMuted, 488.f, 299.f, 224.f, 28.f, ETextJustify::Center);
		AddText(Tree, TopCanvas, TEXT("Elite \u00B7 1 diamond"),      TEXT("ui_label"), Colors.TextMuted, 728.f, 299.f, 224.f, 28.f, ETextJustify::Center);

		// Section 2: 3 columns (1fr 1.2fr 1fr = 300, 360, 300 -> centers 150, 480, 810; floor bottom 610)
		PlaceEnemyStandin(TopCanvas, TEXT("ET_Champ"),    150.f, 610.f, 58.f, 108.f, BodySteel, EMordecaiEnemyTier::Champion, TEXT("Sentinel Frame"),    1.00f, 1.00f, 1.00f, FocusedOnly);
		PlaceEnemyStandin(TopCanvas, TEXT("ET_Miniboss"), 480.f, 610.f, 58.f, 108.f, BodyGhost, EMordecaiEnemyTier::Miniboss, TEXT("Drowned Automaton"), 0.64f, 0.64f, 0.80f, NoStatuses);
		PlaceEnemyStandin(TopCanvas, TEXT("ET_Summon"),   810.f, 610.f, 38.f,  70.f, BodyGhost, EMordecaiEnemyTier::Summon,   TEXT("Echo Clone"),        1.00f, 1.00f, 1.00f, NoStatuses);

		AddText(Tree, TopCanvas, TEXT("Champion \u00B7 2 diamonds, buff"), TEXT("ui_label"), Colors.TextMuted,   8.f, 642.f, 284.f, 28.f, ETextJustify::Center);
		AddText(Tree, TopCanvas, TEXT("Miniboss \u00B7 3 on a ribbon"),    TEXT("ui_label"), Colors.TextMuted, 308.f, 642.f, 344.f, 28.f, ETextJustify::Center);
		AddText(Tree, TopCanvas, TEXT("Summon \u00B7 glyph, lighter pill"),TEXT("ui_label"), Colors.TextMuted, 668.f, 642.f, 284.f, 28.f, ETextJustify::Center);

		// Section 3 (BottomCanvas y 0..290): 4 cols (1fr 1fr 1.6fr 0.9fr -> widths 213, 213, 341, 193)
		//   Col 1 (x 0..213, center 106): Posture Broken
		PlaceEnemyStandin(BottomCanvas, TEXT("ET_Broken"), 106.f, 268.f, 46.f, 92.f, BodyBasic,
			EMordecaiEnemyTier::Basic, TEXT("Frontliner"), 0.46f, 0.58f, 0.70f, NoStatuses, /*bBroken=*/true, /*bKnockedDown=*/false);

		//   Col 2 (x 213..426, center 320): Knocked Down (horizontal 92x40 body + 110px shadow)
		PlaceEnemyStandin(BottomCanvas, TEXT("ET_Down"), 320.f, 268.f, 92.f, 40.f, BodyBasic,
			EMordecaiEnemyTier::Basic, TEXT("Frontliner"), 0.19f, 0.38f, 0.85f, NoStatuses, /*bBroken=*/false, /*bKnockedDown=*/true, /*bFar=*/false, 110.f, 20.f);

		//   Col 3 (x 426..767, body at x 540): Critical window rendered by the real UMordecaiEnemyIndicatorWidget
		const float CritBodyX = 540.f;
		PlaceEnemyStandin(BottomCanvas, TEXT("ET_Crit"), CritBodyX, 268.f, 46.f, 92.f, BodyBasic,
			EMordecaiEnemyTier::Basic, TEXT("Frontliner"), 0.40f, 0.40f, 0.55f, NoStatuses,
			/*bBroken=*/true, /*bKnockedDown=*/false, /*bFar=*/false, 76.f, 20.f, /*bShowCritWindow=*/true);

		//   Col 4 (x 767..960, center 864): Far LOD (> 14 m)
		PlaceEnemyStandin(BottomCanvas, TEXT("ET_Far"), 864.f, 238.f, 26.f, 50.f, BodyElite,
			EMordecaiEnemyTier::Elite, TEXT("Corrupted Knight"), 0.72f, 0.72f, 1.00f, NoStatuses,
			/*bBroken=*/false, /*bKnockedDown=*/false, /*bFar=*/true, 44.f, 12.f);

		AddText(Tree, BottomCanvas, TEXT("Posture Broken \u00B7 1.5 s"),  TEXT("ui_label"), Colors.TextMuted,   4.f, 300.f, 205.f, 28.f, ETextJustify::Center);
		AddText(Tree, BottomCanvas, TEXT("Knocked Down \u00B7 2 s"),      TEXT("ui_label"), Colors.TextMuted, 217.f, 300.f, 205.f, 28.f, ETextJustify::Center);
		AddText(Tree, BottomCanvas, TEXT("Critical window \u00B7 riposte"),TEXT("ui_label"), Colors.TextMuted, 430.f, 300.f, 333.f, 28.f, ETextJustify::Center);
		AddText(Tree, BottomCanvas, TEXT("Far \u00B7 past 14 m"),         TEXT("ui_label"), Colors.TextMuted, 771.f, 300.f, 185.f, 28.f, ETextJustify::Center);

		AddSpecBand(Tree, BottomCanvas, Colors, 344.f, 236.f,
			TEXT("Gauge edge"),
			TEXT("Ink outline outside, a rim line inside: on blockout and sand the ink holds, on mire and night the rim does."),
			TEXT("Gamepad"),
			TEXT("The Riposte key swaps to the RT trigger cap with the last input device. Each screen shows one device."),
			TEXT("Dashed means unavailable"),
			TEXT("A summon is marked by the summon glyph and the lighter pill, never by a dashed rim."));
	}

	void BuildDamageNumberFixture(
		UMordecaiTinTallyGalleryWidget* Owner,
		UWidgetTree* Tree,
		UCanvasPanel* TopCanvas,
		UCanvasPanel* BottomCanvas,
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme)
	{
		// Full 960x1586 DamageNumber preview card split across TopCanvas (0..870) and BottomCanvas (870..1586):
		//   TopCanvas (Plate margin at (12, 12)):
		//     In-context stage (y 66..396) + caption + Every damage type 5x2 grid (y 516..866)
		//   BottomCanvas (local y = card y - 870):
		//     Modifiers 4x2 grid (local y 16..386) + SpecBand (local y 406..716)
		AddText(Tree, TopCanvas,
			TEXT("In context \u00B7 a Longsword chain, a Fireball and a burn on one Frontliner \u00B7 1:1"),
			TEXT("ui_label"), Colors.TextMuted, 24.f, 24.f, 912.f, 28.f);

		const float StageX = 24.f;
		const float StageY = 66.f;
		AddBox(Tree, TopCanvas, Colors.WorldBlockout, StageX, StageY, 912.f, 330.f, 12.f);
		AddWorldDotGrid(Tree, TopCanvas, Colors.WorldBlockout, Colors.WorldBlockoutLine, StageX, StageY, 912.f, 330.f, FVector4(12.f, 12.f, 12.f, 12.f));

		const float FoeCenterX = StageX + 456.f;
		const FLinearColor BodyBasic(0.32f, 0.19f, 0.12f, 1.f);
		AddBox(Tree, TopCanvas, Colors.WorldShade, FoeCenterX - 38.f, StageY + 260.f, 76.f, 20.f, 10.f);
		AddBox(Tree, TopCanvas, BodyBasic, FoeCenterX - 23.f, StageY + 178.f, 46.f, 92.f, 21.f);

		if (UMordecaiEnemyIndicatorWidget* FrontlinerTag = CreateWidget<UMordecaiEnemyIndicatorWidget>(
			Owner, UMordecaiEnemyIndicatorWidget::StaticClass(), TEXT("DN_Context_Frontliner")))
		{
			FrontlinerTag->ConfigurePreviewState(
				EMordecaiEnemyTier::Basic, FText::FromString(TEXT("Frontliner")),
				0.38f, 0.52f, 0.46f, /*bBroken=*/false, /*bKnockedDown=*/false,
				{ MordecaiGameplayTags::Status_Burning }, /*bFar=*/false, Theme);
			if (UCanvasPanelSlot* Slot = TopCanvas->AddChildToCanvas(FrontlinerTag))
			{
				Slot->SetAlignment(FVector2D(0.5f, 0.0f));
				Slot->SetPosition(FVector2D(FoeCenterX, StageY + 60.f));
				Slot->SetAutoSize(true);
			}
		}

		auto PlacePopCentered = [Owner, Theme, &Colors](
			UCanvasPanel* TargetCanvas, const TCHAR* Name, float CenterX, float CenterY,
			const FMordecaiDamagePopEntry& Entry, float Opacity = 1.f)
		{
			UMordecaiDamagePopWidget* Pop = CreateWidget<UMordecaiDamagePopWidget>(
				Owner, UMordecaiDamagePopWidget::StaticClass(), FName(Name));
			if (!Pop)
			{
				return;
			}
			Pop->ApplyPopEntry(Entry, Theme, Colors);
			Pop->SetFadeAlpha(Opacity);
			Pop->SetVisibility(ESlateVisibility::HitTestInvisible);
			if (UCanvasPanelSlot* Slot = TargetCanvas->AddChildToCanvas(Pop))
			{
				Slot->SetAlignment(FVector2D(0.5f, 0.5f));
				Slot->SetPosition(FVector2D(CenterX, CenterY));
				Slot->SetAutoSize(true);
			}
		};

		auto MakeEntry = [](int32 Amt, FGameplayTag Tag, bool bCrit = false, bool bHeal = false,
			bool bBlocked = false, int32 ResSign = 0, bool bImmune = false)
		{
			FMordecaiDamagePopEntry E;
			E.DamageAmount = Amt;
			E.DamageTypeTag = Tag;
			E.bIsCritical = bCrit;
			E.bIsHealing = bHeal;
			E.bBlocked = bBlocked;
			E.ResistanceSign = ResSign;
			E.bImmune = bImmune;
			return E;
		};

		// 5 fanned pops from preview.html (oldest fades cleanly via SetFadeAlpha(0.4f))
		PlacePopCentered(TopCanvas, TEXT("DN_Ctx_12"), StageX + 296.f, StageY + 150.f, MakeEntry(12, MordecaiGameplayTags::Damage_Physical_Slash), 0.4f);
		PlacePopCentered(TopCanvas, TEXT("DN_Ctx_14"), StageX + 600.f, StageY + 166.f, MakeEntry(14, MordecaiGameplayTags::Damage_Physical_Slash), 1.0f);
		PlacePopCentered(TopCanvas, TEXT("DN_Ctx_18"), StageX + 360.f, StageY + 186.f, MakeEntry(18, MordecaiGameplayTags::Damage_Physical_Slash), 1.0f);
		PlacePopCentered(TopCanvas, TEXT("DN_Ctx_25"), StageX + 540.f, StageY + 200.f, MakeEntry(25, MordecaiGameplayTags::Damage_Fire),           1.0f);
		PlacePopCentered(TopCanvas, TEXT("DN_Ctx_03"), StageX + 420.f, StageY + 218.f, MakeEntry(3,  MordecaiGameplayTags::Damage_Fire),           1.0f);

		AddText(Tree, TopCanvas,
			TEXT("Newest at the hit point; older pops fan out and up on alternating sides, never over the tag. Oldest fades over its last 300 ms."),
			TEXT("ui_label"), Colors.TextMuted, 24.f, 412.f, 912.f, 48.f, ETextJustify::Left, /*bWrap=*/true);

		AddText(Tree, TopCanvas,
			TEXT("Every damage type \u00B7 light floor over dark floor"),
			TEXT("ui_label"), Colors.TextMuted, 24.f, 474.f, 912.f, 28.f);

		struct FTypeSample { const TCHAR* Id; const TCHAR* Caption; int32 Amt; FGameplayTag Tag; bool bHeal; };
		const FTypeSample AllTypes[10] = {
			{ TEXT("Physical"),  TEXT("Physical"),                 14, MordecaiGameplayTags::Damage_Physical_Slash, false },
			{ TEXT("Fire"),      TEXT("Fire"),                     25, MordecaiGameplayTags::Damage_Fire,           false },
			{ TEXT("Frost"),     TEXT("Frost"),                    21, MordecaiGameplayTags::Damage_Frost,          false },
			{ TEXT("Lightning"), TEXT("Lightning"),                17, MordecaiGameplayTags::Damage_Lightning,      false },
			{ TEXT("Poison"),    TEXT("Poison"),                    4, MordecaiGameplayTags::Damage_Poison,         false },
			{ TEXT("Corrosive"), TEXT("Corrosive"),                 9, MordecaiGameplayTags::Damage_Corrosive,      false },
			{ TEXT("Arcane"),    TEXT("Arcane"),                   12, MordecaiGameplayTags::Damage_Arcane,         false },
			{ TEXT("Shadow"),    TEXT("Shadow \u00B7 inverted"),   16, MordecaiGameplayTags::Damage_Shadow,         false },
			{ TEXT("Radiant"),   TEXT("Radiant \u00B7 halo"),      22, MordecaiGameplayTags::Damage_Radiant,        false },
			{ TEXT("Heal"),      TEXT("Heal \u00B7 \"+\""),        40, FGameplayTag(),                              true  },
		};

		const float ColW = 172.8f;
		const float ColGap = 12.f;
		for (int32 idx = 0; idx < 10; ++idx)
		{
			const int32 Row = idx / 5;
			const int32 Col = idx % 5;
			const float ColX = 24.f + Col * (ColW + ColGap);
			const float RowTop = 510.f + Row * 180.f;
			const float CenterX = ColX + ColW * 0.5f;
			AddWorldDotGrid(Tree, TopCanvas, Colors.WorldBlockout, Colors.WorldBlockoutLine, ColX, RowTop, ColW, 72.f, FVector4(12.f, 12.f, 0.f, 0.f));
			AddWorldDotGrid(Tree, TopCanvas, Colors.WorldNight, Colors.WorldNightDot, ColX, RowTop + 72.f, ColW, 72.f, FVector4(0.f, 0.f, 12.f, 12.f));

			const FMordecaiDamagePopEntry SampleEntry = MakeEntry(AllTypes[idx].Amt, AllTypes[idx].Tag, false, AllTypes[idx].bHeal);
			PlacePopCentered(TopCanvas, *FString::Printf(TEXT("DN_L_%s"), AllTypes[idx].Id), CenterX, RowTop + 36.f, SampleEntry);
			PlacePopCentered(TopCanvas, *FString::Printf(TEXT("DN_D_%s"), AllTypes[idx].Id), CenterX, RowTop + 108.f, SampleEntry);
			AddText(Tree, TopCanvas, AllTypes[idx].Caption, TEXT("ui_label"), Colors.Text, ColX, RowTop + 148.f, ColW, 26.f, ETextJustify::Center);
		}

		// BottomCanvas (local y 0..716, full card y 870..1586): Modifiers 4x2 grid + SpecBand
		AddText(Tree, BottomCanvas, TEXT("Modifiers"), TEXT("ui_label"), Colors.Text, 24.f, 46.f, 912.f, 28.f);

		struct FModCell
		{
			const TCHAR* Id;
			const TCHAR* Caption;
			FLinearColor Floor;
			FLinearColor Dot;
			FMordecaiDamagePopEntry Entry;
			bool bNoPop;
		};
		const FModCell ModCells[8] = {
			{ TEXT("Crit"),      TEXT("Crit \u00B7 \u00D71.5 and \"!\""), Colors.WorldGrass,    Colors.WorldGrassDot,    MakeEntry(42, MordecaiGameplayTags::Damage_Physical_Slash, true), false },
			{ TEXT("CritFire"),  TEXT("Crit \u00B7 Fireball"),            Colors.WorldNight,    Colors.WorldNightDot,    MakeEntry(38, MordecaiGameplayTags::Damage_Fire, true),           false },
			{ TEXT("Blocked"),   TEXT("Blocked \u00B7 80% size"),         Colors.WorldSand,     Colors.WorldSandDot,     MakeEntry(8,  MordecaiGameplayTags::Damage_Physical_Slash, false, false, true), false },
			{ TEXT("Restore"),   TEXT("Restoration \u00B7 tick"),         Colors.WorldMire,     Colors.WorldMireDot,     MakeEntry(8,  FGameplayTag(), false, true),                       false },
			{ TEXT("WeakFire"),  TEXT("Weakness \u00B7 fire"),            Colors.WorldSnow,     Colors.WorldSnowDot,     MakeEntry(31, MordecaiGameplayTags::Damage_Fire, false, false, false, +1), false },
			{ TEXT("ResPoison"), TEXT("Resisted \u00B7 poison"),          Colors.WorldBlockout, Colors.WorldBlockoutLine,MakeEntry(2,  MordecaiGameplayTags::Damage_Poison, false, false, false, -1), false },
			{ TEXT("ImmFire"),   TEXT("Immune \u00B7 fire"),              Colors.WorldMire,     Colors.WorldMireDot,     MakeEntry(0,  MordecaiGameplayTags::Damage_Fire, false, false, false, 0, true), false },
			{ TEXT("Evaded"),    TEXT("Evaded or parried \u00B7 no number"), Colors.WorldGrass, Colors.WorldGrassDot,    FMordecaiDamagePopEntry(),                                        true  },
		};

		const float ModW = 219.f;
		const float ModGap = 12.f;
		for (int32 idx = 0; idx < 8; ++idx)
		{
			const int32 Row = idx / 4;
			const int32 Col = idx % 4;
			const float X = 24.f + Col * (ModW + ModGap);
			const float Y = 88.f + Row * 168.f;
			AddBox(Tree, BottomCanvas, ModCells[idx].Floor, X, Y, ModW, 120.f, 12.f);
			AddWorldDotGrid(Tree, BottomCanvas, ModCells[idx].Floor, ModCells[idx].Dot, X, Y, ModW, 120.f, FVector4(12.f, 12.f, 12.f, 12.f));
			if (ModCells[idx].bNoPop)
			{
				const float CX = X + ModW * 0.5f;
				AddBox(Tree, BottomCanvas, Colors.WorldShade, CX - 38.f, Y + 86.f, 76.f, 20.f, 10.f);
				AddBox(Tree, BottomCanvas, BodyBasic, CX - 19.f, Y + 24.f, 38.f, 70.f, 17.f);
			}
			else
			{
				PlacePopCentered(BottomCanvas, *FString::Printf(TEXT("DN_M_%s"), ModCells[idx].Id), X + ModW * 0.5f, Y + 60.f, ModCells[idx].Entry);
			}
			AddText(Tree, BottomCanvas, ModCells[idx].Caption, TEXT("ui_label"), Colors.Text, X, Y + 126.f, ModW, 28.f, ETextJustify::Center);
		}

		AddSpecBand(Tree, BottomCanvas, Colors, 490.f, 226.f,
			TEXT("Glyph rule"),
			TEXT("Every non-Physical number carries its type glyph in the stamp. Physical, Slash, Pierce and Blunt carry none: colour alone marks melee."),
			TEXT("Stamp"),
			TEXT("At most one type glyph and one modifier glyph. A blocked or resisted Physical hit shows the modifier alone."),
			TEXT("Build"),
			TEXT("A pool of 20 UMG pops on the HUD root's damage-pop canvas. No Niagara text."));
	}

	void BuildPickupLabelFixture(
		UMordecaiTinTallyGalleryWidget* Owner,
		UWidgetTree* Tree,
		UCanvasPanel* TopCanvas,
		UCanvasPanel* BottomCanvas,
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme)
	{
		// Full 960x1124 PickupLabel preview card split across TopCanvas (0..700) and BottomCanvas (700..1124):
		//   TopCanvas:
		//     Scene A (y 0..300): WorldBlockout with 5 pickups + captions (y 300..350, Plate probe at (12, 325))
		//     Scene B (y 350..650): WorldNight with 7 pickups + captions (y 650..700)
		//   BottomCanvas (local y = card y - 700):
		//     Scene C (local y 0..120): WorldSand with all 6 Far rarity forms + captions (local y 120..168)
		//     SpecBand (local y 168..424): 3 spec items on Plate
		AddBox(Tree, TopCanvas, Colors.WorldBlockout, 0.f, 0.f, 960.f, 300.f, 0.f);
		AddWorldDotGrid(Tree, TopCanvas, Colors.WorldBlockout, Colors.WorldBlockoutLine, 0.f, 0.f, 960.f, 300.f);
		AddBox(Tree, TopCanvas, Colors.Plate, 0.f, 300.f, 960.f, 50.f, 0.f);

		AddBox(Tree, TopCanvas, Colors.WorldNight, 0.f, 350.f, 960.f, 300.f, 0.f);
		AddWorldDotGrid(Tree, TopCanvas, Colors.WorldNight, Colors.WorldNightDot, 0.f, 350.f, 960.f, 300.f);
		AddBox(Tree, TopCanvas, Colors.Plate, 0.f, 650.f, 960.f, 50.f, 0.f);

		AddBox(Tree, BottomCanvas, Colors.WorldSand, 0.f, 0.f, 960.f, 120.f, 0.f);
		AddWorldDotGrid(Tree, BottomCanvas, Colors.WorldSand, Colors.WorldSandDot, 0.f, 0.f, 960.f, 120.f);
		AddBox(Tree, BottomCanvas, Colors.Plate, 0.f, 120.f, 960.f, 48.f, 0.f);

		const FLinearColor ItemPotion(0.45f, 0.17f, 0.16f, 1.f);
		const FLinearColor ItemOre(0.33f, 0.32f, 0.29f, 1.f);
		const FLinearColor ItemStone(0.55f, 0.30f, 0.16f, 1.f);
		const FLinearColor ItemKey(0.30f, 0.50f, 0.56f, 1.f);
		const FLinearColor ItemAmulet(0.24f, 0.30f, 0.38f, 1.f);
		const FLinearColor ItemSword(0.36f, 0.22f, 0.14f, 1.f);

		enum class EMarkerShape : uint8 { Block, Sphere, Cone, Bottle, Blade };
		auto GetMarkerShape = [&](const FLinearColor& C) -> EMarkerShape
		{
			if (C.Equals(ItemKey, 0.01f))    return EMarkerShape::Cone;
			if (C.Equals(ItemAmulet, 0.01f)) return EMarkerShape::Sphere;
			if (C.Equals(ItemPotion, 0.01f)) return EMarkerShape::Bottle;
			if (C.Equals(ItemSword, 0.01f))  return EMarkerShape::Blade;
			return EMarkerShape::Block;
		};
		auto CreateMarkerHeadTexture = [](EMarkerShape Shape, const FLinearColor& BaseColor, float Wf, float Hf) -> UTexture2D*
		{
			const int32 W = FMath::Max(16, FMath::RoundToInt(Wf * 2.f));
			const int32 H = FMath::Max(16, FMath::RoundToInt(Hf * 2.f));
			UTexture2D* Tex = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8);
			if (!Tex || !Tex->GetPlatformData() || Tex->GetPlatformData()->Mips.Num() == 0)
			{
				return nullptr;
			}
			Tex->SRGB = true;
			Tex->Filter = TF_Bilinear;
			Tex->AddressX = TA_Clamp;
			Tex->AddressY = TA_Clamp;

			const FLinearColor HiColor = FMath::Lerp(BaseColor, FLinearColor(0.95f, 0.94f, 0.90f, 1.f), 0.38f);
			const FColor BasePx = BaseColor.ToFColor(true);
			const FColor HiPx = HiColor.ToFColor(true);
			const FColor ClearPx(0, 0, 0, 0);

			FTexture2DMipMap& Mip = Tex->GetPlatformData()->Mips[0];
			FColor* Pixels = static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
			if (Pixels)
			{
				const float CX = W * 0.5f;
				const float CY = H * 0.5f;
				const float RX = W * 0.48f;
				const float RY = H * 0.48f;
				for (int32 y = 0; y < H; ++y)
				{
					const float fy = static_cast<float>(y) + 0.5f;
					for (int32 x = 0; x < W; ++x)
					{
						const float fx = static_cast<float>(x) + 0.5f;
						bool bInside = false;
						bool bHighlight = false;
						switch (Shape)
						{
						case EMarkerShape::Cone:
						{
							// PickupLabel.css:54: clip-path: polygon(50% 0, 100% 100%, 0 100%)
							const float HalfSpan = (fy / static_cast<float>(H)) * CX;
							bInside = FMath::Abs(fx - CX) <= HalfSpan;
							bHighlight = bInside && (fx < CX) && (fy < H * 0.65f);
							break;
						}
						case EMarkerShape::Sphere:
						{
							// PickupLabel.css:55: border-radius: 50% + inset 5px 5px specular crescent
							const float nx = (fx - CX) / RX;
							const float ny = (fy - CY) / RY;
							bInside = (nx * nx + ny * ny) <= 1.0f;
							const float hx = (fx - (CX + RX * 0.25f)) / RX;
							const float hy = (fy - (CY + RY * 0.25f)) / RY;
							bHighlight = bInside && ((hx * hx + hy * hy) > 0.95f) && (fx < CX + RX * 0.2f) && (fy < CY + RY * 0.2f);
							break;
						}
						case EMarkerShape::Bottle:
						{
							const float R = FMath::Min(W, H) * 0.28f;
							const float dx = FMath::Max(0.f, FMath::Abs(fx - CX) - (CX - R));
							const float dy = FMath::Max(0.f, FMath::Abs(fy - CY) - (CY - R));
							bInside = (dx * dx + dy * dy) <= (R * R);
							bHighlight = bInside && (fy < H * 0.26f);
							break;
						}
						case EMarkerShape::Blade:
						{
							bInside = true;
							bHighlight = (fy < H * 0.28f);
							break;
						}
						case EMarkerShape::Block:
						default:
						{
							bInside = true;
							bHighlight = (fy < H * 0.34f);
							break;
						}
						}
						Pixels[y * W + x] = bInside ? (bHighlight ? HiPx : BasePx) : ClearPx;
					}
				}
				Mip.BulkData.Unlock();
			}
			Tex->UpdateResource();
			return Tex;
		};

		auto PlacePickup = [Owner, Tree, Theme, &Colors, &GetMarkerShape, &CreateMarkerHeadTexture](
			UCanvasPanel* TargetCanvas,
			const TCHAR* Name,
			float ItemX, float ItemBaseY,
			float ItemW, float ItemH, float ItemRadius, const FLinearColor& ItemColor,
			const TCHAR* DisplayName,
			EMordecaiItemRarity Rarity,
			bool bUnidentified,
			EMordecaiPickupLabelState State)
		{
			(void)ItemRadius;
			const bool bFar = (State == EMordecaiPickupLabelState::Far);
			const bool bFocused = (State == EMordecaiPickupLabelState::Focused);
			const float TagLeftOffset = bFar ? -12.f : (bFocused ? -20.f : -14.f);

			// Ground contact shadow + preview stand-in head shape (sphere/cone/bottle/block/blade per PickupLabel.css:51-56)
			AddBox(Tree, TargetCanvas, Colors.WorldShade, ItemX - 17.f, ItemBaseY - 6.f, 34.f, 12.f, 6.f);
			const EMarkerShape Shape = GetMarkerShape(ItemColor);
			if (UTexture2D* MarkerTex = CreateMarkerHeadTexture(Shape, ItemColor, ItemW, ItemH))
			{
				UImage* MarkerImg = Tree->ConstructWidget<UImage>(
					UImage::StaticClass(), *FString::Printf(TEXT("%s_MarkerHead"), Name));
				FSlateBrush MarkerBrush;
				MarkerBrush.SetResourceObject(MarkerTex);
				MarkerBrush.DrawAs = ESlateBrushDrawType::Image;
				MarkerBrush.ImageSize = FVector2D(ItemW, ItemH);
				MarkerImg->SetBrush(MarkerBrush);
				MarkerImg->SetVisibility(ESlateVisibility::HitTestInvisible);
				Place(TargetCanvas, MarkerImg, ItemX - ItemW * 0.5f, ItemBaseY - ItemH, ItemW, ItemH);
			}
			else
			{
				AddBox(Tree, TargetCanvas, ItemColor, ItemX - ItemW * 0.5f, ItemBaseY - ItemH, ItemW, ItemH, ItemRadius);
			}

			UMordecaiPickupLabelWidget* Tag = CreateWidget<UMordecaiPickupLabelWidget>(
				Owner, UMordecaiPickupLabelWidget::StaticClass(), FName(Name));
			if (!Tag)
			{
				return;
			}
			Tag->ApplyTheme(Theme, Colors);
			Tag->ConfigureItem(FText::FromString(DisplayName), Rarity, bUnidentified);
			Tag->SetLabelState(State);
			if (UCanvasPanelSlot* Slot = TargetCanvas->AddChildToCanvas(Tag))
			{
				Slot->SetAlignment(FVector2D(0.0f, 1.0f));
				Slot->SetPosition(FVector2D(ItemX + TagLeftOffset, ItemBaseY - ItemH));
				Slot->SetAutoSize(true);
			}
		};

		// Scene A (WorldBlockout, y 0..300)
		PlacePickup(TopCanvas, TEXT("PL_A_Ore"),    60.f, 128.f, 24.f, 22.f,  3.f, ItemOre,    TEXT("Iron Ore"),                   EMordecaiItemRarity::Common, false, EMordecaiPickupLabelState::Near);
		PlacePickup(TopCanvas, TEXT("PL_A_Stone"), 330.f, 122.f, 24.f, 22.f,  3.f, ItemStone,  TEXT("Town Stone"),                 EMordecaiItemRarity::Common, false, EMordecaiPickupLabelState::Near);
		PlacePickup(TopCanvas, TEXT("PL_A_Sword"), 690.f, 128.f, 12.f, 34.f,  4.f, ItemSword,  TEXT("Rusty Sword"),                EMordecaiItemRarity::Common, false, EMordecaiPickupLabelState::Near);
		PlacePickup(TopCanvas, TEXT("PL_A_Pot"),    90.f, 270.f, 18.f, 28.f,  5.f, ItemPotion, TEXT("Health Potion"),              EMordecaiItemRarity::Common, false, EMordecaiPickupLabelState::Near);
		PlacePickup(TopCanvas, TEXT("PL_A_Amu"),   440.f, 266.f, 24.f, 24.f, 12.f, ItemAmulet, TEXT("Unidentified Purple Amulet"), EMordecaiItemRarity::Purple, true,  EMordecaiPickupLabelState::Focused);

		AddText(Tree, TopCanvas, TEXT("Unfocused \u00B7 Common, blockout"),                  TEXT("ui_label"), Colors.TextMuted,  24.f, 310.f, 360.f, 28.f);
		AddText(Tree, TopCanvas, TEXT("Focused \u00B7 nearest in reach \u00B7 keyboard F"),  TEXT("ui_label"), Colors.TextMuted, 420.f, 310.f, 480.f, 28.f);

		// Scene B (WorldNight, y 350..650)
		PlacePickup(TopCanvas, TEXT("PL_B_Key"),    70.f, 480.f, 24.f, 30.f,  4.f, ItemKey,    TEXT("Upgrade Key"),   EMordecaiItemRarity::Blue,   false, EMordecaiPickupLabelState::Near);
		PlacePickup(TopCanvas, TEXT("PL_B_Ember"), 330.f, 476.f, 12.f, 34.f,  4.f, ItemSword,  TEXT("Emberfang"),     EMordecaiItemRarity::Purple, false, EMordecaiPickupLabelState::Near);
		PlacePickup(TopCanvas, TEXT("PL_B_FarP"),  630.f, 450.f, 17.f, 17.f,  8.f, ItemAmulet, TEXT("Purple Relic"),  EMordecaiItemRarity::Purple, false, EMordecaiPickupLabelState::Far);
		PlacePickup(TopCanvas, TEXT("PL_B_FarC"),  730.f, 454.f, 14.f, 20.f,  4.f, ItemPotion, TEXT("Health Potion"), EMordecaiItemRarity::Common, false, EMordecaiPickupLabelState::Far);
		PlacePickup(TopCanvas, TEXT("PL_B_FarB"),  830.f, 448.f, 17.f, 21.f,  3.f, ItemKey,    TEXT("Upgrade Key"),   EMordecaiItemRarity::Blue,   false, EMordecaiPickupLabelState::Far);
		PlacePickup(TopCanvas, TEXT("PL_B_Unk"),    90.f, 620.f, 24.f, 24.f, 12.f, ItemAmulet, TEXT("Unknown Item"),  EMordecaiItemRarity::Purple, true,  EMordecaiPickupLabelState::Near);
		PlacePickup(TopCanvas, TEXT("PL_B_Foc"),   470.f, 618.f, 18.f, 28.f,  5.f, ItemPotion, TEXT("Health Potion"), EMordecaiItemRarity::Common, false, EMordecaiPickupLabelState::Focused);

		AddText(Tree, TopCanvas, TEXT("Partial info off \u00B7 night"), TEXT("ui_label"), Colors.TextMuted,  24.f, 660.f, 320.f, 28.f);
		AddText(Tree, TopCanvas, TEXT("Focused \u00B7 night"),          TEXT("ui_label"), Colors.TextMuted, 420.f, 660.f, 240.f, 28.f);
		AddText(Tree, TopCanvas, TEXT("Far \u00B7 badge only"),         TEXT("ui_label"), Colors.TextMuted, 700.f, 660.f, 240.f, 28.f);

		// Scene C (BottomCanvas local y 0..120): Far form for all 6 rarities on WorldSand
		struct FRaritySample { const TCHAR* Name; EMordecaiItemRarity Rarity; float W; float H; float R; FLinearColor Color; };
		const FRaritySample Ramp[6] = {
			{ TEXT("Common"), EMordecaiItemRarity::Common, 14.f, 20.f, 4.f, ItemPotion },
			{ TEXT("Green"),  EMordecaiItemRarity::Green,  17.f, 17.f, 8.f, ItemAmulet },
			{ TEXT("Blue"),   EMordecaiItemRarity::Blue,   17.f, 21.f, 3.f, ItemKey    },
			{ TEXT("Purple"), EMordecaiItemRarity::Purple, 17.f, 17.f, 8.f, ItemAmulet },
			{ TEXT("Red"),    EMordecaiItemRarity::Red,    10.f, 24.f, 3.f, ItemSword  },
			{ TEXT("Gold"),   EMordecaiItemRarity::Gold,   10.f, 24.f, 3.f, ItemSword  },
		};
		for (int32 i = 0; i < 6; ++i)
		{
			const float ColLeft = i * 160.f;
			PlacePickup(BottomCanvas, *FString::Printf(TEXT("PL_C_%s"), Ramp[i].Name),
				ColLeft + 70.f, 96.f, Ramp[i].W, Ramp[i].H, Ramp[i].R, Ramp[i].Color,
				Ramp[i].Name, Ramp[i].Rarity, false, EMordecaiPickupLabelState::Far);
			AddText(Tree, BottomCanvas, Ramp[i].Name, TEXT("ui_label"), Colors.Text,
				ColLeft, 130.f, 160.f, 28.f, ETextJustify::Center);
		}

		AddSpecBand(Tree, BottomCanvas, Colors, 168.f, 256.f,
			TEXT("Focus"),
			TEXT("Core focus: the ring right outside the tag's ink outline, the ink keyline outside the ring. It holds on blockout and snow as on night."),
			TEXT("Rarity, three ways"),
			TEXT("The band colour, the stroke count in the socket, and the colour word in an unidentified name."),
			TEXT("One device"),
			TEXT("The card draws keyboard and mouse (F). On gamepad the keycap is a round X, the Interact button. Never both at once."));
	}

	EMordecaiKeycapDeviceFamily ParseGalleryDeviceFamily(const FString& State)
	{
		if (State.Equals(TEXT("xbox"), ESearchCase::IgnoreCase))
		{
			return EMordecaiKeycapDeviceFamily::Xbox;
		}
		if (State.Equals(TEXT("playstation"), ESearchCase::IgnoreCase))
		{
			return EMordecaiKeycapDeviceFamily::PlayStation;
		}
		return EMordecaiKeycapDeviceFamily::KeyboardMouse;
	}

	const TCHAR* GalleryDeviceTitle(EMordecaiKeycapDeviceFamily Family)
	{
		switch (Family)
		{
		case EMordecaiKeycapDeviceFamily::Xbox:
			return TEXT("XBOX GAMEPAD (STOCK COMMONINPUT XSX)");
		case EMordecaiKeycapDeviceFamily::PlayStation:
			return TEXT("PLAYSTATION GAMEPAD (STOCK COMMONINPUT PS5)");
		case EMordecaiKeycapDeviceFamily::KeyboardMouse:
		default:
			return TEXT("KEYBOARD & MOUSE (STOCK COMMONINPUT KBM)");
		}
	}

	void BuildKeycapDeviceFixture(
		UMordecaiTinTallyGalleryWidget* Owner,
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme,
		EMordecaiKeycapDeviceFamily Family)
	{
		AddText(Tree, Canvas,
			FString::Printf(TEXT("KEYCAP · %s"), GalleryDeviceTitle(Family)),
			TEXT("kicker"), Colors.TextMuted, 24.f, 22.f, 912.f, 28.f);

		AddPrimitive(Tree, Canvas,
			FMordecaiUIPrimitiveBuilder::Plate(Colors, EMordecaiUIPrintDepth::HUD, Theme),
			TEXT("KeycapDeviceCardTop"), 24.f, 58.f, 912.f, 304.f);
		AddText(Tree, Canvas, TEXT("ACTIONS & SHAPES (INTERACT · SPELLS Q/E/R/1 · SWAP · PAUSE · MOUSE · DPAD)"),
			TEXT("kicker"), Colors.TextMuted, 44.f, 74.f, 872.f, 24.f);

		struct FActionRowEntry
		{
			EMordecaiKeycapAction Action;
			const TCHAR* Label;
			float Width;
		};
		const FActionRowEntry Actions[] = {
			{ EMordecaiKeycapAction::Interact, TEXT("Interact"), 48.f },
			{ EMordecaiKeycapAction::Spell1, TEXT("Spell Q"), 48.f },
			{ EMordecaiKeycapAction::Spell2, TEXT("Spell E"), 48.f },
			{ EMordecaiKeycapAction::Spell3, TEXT("Stone Skin"), 48.f },
			{ EMordecaiKeycapAction::Spell4, TEXT("Spell 1"), 48.f },
			{ EMordecaiKeycapAction::WeaponSwapNext, TEXT("Swap"), 64.f },
			{ EMordecaiKeycapAction::Pause, TEXT("Pause"), 64.f },
			{ EMordecaiKeycapAction::LightAttack, TEXT("Attack"), 48.f },
			{ EMordecaiKeycapAction::HeavyAttack, TEXT("Heavy"), 48.f },
		};
		float CursorX = 44.f;
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Actions); ++Index)
		{
			UMordecaiKeycapWidget* Cap = EmbedShippedWidget<UMordecaiKeycapWidget>(
				Owner, Tree, Canvas,
				FName(*FString::Printf(TEXT("GalleryKeycapAction_%d"), Index)),
				FVector2D(CursorX, 118.f), FVector2D(Actions[Index].Width, 44.f));
			Cap->SetAction(Actions[Index].Action);
			Cap->SetPreviewDeviceFamily(Family);
			Cap->ApplyExplicitTheme(Theme, Colors);
			AddText(Tree, Canvas, Actions[Index].Label, TEXT("ui_label"), Colors.TextMuted,
				CursorX - 10.f, 170.f, Actions[Index].Width + 20.f, 24.f, ETextJustify::Center);
			CursorX += Actions[Index].Width + 46.f;
		}

		// Row 2: Mouse / Pill / Round / DPad / Inventory hint cap
		struct FExtraCap
		{
			FKey KBM;
			FKey Pad;
			const TCHAR* Caption;
			float Width;
		};
		const FExtraCap Extras[] = {
			{ EKeys::I, EKeys::Gamepad_Special_Right, TEXT("Hint (Inv/Menu)"), 56.f },
			{ EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom, TEXT("Dodge/Space"), 84.f },
			{ EKeys::LeftShift, EKeys::Gamepad_LeftThumbstick, TEXT("Sprint"), 74.f },
			{ EKeys::MiddleMouseButton, EKeys::Gamepad_RightThumbstick, TEXT("MMB/RS"), 56.f },
			{ EKeys::LeftAlt, EKeys::Gamepad_LeftTrigger, TEXT("Parry"), 74.f },
			{ EKeys::Invalid, EKeys::Invalid, TEXT("Unbound"), 48.f },
		};
		CursorX = 44.f;
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Extras); ++Index)
		{
			UMordecaiKeycapWidget* Cap = EmbedShippedWidget<UMordecaiKeycapWidget>(
				Owner, Tree, Canvas,
				FName(*FString::Printf(TEXT("GalleryKeycapExtra_%d"), Index)),
				FVector2D(CursorX, 232.f), FVector2D(Extras[Index].Width, 44.f));
			Cap->SetKeyBindings(Extras[Index].KBM, Extras[Index].Pad);
			Cap->SetPreviewDeviceFamily(Family);
			Cap->ApplyExplicitTheme(Theme, Colors);
			AddText(Tree, Canvas, Extras[Index].Caption, TEXT("ui_label"), Colors.TextMuted,
				CursorX - 12.f, 286.f, Extras[Index].Width + 24.f, 24.f, ETextJustify::Center);
			CursorX += Extras[Index].Width + 68.f;
		}

		// Bottom card: Normal, Pressed, Disabled, Unbound states side by side
		AddPrimitive(Tree, Canvas,
			FMordecaiUIPrimitiveBuilder::Plate(Colors, EMordecaiUIPrintDepth::HUD, Theme),
			TEXT("KeycapDeviceCardStates"), 24.f, 386.f, 912.f, 290.f);
		AddText(Tree, Canvas, TEXT("STATES · NORMAL · PRESSED · DISABLED · UNBOUND (DASHED)"),
			TEXT("kicker"), Colors.TextMuted, 44.f, 404.f, 872.f, 24.f);

		struct FStateFixture
		{
			EMordecaiKeycapState State;
			const TCHAR* Name;
			bool bForceUnbound;
		};
		const FStateFixture States[] = {
			{ EMordecaiKeycapState::Normal, TEXT("Normal"), false },
			{ EMordecaiKeycapState::Pressed, TEXT("Pressed"), false },
			{ EMordecaiKeycapState::Disabled, TEXT("Disabled"), false },
			{ EMordecaiKeycapState::Unbound, TEXT("Unbound"), true },
		};
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(States); ++Index)
		{
			const float X = 76.f + Index * 210.f;
			UMordecaiKeycapWidget* Cap = EmbedShippedWidget<UMordecaiKeycapWidget>(
				Owner, Tree, Canvas,
				FName(*FString::Printf(TEXT("GalleryKeycapState_%d"), Index)),
				FVector2D(X, 468.f), FVector2D(52.f, 52.f));
			if (States[Index].bForceUnbound)
			{
				Cap->SetKeyBindings(EKeys::Invalid, EKeys::Invalid);
			}
			else
			{
				Cap->SetAction(EMordecaiKeycapAction::Interact);
				Cap->SetVisualState(States[Index].State);
			}
			Cap->SetPreviewDeviceFamily(Family);
			Cap->ApplyExplicitTheme(Theme, Colors);
			AddText(Tree, Canvas, States[Index].Name, TEXT("ui_label"), Colors.Text,
				X - 30.f, 538.f, 112.f, 28.f, ETextJustify::Center);
		}
	}

	void BuildInteractPromptFixture(
		UMordecaiTinTallyGalleryWidget* Owner,
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme,
		EMordecaiKeycapDeviceFamily Family)
	{
		AddText(Tree, Canvas,
			FString::Printf(TEXT("INTERACT PROMPT · %s"), GalleryDeviceTitle(Family)),
			TEXT("kicker"), Colors.TextMuted, 24.f, 22.f, 912.f, 28.f);
		AddBox(Tree, Canvas, Colors.WorldBlockout, 24.f, 62.f, 912.f, 570.f, 10.f);
		AddPattern(Tree, Canvas, Colors.WorldBlockout, Colors.WorldBlockoutLine,
			24.f, 62.f, 912.f, 570.f);
		const TCHAR* Prompts[] = {
			TEXT("Pick up Unidentified Purple Amulet"),
			TEXT("Pick up Iron Ore"),
			TEXT("")
		};
		for (int32 Row = 0; Row < 3; ++Row)
		{
			const float Y = 120.f + Row * 150.f;
			UMordecaiPickupPromptWidget* Prompt =
				EmbedShippedWidget<UMordecaiPickupPromptWidget>(
					Owner, Tree, Canvas,
					FName(*FString::Printf(TEXT("GalleryRealInteractPrompt_%d"), Row)),
					FVector2D(115.f, Y), FVector2D(720.f, 60.f));
			Prompt->SetGalleryPreviewDeviceFamily(Family);
			Prompt->SetGalleryPreviewPrompt(FText::FromString(Prompts[Row]));
		}
	}

	void BuildLoadoutPlateFixture(
		UMordecaiTinTallyGalleryWidget* Owner,
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme)
	{
		AddText(Tree, Canvas, TEXT("LOADOUT PLATE · NAME, SUBTYPE AND SWAP KEY"),
			TEXT("kicker"), Colors.TextMuted, 24.f, 22.f, 912.f, 28.f);
		AddBox(Tree, Canvas, Colors.WorldBlockout,
			24.f, 62.f, 912.f, 318.f, 10.f, Colors.Ink, 2.f,
			FName(TEXT("GalleryLoadoutStage")));
		AddPattern(Tree, Canvas, Colors.WorldBlockout, Colors.WorldBlockoutLine,
			24.f, 62.f, 912.f, 318.f);
		UMordecaiEquippedWeaponWidget* Loadout =
			EmbedShippedWidget<UMordecaiEquippedWeaponWidget>(
				Owner, Tree, Canvas, TEXT("GalleryRealLoadout_0"),
				FVector2D(70.f, 86.f), FVector2D(340.f, 84.f));
		UMordecaiWeaponDataAsset* Weapon =
			NewObject<UMordecaiWeaponDataAsset>(Owner);
		Weapon->DisplayName = FText::FromString(TEXT("Longsword"));
		Weapon->WeaponType = EMordecaiWeaponType::Longsword;
		Loadout->SetGalleryPreviewWeapon(Weapon);

		AddText(Tree, Canvas, TEXT("STATES"), TEXT("kicker"),
			Colors.TextMuted, 40.f, 408.f, 180.f, 26.f);
		AddText(Tree, Canvas, TEXT("AT REST · GLYPH, NAME, SUBTYPE AND SWAP KEY"),
			TEXT("ui_label"), Colors.Text, 40.f, 448.f, 500.f, 26.f);
		AddText(Tree, Canvas, TEXT("SWAPPING · THE PLATE DIPS; THE NAME TYPES IN"),
			TEXT("ui_label"), Colors.TextMuted, 40.f, 478.f, 420.f, 26.f);
		AddText(Tree, Canvas, TEXT("UNARMED · BLUNT"),
			TEXT("ui_label"), Colors.Text, 40.f, 518.f, 280.f, 26.f);
		AddText(Tree, Canvas, TEXT("LONG NAME · QUARTERSTAFF FITS; LONGER NAMES ELLIPSIZE"),
			TEXT("ui_label"), Colors.TextMuted, 40.f, 558.f, 560.f, 26.f);
		AddText(Tree, Canvas, TEXT("FOUND WEAPON · RARITY AND ELEMENT DATA STAY DATA-DRIVEN"),
			TEXT("ui_label"), Colors.TextMuted, 40.f, 588.f, 520.f, 26.f);
		AddText(Tree, Canvas, TEXT("NO TALLY MARKS OR COMBO COUNT"),
			TEXT("kicker"), Colors.TextMuted, 60.f, 648.f, 360.f, 26.f);
		AddText(Tree, Canvas, TEXT("HUD ANCHOR · BOTTOM RIGHT"),
			TEXT("kicker"), Colors.TextMuted, 60.f, 678.f, 320.f, 26.f);
	}

	void BuildStatusChipFixture(
		UMordecaiTinTallyGalleryWidget* Owner,
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme)
	{
		(void)Theme;
		AddText(Tree, Canvas, TEXT("STATUS CHIPS · SHIPPED BUFF AND DEBUFF WIDGETS"),
			TEXT("kicker"), Colors.TextMuted, 24.f, 22.f, 912.f, 28.f);
		AddBox(Tree, Canvas, Colors.WorldBlockout,
			24.f, 62.f, 912.f, 290.f, 10.f, Colors.Ink, 2.f);
		AddPattern(Tree, Canvas, Colors.WorldBlockout, Colors.WorldBlockoutLine,
			24.f, 62.f, 912.f, 290.f);

		struct FStatusFixture
		{
			FGameplayTag Tag;
			bool bBuff;
			float Duration;
			int32 StackCount;
			bool bCompact;
		};
		const FStatusFixture Fixtures[] = {
			{ MordecaiGameplayTags::Status_StoneSkin, true, 10.f, 1, false },
			{ MordecaiGameplayTags::Status_Focused, true, 0.f, 3, false },
			{ MordecaiGameplayTags::Status_Burning, false, 5.f, 1, false },
			{ MordecaiGameplayTags::Status_Frostbitten, false, 6.f, 3, false },
			{ MordecaiGameplayTags::Status_Focused, true, 0.f, 3, true },
			{ MordecaiGameplayTags::Status_Shocked, false, 5.f, 2, true },
		};
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Fixtures); ++Index)
		{
			const int32 Column = Index % 2;
			const int32 Row = Index / 2;
			UMordecaiStatusEffectIndicatorWidget* Chip =
				EmbedShippedWidget<UMordecaiStatusEffectIndicatorWidget>(
					Owner, Tree, Canvas,
					FName(*FString::Printf(TEXT("GalleryRealStatusChip_%d"), Index)),
					FVector2D(72.f + Column * 426.f, 96.f + Row * 82.f),
					FVector2D(360.f, 52.f));
			Chip->InitializeIndicator(
				Fixtures[Index].Tag,
				Fixtures[Index].bBuff,
				Fixtures[Index].Duration);
			Chip->SetStackCount(Fixtures[Index].StackCount);
			Chip->SetCompact(Fixtures[Index].bCompact);
		}
		AddText(Tree, Canvas, TEXT("FULL · GLYPH, APPROVED NAME, PIPS, FIXED-WIDTH TIME"),
			TEXT("kicker"), Colors.TextMuted, 40.f, 378.f, 840.f, 28.f);
		AddText(Tree, Canvas, TEXT("COMPACT · ONE MODE FOR THE WHOLE TWO-ROW STRIP"),
			TEXT("ui_label"), Colors.Text, 40.f, 420.f, 840.f, 28.f);
		AddText(Tree, Canvas, TEXT("BUFF TAB AND DEBUFF TEETH CARRY POLARITY WITHOUT COLOUR"),
			TEXT("ui_label"), Colors.Text, 40.f, 458.f, 840.f, 28.f);
		AddText(Tree, Canvas, TEXT("MAX EIGHT · +N ONLY IF COMPACT STILL NEEDS A THIRD ROW"),
			TEXT("ui_label"), Colors.Text, 40.f, 496.f, 840.f, 28.f);
		AddText(Tree, Canvas, TEXT("LIVE TWO-ROW STRIP · WIDE PIP CHIPS PRODUCE +N"),
			TEXT("kicker"), Colors.TextMuted, 40.f, 542.f, 840.f, 28.f);
		UMordecaiStatusEffectBarWidget* StatusBar =
			EmbedShippedWidget<UMordecaiStatusEffectBarWidget>(
				Owner, Tree, Canvas, TEXT("GalleryRealStatusBar"),
				FVector2D(252.f, 582.f), FVector2D(456.f, 112.f));
		const TArray<FGameplayTag> GalleryStatuses = {
			MordecaiGameplayTags::Status_Frostbitten.GetTag(),
			MordecaiGameplayTags::Status_Shocked.GetTag(),
			MordecaiGameplayTags::Status_Rooted.GetTag(),
			MordecaiGameplayTags::Status_Silenced.GetTag(),
			MordecaiGameplayTags::Status_Burning.GetTag(),
			MordecaiGameplayTags::Status_Bleeding.GetTag(),
			MordecaiGameplayTags::Status_Poisoned.GetTag(),
			MordecaiGameplayTags::Status_Weakened.GetTag(),
		};
		StatusBar->SetGalleryPreviewStatuses(GalleryStatuses);
	}

	void BuildCombatCalloutFixture(
		UMordecaiTinTallyGalleryWidget* Owner,
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme)
	{
		(void)Theme;
		AddText(Tree, Canvas, TEXT("COMBAT CALLOUT · FIXED BOTTOM, GROWS UPWARD"),
			TEXT("kicker"), Colors.TextMuted, 24.f, 22.f, 912.f, 28.f);
		AddBox(Tree, Canvas, Colors.WorldBlockout,
			24.f, 62.f, 912.f, 430.f, 10.f, Colors.Ink, 2.f);
		AddPattern(Tree, Canvas, Colors.WorldBlockout, Colors.WorldBlockoutLine,
			24.f, 62.f, 912.f, 430.f);
		const TCHAR* Copy[] = {
			TEXT("Perfect Dodge!"),
			TEXT("Parry Failed!"),
			TEXT("Posture Broken!")
		};
		for (int32 SizeIndex = 0; SizeIndex < 3; ++SizeIndex)
		{
			const MordecaiHUDConstants::FCombatCalloutLayout Layout =
				MordecaiHUDConstants::GetCombatCalloutLayout(SizeIndex);
			const float BottomY = 178.f + SizeIndex * 124.f;
			UMordecaiCombatFeedbackWidget* Callout =
				EmbedShippedWidget<UMordecaiCombatFeedbackWidget>(
					Owner, Tree, Canvas,
					FName(*FString::Printf(TEXT("GalleryRealCombatCallout_%d"), SizeIndex)),
					FVector2D(220.f, BottomY - Layout.SlotHeightPx),
					FVector2D(520.f, Layout.SlotHeightPx));
			Callout->FeedbackDisplayDuration = 30.f;
			Callout->SetCalloutFontSize(Layout.FontSizePt);
			Callout->ShowFeedback(
				Copy[SizeIndex],
				SizeIndex == 1 ? Colors.DangerText : Colors.Good);
			AddText(
				Tree, Canvas,
				SizeIndex == 0 ? TEXT("NORMAL · 40 PX")
					: SizeIndex == 1 ? TEXT("LARGE · 48 PX")
					: TEXT("XL · 56 PX"),
				TEXT("ui_label"), Colors.TextMuted,
				44.f, BottomY - 30.f, 160.f, 28.f);
		}

		UMordecaiComboCounterWidget* Combo =
			EmbedShippedWidget<UMordecaiComboCounterWidget>(
				Owner, Tree, Canvas, TEXT("GalleryRealComboCounter"),
				FVector2D(370.f, 516.f), FVector2D(220.f, 36.f));
		Combo->SetComboIndex(6);
		Combo->SetComboVisible(true);
		AddText(Tree, Canvas, TEXT("COMBO · FIXED 108 × 36 PLATE AT CENTRE +184"),
			TEXT("kicker"), Colors.TextMuted, 220.f, 570.f, 520.f, 28.f,
			ETextJustify::Center);
	}

	void BuildDeathScreenFixture(
		UMordecaiTinTallyGalleryWidget* Owner,
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme)
	{
		AddBox(Tree, Canvas, Colors.WorldBlockout, 0.f, 0.f, 1920.f, 1080.f);
		AddPattern(Tree, Canvas, Colors.WorldBlockout, Colors.WorldBlockoutLine,
			0.f, 0.f, 1920.f, 1080.f);
		UMordecaiDeathScreenWidget* Death = EmbedShippedWidget<UMordecaiDeathScreenWidget>(
			Owner, Tree, Canvas, TEXT("GalleryRealDeathScreen"),
			FVector2D::ZeroVector, FVector2D(1920.f, 1080.f));
		Death->ApplyExplicitTheme(Theme, Colors);
		Death->InitializeDeathScreen(5.f, 7);
		Death->TickCountdown(1.8f);
	}

	void BuildDialogFixture(
		UMordecaiTinTallyGalleryWidget* Owner,
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme)
	{
		AddBox(Tree, Canvas, Colors.WorldBlockout, 0.f, 0.f, 1920.f, 1080.f);
		AddPattern(Tree, Canvas, Colors.WorldBlockout, Colors.WorldBlockoutLine,
			0.f, 0.f, 1920.f, 1080.f);

		AddText(Tree, Canvas, TEXT("CONFIRMATION · RISKY LEFT · SAFE RIGHT (DEFAULT FOCUS)"),
			TEXT("kicker"), Colors.Text, 80.f, 44.f, 840.f, 28.f);
		UMordecaiConfirmationDialog* Confirm = EmbedShippedWidget<UMordecaiConfirmationDialog>(
			Owner, Tree, Canvas, TEXT("GalleryRealConfirmDialog"),
			FVector2D(80.f, 82.f), FVector2D(840.f, 460.f));
		Confirm->ApplyExplicitTheme(Theme, Colors);
		Confirm->SetupDialog(
			UCommonGameDialogDescriptor::CreateConfirmationYesNo(
				FText::FromString(TEXT("Leave the Arena?")),
				FText::FromString(TEXT("Unsaved arena progress will end and you will return to the front end."))),
			FCommonMessagingResultDelegate());

		AddText(Tree, Canvas, TEXT("ERROR · DANGER BAND · SINGLE DISMISS ACTION"),
			TEXT("kicker"), Colors.Text, 1000.f, 44.f, 840.f, 28.f);
		UMordecaiErrorDialog* Error = EmbedShippedWidget<UMordecaiErrorDialog>(
			Owner, Tree, Canvas, TEXT("GalleryRealErrorDialog"),
			FVector2D(1000.f, 82.f), FVector2D(840.f, 460.f));
		Error->ApplyExplicitTheme(Theme, Colors);
		Error->SetupDialog(
			UCommonGameDialogDescriptor::CreateConfirmationOk(
				FText::FromString(TEXT("Connection Lost")),
				FText::GetEmpty()),
			FCommonMessagingResultDelegate());

		AddText(Tree, Canvas, TEXT("CONTROLLER DISCONNECTED · PLAIN VOICE · NO CONTINUE BUTTON"),
			TEXT("kicker"), Colors.Text, 540.f, 570.f, 840.f, 28.f);
		UMordecaiControllerDisconnectedScreen* Disconn = EmbedShippedWidget<UMordecaiControllerDisconnectedScreen>(
			Owner, Tree, Canvas, TEXT("GalleryRealControllerDisconnected"),
			FVector2D(540.f, 608.f), FVector2D(840.f, 420.f));
		Disconn->ApplyExplicitTheme(Theme, Colors);
	}

	void BuildItemCardFixture(
		UMordecaiTinTallyGalleryWidget* Owner,
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme)
	{
		AddText(Tree, Canvas, TEXT("ITEM CARDS · IDENTIFIED COMPARE · UNIDENTIFIED · GOLD (NO EQUIP/USE)"),
			TEXT("kicker"), Colors.Text, 80.f, 44.f, 1760.f, 28.f);

		// 1. Rare identified weapon with equipped pill + comparison deltas
		UMordecaiItemCardWidget* RareCard = EmbedShippedWidget<UMordecaiItemCardWidget>(
			Owner, Tree, Canvas, TEXT("GalleryRealItemCard_Rare"),
			FVector2D(120.f, 120.f), FVector2D(384.f, 520.f));
		if (UCanvasPanelSlot* RareSlot = Cast<UCanvasPanelSlot>(RareCard->Slot))
		{
			RareSlot->SetAutoSize(true);
		}
		FMordecaiItemCardData RareData;
		RareData.Rarity = EMordecaiItemRarity::Blue;
		RareData.ItemType = EMordecaiItemType::Weapon;
		RareData.DisplayName = FText::FromString(TEXT("Alder Knight's Blade"));
		RareData.SubtypeLabel = FText::FromString(TEXT("Longsword"));
		RareData.bIsEquipped = true;
		RareData.Description = FText::FromString(TEXT("Balanced steel tempered in the Alder forge."));
		{
			FMordecaiItemCardStatRow Dmg;
			Dmg.Label = FText::FromString(TEXT("Base Damage"));
			Dmg.ValueText = FText::FromString(TEXT("38"));
			Dmg.DeltaText = FText::FromString(TEXT("+6"));
			Dmg.DeltaDirection = EMordecaiStatDeltaDirection::Better;
			RareData.Stats.Add(Dmg);

			FMordecaiItemCardStatRow Spd;
			Spd.Label = FText::FromString(TEXT("Attack Speed"));
			Spd.ValueText = FText::FromString(TEXT("0.95x"));
			Spd.DeltaText = FText::FromString(TEXT("-0.10x"));
			Spd.DeltaDirection = EMordecaiStatDeltaDirection::Worse;
			RareData.Stats.Add(Spd);

			FMordecaiItemCardStatRow Reach;
			Reach.Label = FText::FromString(TEXT("Reach"));
			Reach.ValueText = FText::FromString(TEXT("2.1 m"));
			RareData.Stats.Add(Reach);
		}
		RareData.Effects.Add(FText::FromString(TEXT("Keen Edge (+10% Slash)")));
		RareCard->ApplyExplicitTheme(Theme, Colors);
		RareCard->SetItemData(RareData);

		// 2. Unidentified Epic amulet
		UMordecaiItemCardWidget* UnidCard = EmbedShippedWidget<UMordecaiItemCardWidget>(
			Owner, Tree, Canvas, TEXT("GalleryRealItemCard_Unid"),
			FVector2D(768.f, 120.f), FVector2D(384.f, 440.f));
		if (UCanvasPanelSlot* UnidSlot = Cast<UCanvasPanelSlot>(UnidCard->Slot))
		{
			UnidSlot->SetAutoSize(true);
		}
		FMordecaiItemCardData UnidData;
		UnidData.Rarity = EMordecaiItemRarity::Purple;
		UnidData.ItemType = EMordecaiItemType::MagicalItem;
		UnidData.DisplayName = FText::FromString(TEXT("Unidentified Purple Amulet"));
		UnidData.SubtypeLabel = FText::FromString(TEXT("Amulet"));
		UnidData.bIsUnidentified = true;
		UnidData.bShowPartialInfoBeforeIdentify = true;
		UnidData.Description = FText::FromString(TEXT("A humming charm sealed with arcane wax."));
		UnidCard->ApplyExplicitTheme(Theme, Colors);
		UnidCard->SetItemData(UnidData);

		// 3. Legendary Gold weapon (5 strokes)
		UMordecaiItemCardWidget* GoldCard = EmbedShippedWidget<UMordecaiItemCardWidget>(
			Owner, Tree, Canvas, TEXT("GalleryRealItemCard_Gold"),
			FVector2D(1416.f, 120.f), FVector2D(384.f, 520.f));
		if (UCanvasPanelSlot* GoldSlot = Cast<UCanvasPanelSlot>(GoldCard->Slot))
		{
			GoldSlot->SetAutoSize(true);
		}
		FMordecaiItemCardData GoldData;
		GoldData.Rarity = EMordecaiItemRarity::Gold;
		GoldData.ItemType = EMordecaiItemType::Weapon;
		GoldData.DisplayName = FText::FromString(TEXT("Sunforged Greatsword"));
		GoldData.SubtypeLabel = FText::FromString(TEXT("Greatsword"));
		GoldData.Description = FText::FromString(TEXT("Cast in the first kiln before the ash fell."));
		{
			FMordecaiItemCardStatRow Dmg;
			Dmg.Label = FText::FromString(TEXT("Base Damage"));
			Dmg.ValueText = FText::FromString(TEXT("64"));
			Dmg.DeltaText = FText::FromString(TEXT("+26"));
			Dmg.DeltaDirection = EMordecaiStatDeltaDirection::Better;
			GoldData.Stats.Add(Dmg);
		}
		GoldData.Effects.Add(FText::FromString(TEXT("Radiant Cleave")));
		GoldCard->ApplyExplicitTheme(Theme, Colors);
		GoldCard->SetItemData(GoldData);
	}

	void BuildSpellCardFixture(
		UMordecaiTinTallyGalleryWidget* Owner,
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme)
	{
		AddText(Tree, Canvas, TEXT("SPELL CARDS · STATIC SPELL DATA ONLY · NO LIVE COOLDOWN"),
			TEXT("kicker"), Colors.TextMuted, 24.f, 22.f, 912.f, 28.f);

		UMordecaiSpellDataAsset* Fireball = NewObject<UMordecaiSpellDataAsset>(Owner);
		Fireball->SpellId = FName(TEXT("Fireball"));
		Fireball->DisplayName = FText::FromString(TEXT("Fireball"));
		Fireball->SpellPointCost = 3;
		Fireball->CooldownDuration = 4.0f;
		Fireball->WindupTime = 0.35f;
		Fireball->CastTime = 0.15f;
		Fireball->TargetingType = EMordecaiSpellTargetingType::Projectile;
		Fireball->Range = 1800.f;
		Fireball->MovementPolicy = EMordecaiMovementPolicy::SlowWhileCasting;
		Fireball->BasePower = 45.f;
		Fireball->bInterruptible = true;

		UMordecaiSpellCardWidget* CardA = EmbedShippedWidget<UMordecaiSpellCardWidget>(
			Owner, Tree, Canvas, TEXT("GalleryRealSpellCard_Fireball"),
			FVector2D(48.f, 80.f), FVector2D(384.f, 480.f));
		CardA->ApplyExplicitTheme(Theme, Colors);
		CardA->SetSpellData(Fireball);

		UMordecaiSpellDataAsset* StoneSkin = NewObject<UMordecaiSpellDataAsset>(Owner);
		StoneSkin->SpellId = FName(TEXT("StoneSkin"));
		StoneSkin->DisplayName = FText::FromString(TEXT("Stone Skin"));
		StoneSkin->SpellPointCost = 4;
		StoneSkin->CooldownDuration = 12.0f;
		StoneSkin->WindupTime = 0.f;
		StoneSkin->CastTime = 0.f;
		StoneSkin->TargetingType = EMordecaiSpellTargetingType::Self;
		StoneSkin->Range = 0.f;
		StoneSkin->MovementPolicy = EMordecaiMovementPolicy::FreeMove;
		StoneSkin->BasePower = 0.f;
		StoneSkin->BuffDuration = 10.f;
		StoneSkin->bInterruptible = false;

		UMordecaiSpellCardWidget* CardB = EmbedShippedWidget<UMordecaiSpellCardWidget>(
			Owner, Tree, Canvas, TEXT("GalleryRealSpellCard_StoneSkin"),
			FVector2D(504.f, 80.f), FVector2D(384.f, 480.f));
		CardB->ApplyExplicitTheme(Theme, Colors);
		CardB->SetSpellData(StoneSkin);
	}

	void BuildStatusTooltipFixture(
		UMordecaiTinTallyGalleryWidget* Owner,
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme)
	{
		AddText(Tree, Canvas, TEXT("STATUS TOOLTIPS · SHARED DISPLAY DATA · BUFF VS DEBUFF · NO CODEX/COUNTERPLAY"),
			TEXT("kicker"), Colors.TextMuted, 24.f, 22.f, 912.f, 28.f);

		struct FTipFixture
		{
			FGameplayTag Tag;
			float Remaining;
			int32 Stacks;
			float X;
			float Y;
		};
		const FTipFixture Fixtures[] = {
			{ MordecaiGameplayTags::Status_StoneSkin,   10.0f, 1,  72.f,  96.f },
			{ MordecaiGameplayTags::Status_Focused,      0.0f, 3, 512.f,  96.f },
			{ MordecaiGameplayTags::Status_Burning,      4.5f, 1,  72.f, 380.f },
			{ MordecaiGameplayTags::Status_Frostbitten,  6.0f, 3, 512.f, 380.f },
		};
		for (int32 i = 0; i < UE_ARRAY_COUNT(Fixtures); ++i)
		{
			UMordecaiStatusTooltipWidget* Tip = EmbedShippedWidget<UMordecaiStatusTooltipWidget>(
				Owner, Tree, Canvas,
				FName(*FString::Printf(TEXT("GalleryRealStatusTooltip_%d"), i)),
				FVector2D(Fixtures[i].X, Fixtures[i].Y), FVector2D(340.f, 220.f));
			Tip->ApplyExplicitTheme(Theme, Colors);
			Tip->SetStatus(Fixtures[i].Tag, Fixtures[i].Remaining, Fixtures[i].Stacks);
		}
	}

	// US-112 Front-End Screen Fixtures (appended cleanly at end of anonymous namespace)
	void BuildTitleScreenFixture(
		UMordecaiTinTallyGalleryWidget* Owner,
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme)
	{
		// Stand-in diorama toy-island plinth on the right (x >= 1000), keeping x 0..940 clear per TitleScreen/README.md
		const FMordecaiUIThemeColors WorldColors = FMordecaiUIThemeColors::MakeDiorama();
		AddBox(Tree, Canvas, WorldColors.WorldGrass, 1020.f, 220.f, 760.f, 640.f, 24.f, WorldColors.WorldBlockoutLine, 4.f);
		AddBox(Tree, Canvas, WorldColors.WorldSand, 1180.f, 340.f, 440.f, 380.f, 16.f, WorldColors.WorldBlockoutLine, 2.f);

		UMordecaiTitleScreenWidget* Title = EmbedShippedWidget<UMordecaiTitleScreenWidget>(
			Owner, Tree, Canvas, TEXT("GalleryRealTitleScreen"),
			FVector2D(0.f, 0.f), FVector2D(1920.f, 1080.f));
		if (Title)
		{
			Title->ActivateWidget();
			Title->ApplyExplicitTheme(Theme, Colors);
			if (UMordecaiMenuTagButton* PlayBtn = Title->GetPlayButton())
			{
				PlayBtn->SetVisualFocusForPreview(true);
			}
		}
	}

	TArray<FMordecaiExpeditionDescriptor> LoadPackagedFrontEndPlaylists()
	{
		TArray<FMordecaiExpeditionDescriptor> Descriptors;
		auto TryLoadPlaylist = [&](const TCHAR* PackagePath, const TCHAR* ObjectPath, bool bExpectedDevOnly)
		{
			if (const ULyraUserFacingExperienceDefinition* Def =
				LoadObject<ULyraUserFacingExperienceDefinition>(nullptr, ObjectPath))
			{
				const bool bDev = UMordecaiExpeditionSelectScreen::IsDevOnlyPlaylistAsset(Def);
				Descriptors.Add(UMordecaiExpeditionSelectScreen::MakeDescriptorFromDefinition(Def, PackagePath, bDev));
				return true;
			}
			(void)bExpectedDevOnly;
			return false;
		};

		const bool bHasArena = TryLoadPlaylist(
			TEXT("/MordecaiCore/System/Playlists/DA_Mordecai_Arena"),
			TEXT("/MordecaiCore/System/Playlists/DA_Mordecai_Arena.DA_Mordecai_Arena"),
			false);
		const bool bHasMove = TryLoadPlaylist(
			TEXT("/MordecaiCore/System/Playlists/DA_Mordecai_MovementTest"),
			TEXT("/MordecaiCore/System/Playlists/DA_Mordecai_MovementTest.DA_Mordecai_MovementTest"),
			true);
		const bool bHasCombat = TryLoadPlaylist(
			TEXT("/MordecaiCore/System/Playlists/DA_Mordecai_CombatTest"),
			TEXT("/MordecaiCore/System/Playlists/DA_Mordecai_CombatTest.DA_Mordecai_CombatTest"),
			true);

		if (!bHasArena)
		{
			FMordecaiExpeditionDescriptor Arena;
			Arena.AssetPath = TEXT("/MordecaiCore/System/Playlists/DA_Mordecai_Arena");
			Arena.TileTitle = FText::FromString(TEXT("Mordecai Arena"));
			Arena.TileSubTitle = FText::FromString(TEXT("Dev test arena"));
			Arena.TileDescription = FText::FromString(TEXT("Project Mordecai diorama arena (DevTestMap)"));
			Arena.bIsDefaultExperience = true;
			Arena.bShowInFrontEnd = true;
			Arena.bIsDevOnly = false;
			Arena.SortOrder = 0;
			Descriptors.Add(Arena);
		}
		if (!bHasMove)
		{
			FMordecaiExpeditionDescriptor MoveTest;
			MoveTest.AssetPath = TEXT("/MordecaiCore/System/Playlists/DA_Mordecai_MovementTest");
			MoveTest.TileTitle = FText::FromString(TEXT("MovementTestMap"));
			MoveTest.TileSubTitle = FText::FromString(TEXT("Dev test map"));
			MoveTest.TileDescription = FText::FromString(TEXT("An enemy-free floor with steps."));
			MoveTest.bIsDefaultExperience = false;
			MoveTest.bShowInFrontEnd = true;
			MoveTest.bIsDevOnly = true;
			MoveTest.SortOrder = 1;
			Descriptors.Add(MoveTest);
		}
		if (!bHasCombat)
		{
			FMordecaiExpeditionDescriptor CombatTest;
			CombatTest.AssetPath = TEXT("/MordecaiCore/System/Playlists/DA_Mordecai_CombatTest");
			CombatTest.TileTitle = FText::FromString(TEXT("CombatTestMap"));
			CombatTest.TileSubTitle = FText::FromString(TEXT("Dev test map"));
			CombatTest.TileDescription = FText::FromString(TEXT("A passive TestDummy and a fixed-cadence TestAttacker."));
			CombatTest.bIsDefaultExperience = false;
			CombatTest.bShowInFrontEnd = true;
			CombatTest.bIsDevOnly = true;
			CombatTest.SortOrder = 2;
			Descriptors.Add(CombatTest);
		}

		Descriptors.Sort([](const FMordecaiExpeditionDescriptor& A, const FMordecaiExpeditionDescriptor& B)
		{
			if (A.bIsDevOnly != B.bIsDevOnly) { return !A.bIsDevOnly; }
			if (A.bIsDefaultExperience != B.bIsDefaultExperience) { return A.bIsDefaultExperience; }
			if (A.SortOrder != B.SortOrder) { return A.SortOrder < B.SortOrder; }
			return A.TileTitle.ToString() < B.TileTitle.ToString();
		});
		return Descriptors;
	}

	void BuildExpeditionSelectFixture(
		UMordecaiTinTallyGalleryWidget* Owner,
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme)
	{
		// Theme-invariant stand-in island tiles beneath the ExpeditionSelect veil
		const FMordecaiUIThemeColors WorldColors = FMordecaiUIThemeColors::MakeDiorama();
		AddBox(Tree, Canvas, WorldColors.WorldGrass, 0.f, 0.f, 1920.f, 1080.f, 0.f, FLinearColor::Transparent, 0.f);
		AddBox(Tree, Canvas, WorldColors.WorldSand, 240.f, 180.f, 1440.f, 720.f, 24.f, WorldColors.WorldBlockoutLine, 3.f);

		UMordecaiExpeditionSelectScreen* Screen = EmbedShippedWidget<UMordecaiExpeditionSelectScreen>(
			Owner, Tree, Canvas, TEXT("GalleryRealExpeditionSelect"),
			FVector2D(0.f, 0.f), FVector2D(1920.f, 1080.f));
		if (Screen)
		{
			Screen->SetSuppressDefaultSessionStart(true);
			Screen->SetExpeditionsDirect(LoadPackagedFrontEndPlaylists(), true);
			Screen->ActivateWidget();
			Screen->ApplyExplicitTheme(Theme, Colors);
		}
	}

	void BuildFrontEndBackdropFixture(
		UMordecaiTinTallyGalleryWidget* Owner,
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme)
	{
		// Theme-invariant display-case ground & toy island placement diagram at x >= 980 (P1)
		const FMordecaiUIThemeColors WorldColors = FMordecaiUIThemeColors::MakeDiorama();
		AddBox(Tree, Canvas, WorldColors.WorldNight, 0.f, 0.f, 1920.f, 1080.f, 0.f, FLinearColor::Transparent, 0.f);
		// Plinth & island top face strictly inside x >= 980 (right-hand area, TitleScreen/README.md)
		AddBox(Tree, Canvas, WorldColors.WorldNightDot, 1040.f, 260.f, 780.f, 580.f, 18.f, WorldColors.WorldBlockoutLine, 3.f);
		AddBox(Tree, Canvas, WorldColors.WorldGrass, 1070.f, 290.f, 720.f, 480.f, 14.f, WorldColors.WorldGrassDot, 3.f);
		AddBox(Tree, Canvas, WorldColors.WorldSand, 1180.f, 520.f, 480.f, 110.f, 10.f, WorldColors.WorldSandDot, 2.f);
		AddBox(Tree, Canvas, WorldColors.WorldBlockout, 1340.f, 360.f, 170.f, 120.f, 6.f, WorldColors.WorldNight, 3.f);

		UMordecaiTitleScreenWidget* Title = EmbedShippedWidget<UMordecaiTitleScreenWidget>(
			Owner, Tree, Canvas, TEXT("GalleryBackdropTitleOverlay"),
			FVector2D(0.f, 0.f), FVector2D(1920.f, 1080.f));
		if (Title)
		{
			Title->ActivateWidget();
			Title->ApplyExplicitTheme(Theme, Colors);
		}
	}

	void BuildDevCardsFixture(
		UMordecaiTinTallyGalleryWidget* Owner,
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme)
	{
		AddBox(Tree, Canvas, Colors.Veil, 0.f, 0.f, 1920.f, 1080.f, 0.f, FLinearColor::Transparent, 0.f);
		const TArray<FMordecaiExpeditionDescriptor> All = LoadPackagedFrontEndPlaylists();
		TArray<FMordecaiExpeditionDescriptor> DevOnly;
		for (const FMordecaiExpeditionDescriptor& Desc : All)
		{
			if (Desc.bIsDevOnly)
			{
				DevOnly.Add(Desc);
			}
		}

		for (int32 Idx = 0; Idx < DevOnly.Num(); ++Idx)
		{
			const float Y = 180.f + Idx * 320.f;
			for (int32 Focused = 0; Focused < 2; ++Focused)
			{
				const float X = Focused == 0 ? 180.f : 980.f;
				UMordecaiExpeditionCard* Card = EmbedShippedWidget<UMordecaiExpeditionCard>(
					Owner, Tree, Canvas,
					FName(*FString::Printf(TEXT("GalleryDevCard_%d_%d"), Idx, Focused)),
					FVector2D(X, Y), FVector2D(620.f, 260.f));
				if (Card)
				{
					Card->SetCompactDevCard(true);
					Card->SetExpeditionDescriptor(DevOnly[Idx]);
					Card->ApplyExplicitTheme(Theme, Colors);
					Card->SetVisualFocusForPreview(Focused == 1);
				}
			}
		}
	}

	void BuildBoundActionBarFixture(
		UMordecaiTinTallyGalleryWidget* Owner,
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme)
	{
		AddBox(Tree, Canvas, Colors.Ink, 0.f, 0.f, 1920.f, 1080.f, 0.f, FLinearColor::Transparent, 0.f);

		auto MakePlateBar = [&](const TCHAR* Name, float X, float Y, const TArray<FMordecaiBoundActionHintSpec>& Specs, EMordecaiKeycapDeviceFamily Family)
		{
			UBorder* Plate = AddBox(Tree, Canvas, Colors.Plate, X, Y, 620.f, 64.f, 8.f, Colors.Rim, 2.f, FName(*FString::Printf(TEXT("%s_Plate"), Name)));
			Plate->SetPadding(FMargin(18.f, 10.f));
			if (UCanvasPanelSlot* Slot = Cast<UCanvasPanelSlot>(Plate->Slot))
			{
				Slot->SetAutoSize(true);
			}
			UMordecaiBoundActionBar* Bar = Tree->ConstructWidget<UMordecaiBoundActionBar>(
				UMordecaiBoundActionBar::StaticClass(), FName(Name));
			Bar->PopulatePreviewEntries(Specs);
			Bar->ApplyExplicitTheme(Theme, Colors);
			for (UMordecaiBoundActionButton* Btn : Bar->GetActionButtons())
			{
				if (Btn)
				{
					if (UMordecaiKeycapWidget* P = Btn->GetPrimaryKeycapWidget()) { P->SetPreviewDeviceFamily(Family); }
					if (UMordecaiKeycapWidget* S = Btn->GetSecondaryKeycapWidget()) { S->SetPreviewDeviceFamily(Family); }
				}
			}
			Plate->AddChild(Bar);
		};

		const TArray<FMordecaiBoundActionHintSpec> TitleSpecs = {
			{ TEXT("FrontEnd_MoveVertical"), FText::FromString(TEXT("Move")), EKeys::Up, EKeys::Gamepad_DPad_Up, EKeys::Down, EKeys::Gamepad_DPad_Down },
			{ TEXT("FrontEnd_Select"), FText::FromString(TEXT("Select")), EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom, FKey(), FKey() },
		};
		const TArray<FMordecaiBoundActionHintSpec> ExpSpecs = {
			{ TEXT("FrontEnd_MoveHorizontal"), FText::FromString(TEXT("Move")), EKeys::Left, EKeys::Gamepad_DPad_Left, EKeys::Right, EKeys::Gamepad_DPad_Right },
			{ TEXT("FrontEnd_Start"), FText::FromString(TEXT("Start")), EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom, FKey(), FKey() },
			{ TEXT("FrontEnd_Back"), FText::FromString(TEXT("Back")), EKeys::Escape, EKeys::Gamepad_FaceButton_Right, FKey(), FKey() },
		};

		MakePlateBar(TEXT("TitleBar_KBM"), 160.f, 180.f, TitleSpecs, EMordecaiKeycapDeviceFamily::KeyboardMouse);
		MakePlateBar(TEXT("TitleBar_Xbox"), 160.f, 300.f, TitleSpecs, EMordecaiKeycapDeviceFamily::Xbox);
		MakePlateBar(TEXT("ExpeditionBar_KBM"), 160.f, 480.f, ExpSpecs, EMordecaiKeycapDeviceFamily::KeyboardMouse);
		MakePlateBar(TEXT("ExpeditionBar_Xbox"), 160.f, 600.f, ExpSpecs, EMordecaiKeycapDeviceFamily::Xbox);
	}

	void BuildLoadingScreenFixture(
		UMordecaiTinTallyGalleryWidget* Owner,
		UWidgetTree* Tree,
		UCanvasPanel* Canvas,
		const FMordecaiUIThemeColors& Colors,
		EMordecaiUITheme Theme)
	{
		UMordecaiLoadingScreenWidget* Loading = EmbedShippedWidget<UMordecaiLoadingScreenWidget>(
			Owner, Tree, Canvas, TEXT("GalleryRealLoadingScreen"),
			FVector2D(0.f, 0.f), FVector2D(1920.f, 1080.f));
		if (Loading)
		{
			Loading->ApplyExplicitTheme(Theme, Colors);
			Loading->AdvanceThrobber(0.35f); // Frame 3: three lit strokes over dotted ghost
			Loading->SetThrobberPausedForPreview(true); // V9: freeze tick during deterministic gallery settle
			Loading->SetTip(
				FText::FromString(TEXT("Pick up items. You can carry everything you find.")),
				EKeys::F,
				EKeys::Gamepad_FaceButton_Left);
		}
	}

	// V8: Walk the full ancestor visibility chain inside the owning WidgetTree scope; treat Collapsed/Hidden ancestors as invisible.
	bool IsWidgetVisibleInTree(const UWidget* Widget)
	{
		const UWidget* Cur = Widget;
		while (Cur)
		{
			const ESlateVisibility Vis = Cur->GetVisibility();
			if (Vis == ESlateVisibility::Collapsed || Vis == ESlateVisibility::Hidden)
			{
				return false;
			}
			Cur = Cur->GetParent();
		}
		return true;
	}

	void CollectWidgetTextsRecursive(const UUserWidget* RootWidget, TArray<TSharedPtr<FJsonValue>>& OutTexts)
	{
		if (!RootWidget || !RootWidget->WidgetTree)
		{
			return;
		}
		if (RootWidget->GetVisibility() == ESlateVisibility::Collapsed
			|| RootWidget->GetVisibility() == ESlateVisibility::Hidden)
		{
			return;
		}
		RootWidget->WidgetTree->ForEachWidget([&OutTexts](UWidget* Child)
		{
			if (!Child || !IsWidgetVisibleInTree(Child))
			{
				return;
			}
			if (const UTextBlock* Text = Cast<UTextBlock>(Child))
			{
				const FString Str = Text->GetText().ToString();
				if (!Str.IsEmpty())
				{
					OutTexts.Add(MakeShared<FJsonValueString>(Str));
				}
			}
			else if (const UUserWidget* Nested = Cast<UUserWidget>(Child))
			{
				CollectWidgetTextsRecursive(Nested, OutTexts);
			}
			else if (const UDynamicEntryBoxBase* EntryBox = Cast<UDynamicEntryBoxBase>(Child))
			{
				for (const UUserWidget* Entry : EntryBox->GetAllEntries())
				{
					CollectWidgetTextsRecursive(Entry, OutTexts);
				}
			}
		});
	}
}

bool UMordecaiTinTallyGalleryWidget::Initialize()
{
	const bool bInitializationResult = Super::Initialize();
	if (!WidgetTree || WidgetTree->RootWidget)
	{
		return bInitializationResult;
	}

	const FString Component = FixtureComponentOverride.IsEmpty()
		? GalleryValue(TEXT("TinTallyGalleryComponent="), TEXT("Plate"))
		: FixtureComponentOverride;
	const FString ThemeName = FixtureThemeOverride.IsEmpty()
		? GalleryValue(TEXT("TinTallyGalleryTheme="), TEXT("diorama"))
		: FixtureThemeOverride;
	const bool bHighContrast = ThemeName.Equals(TEXT("high-contrast"), ESearchCase::IgnoreCase);
	const EMordecaiUITheme Theme =
		bHighContrast ? EMordecaiUITheme::HighContrast : EMordecaiUITheme::Diorama;
	FMordecaiUIThemeColors Colors = bHighContrast
		? FMordecaiUIThemeColors::MakeHighContrast()
		: FMordecaiUIThemeColors::MakeDiorama();
	const TCHAR* ThemePath = bHighContrast
		? TEXT("/MordecaiCore/UI/TinTally/Themes/DA_UITheme_HighContrast.DA_UITheme_HighContrast")
		: TEXT("/MordecaiCore/UI/TinTally/Themes/DA_UITheme_Diorama.DA_UITheme_Diorama");
	if (const UMordecaiUIThemeDataAsset* ThemeAsset =
		LoadObject<UMordecaiUIThemeDataAsset>(nullptr, ThemePath))
	{
		Colors = ThemeAsset->Colors;
	}

	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(
		UCanvasPanel::StaticClass(), TEXT("GalleryCanvas"));
	WidgetTree->RootWidget = Canvas;
	UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("GalleryBackdrop"));
	// V6: Keep backdrop world-night invariant across themes on front-end screens.
	Backdrop->SetBrushColor(
		(Component.Equals(TEXT("TitleScreen"), ESearchCase::IgnoreCase)
			|| Component.Equals(TEXT("ExpeditionSelect"), ESearchCase::IgnoreCase))
			? FMordecaiUIThemeColors::MakeDiorama().WorldNight
			: Colors.WorldNight);
	if (UCanvasPanelSlot* BackdropSlot = Canvas->AddChildToCanvas(Backdrop))
	{
		BackdropSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		BackdropSlot->SetOffsets(FMargin(0.f));
	}

	UCanvasPanel* Fixture = nullptr;
	UCanvasPanel* BottomFixture = nullptr;
	const bool bIsEnemyTag = Component.Equals(TEXT("EnemyTag"), ESearchCase::IgnoreCase);
	const bool bIsDamageNumber = Component.Equals(TEXT("DamageNumber"), ESearchCase::IgnoreCase);
	const bool bIsPickupLabel = Component.Equals(TEXT("PickupLabel"), ESearchCase::IgnoreCase);
	const bool bFullScreenComponent =
		Component.Equals(TEXT("HUDLayout"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("DeathScreen"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("Dialog"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("ItemCard"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("TitleScreen"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("ExpeditionSelect"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("LoadingScreen"), ESearchCase::IgnoreCase);
	if (bFullScreenComponent)
	{
		Fixture = Canvas;
	}
	else if (bIsEnemyTag || bIsDamageNumber || bIsPickupLabel)
	{
		const float TopH = bIsEnemyTag ? 686.f : (bIsDamageNumber ? 870.f : 700.f);
		const float BotH = bIsEnemyTag ? 580.f : (bIsDamageNumber ? 716.f : 424.f);

		UBorder* TopSheet = WidgetTree->ConstructWidget<UBorder>(
			UBorder::StaticClass(), TEXT("GallerySheetTop"));
		TopSheet->SetBrushColor(Colors.Plate);
		TopSheet->SetPadding(FMargin(0.f));
		TopSheet->SetClipping(EWidgetClipping::ClipToBounds);
		if (UCanvasPanelSlot* TopSlot = Canvas->AddChildToCanvas(TopSheet))
		{
			TopSlot->SetPosition(FVector2D(0.f, 0.f));
			TopSlot->SetSize(FVector2D(960.f, TopH));
		}
		Fixture = WidgetTree->ConstructWidget<UCanvasPanel>(
			UCanvasPanel::StaticClass(), TEXT("GalleryFixtureTop"));
		TopSheet->SetContent(Fixture);

		UBorder* BotSheet = WidgetTree->ConstructWidget<UBorder>(
			UBorder::StaticClass(), TEXT("GallerySheetBottom"));
		BotSheet->SetBrushColor(Colors.Plate);
		BotSheet->SetPadding(FMargin(0.f));
		BotSheet->SetClipping(EWidgetClipping::ClipToBounds);
		if (UCanvasPanelSlot* BotSlot = Canvas->AddChildToCanvas(BotSheet))
		{
			BotSlot->SetPosition(FVector2D(960.f, 0.f));
			BotSlot->SetSize(FVector2D(960.f, BotH));
		}
		BottomFixture = WidgetTree->ConstructWidget<UCanvasPanel>(
			UCanvasPanel::StaticClass(), TEXT("GalleryFixtureBottom"));
		BotSheet->SetContent(BottomFixture);
	}
	else
	{
		UBorder* Sheet = WidgetTree->ConstructWidget<UBorder>(
			UBorder::StaticClass(), TEXT("GallerySheet"));
		Sheet->SetBrushColor(Colors.Plate);
		Sheet->SetPadding(FMargin(0.f));
		if (UCanvasPanelSlot* SheetSlot = Canvas->AddChildToCanvas(Sheet))
		{
			SheetSlot->SetPosition(FVector2D(480.f, 120.f));
			SheetSlot->SetSize(FVector2D(960.f, 720.f));
		}
		Fixture = WidgetTree->ConstructWidget<UCanvasPanel>(
			UCanvasPanel::StaticClass(), TEXT("GalleryFixture"));
		FWidgetTransform FixtureTransform;
		FixtureTransform.Translation = FVector2D(0.f, 1.f);
		Fixture->SetRenderTransform(FixtureTransform);
		Sheet->SetContent(Fixture);
	}

	if (Component.Equals(TEXT("HUDLayout"), ESearchCase::IgnoreCase))
	{
		BuildHUDLayoutFixture(this, WidgetTree, Fixture, Colors, Theme);
	}
	else if (Component.Equals(TEXT("GaugePlate"), ESearchCase::IgnoreCase))
	{
		BuildGaugePlateFixture(this, WidgetTree, Fixture, Colors, Theme);
	}
	else if (Component.Equals(TEXT("Bar"), ESearchCase::IgnoreCase))
	{
		BuildBarFixture(this, WidgetTree, Fixture, Colors, Theme);
	}
	else if (Component.Equals(TEXT("SpellSlot"), ESearchCase::IgnoreCase))
	{
		BuildSpellSlotFixture(this, WidgetTree, Fixture, Colors, Theme);
	}
	else if (Component.Equals(TEXT("InteractPrompt"), ESearchCase::IgnoreCase))
	{
		const FString State = GalleryValue(TEXT("TinTallyGalleryState="), TEXT("sheet"));
		BuildInteractPromptFixture(
			this, WidgetTree, Fixture, Colors, Theme, ParseGalleryDeviceFamily(State));
	}
	else if (Component.Equals(TEXT("LoadoutPlate"), ESearchCase::IgnoreCase))
	{
		BuildLoadoutPlateFixture(this, WidgetTree, Fixture, Colors, Theme);
	}
	else if (Component.Equals(TEXT("StatusChip"), ESearchCase::IgnoreCase))
	{
		BuildStatusChipFixture(this, WidgetTree, Fixture, Colors, Theme);
	}
	else if (Component.Equals(TEXT("CombatCallout"), ESearchCase::IgnoreCase))
	{
		BuildCombatCalloutFixture(this, WidgetTree, Fixture, Colors, Theme);
	}
	else if (bIsEnemyTag)
	{
		BuildEnemyTagFixture(this, WidgetTree, Fixture, BottomFixture, Colors, Theme);
	}
	else if (bIsDamageNumber)
	{
		BuildDamageNumberFixture(this, WidgetTree, Fixture, BottomFixture, Colors, Theme);
	}
	else if (bIsPickupLabel)
	{
		BuildPickupLabelFixture(this, WidgetTree, Fixture, BottomFixture, Colors, Theme);
	}
	else if (Component.Equals(TEXT("DeathScreen"), ESearchCase::IgnoreCase))
	{
		BuildDeathScreenFixture(this, WidgetTree, Fixture, Colors, Theme);
	}
	else if (Component.Equals(TEXT("Dialog"), ESearchCase::IgnoreCase))
	{
		BuildDialogFixture(this, WidgetTree, Fixture, Colors, Theme);
	}
	else if (Component.Equals(TEXT("ItemCard"), ESearchCase::IgnoreCase))
	{
		BuildItemCardFixture(this, WidgetTree, Fixture, Colors, Theme);
	}
	else if (Component.Equals(TEXT("SpellCard"), ESearchCase::IgnoreCase))
	{
		BuildSpellCardFixture(this, WidgetTree, Fixture, Colors, Theme);
	}
	else if (Component.Equals(TEXT("StatusTooltip"), ESearchCase::IgnoreCase))
	{
		BuildStatusTooltipFixture(this, WidgetTree, Fixture, Colors, Theme);
	}
	else if (Component.Equals(TEXT("Tag"), ESearchCase::IgnoreCase))
	{
		BuildTagFixture(WidgetTree, Fixture, Colors, Theme);
	}
	else if (Component.Equals(TEXT("Keycap"), ESearchCase::IgnoreCase))
	{
		const FString State = GalleryValue(TEXT("TinTallyGalleryState="), TEXT("sheet"));
		if (State.Equals(TEXT("sheet"), ESearchCase::IgnoreCase))
		{
			BuildKeycapFixture(WidgetTree, Fixture, Colors, Theme);
		}
		else
		{
			BuildKeycapDeviceFixture(
				this, WidgetTree, Fixture, Colors, Theme, ParseGalleryDeviceFamily(State));
		}
	}
	else if (Component.Equals(TEXT("Tally"), ESearchCase::IgnoreCase))
	{
		BuildTallyFixture(WidgetTree, Fixture, Colors, Theme);
	}
	else if (Component.Equals(TEXT("Glyphs"), ESearchCase::IgnoreCase))
	{
		BuildGlyphFixture(WidgetTree, Fixture, Colors);
	}
	else if (Component.Equals(TEXT("TitleScreen"), ESearchCase::IgnoreCase))
	{
		BuildTitleScreenFixture(this, WidgetTree, Fixture, Colors, Theme);
	}
	else if (Component.Equals(TEXT("ExpeditionSelect"), ESearchCase::IgnoreCase))
	{
		BuildExpeditionSelectFixture(this, WidgetTree, Fixture, Colors, Theme);
	}
	else if (Component.Equals(TEXT("LoadingScreen"), ESearchCase::IgnoreCase))
	{
		BuildLoadingScreenFixture(this, WidgetTree, Fixture, Colors, Theme);
	}
	else if (Component.Equals(TEXT("FrontEndBackdrop"), ESearchCase::IgnoreCase))
	{
		BuildFrontEndBackdropFixture(this, WidgetTree, Fixture, Colors, Theme);
	}
	else if (Component.Equals(TEXT("DevCards"), ESearchCase::IgnoreCase))
	{
		BuildDevCardsFixture(this, WidgetTree, Fixture, Colors, Theme);
	}
	else if (Component.Equals(TEXT("BoundActionBar"), ESearchCase::IgnoreCase))
	{
		BuildBoundActionBarFixture(this, WidgetTree, Fixture, Colors, Theme);
	}
	else
	{
		BuildPlateFixture(WidgetTree, Fixture, Colors, Theme);
	}
	return bInitializationResult;
}

void UMordecaiTinTallyGalleryWidget::SetFixtureSelectionForTest(
	const FString& InComponent,
	const FString& InTheme)
{
	FixtureComponentOverride = InComponent;
	FixtureThemeOverride = InTheme;
}

UAbilitySystemComponent* UMordecaiTinTallyGalleryWidget::CreateFixtureASC(
	float Health,
	float Stamina,
	float Posture,
	float SpellPoints,
	float MaxSpellPoints)
{
	UAbilitySystemComponent* ASC = NewObject<UAbilitySystemComponent>(this);
	UMordecaiAttributeSet* Attributes = NewObject<UMordecaiAttributeSet>(ASC);
	Attributes->InitMaxHealth(1.f);
	Attributes->InitHealth(Health);
	Attributes->InitMaxStamina(1.f);
	Attributes->InitStamina(Stamina);
	Attributes->InitMaxPosture(1.f);
	Attributes->InitPosture(Posture);
	Attributes->InitMaxSpellPoints(MaxSpellPoints);
	Attributes->InitSpellPoints(SpellPoints);
	ASC->AddAttributeSetSubobject(Attributes);
	FixtureASCs.Add(ASC);
	return ASC;
}

bool UMordecaiTinTallyGallerySubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
#if UE_BUILD_SHIPPING
	return false;
#else
	return Super::ShouldCreateSubsystem(Outer);
#endif
}

bool UMordecaiTinTallyGallerySubsystem::IsValidSelection(
	const FString& Component,
	const FString& Theme,
	const FString& State)
{
	const bool bKnownComponent =
		Component.Equals(TEXT("Plate"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("Tag"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("Keycap"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("Tally"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("Glyphs"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("HUDLayout"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("GaugePlate"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("Bar"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("SpellSlot"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("InteractPrompt"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("LoadoutPlate"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("StatusChip"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("CombatCallout"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("EnemyTag"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("DamageNumber"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("PickupLabel"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("DeathScreen"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("Dialog"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("ItemCard"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("SpellCard"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("StatusTooltip"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("TitleScreen"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("ExpeditionSelect"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("LoadingScreen"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("FrontEndBackdrop"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("DevCards"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("BoundActionBar"), ESearchCase::IgnoreCase);
	const bool bKnownTheme =
		Theme.Equals(TEXT("diorama"), ESearchCase::IgnoreCase)
		|| Theme.Equals(TEXT("high-contrast"), ESearchCase::IgnoreCase);
	const bool bDeviceFamilyState =
		(Component.Equals(TEXT("Keycap"), ESearchCase::IgnoreCase)
			|| Component.Equals(TEXT("InteractPrompt"), ESearchCase::IgnoreCase))
		&& (State.Equals(TEXT("kbm"), ESearchCase::IgnoreCase)
			|| State.Equals(TEXT("xbox"), ESearchCase::IgnoreCase)
			|| State.Equals(TEXT("playstation"), ESearchCase::IgnoreCase));
	return bKnownComponent
		&& bKnownTheme
		&& (State.Equals(TEXT("sheet"), ESearchCase::IgnoreCase) || bDeviceFamilyState);
}

void UMordecaiTinTallyGallerySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("TinTallyGallery")))
	{
		const FString Component =
			GalleryValue(TEXT("TinTallyGalleryComponent="), TEXT("Plate"));
		const FString Theme =
			GalleryValue(TEXT("TinTallyGalleryTheme="), TEXT("diorama"));
		const FString State =
			GalleryValue(TEXT("TinTallyGalleryState="), TEXT("sheet"));
		if (!IsValidSelection(Component, Theme, State))
		{
			UE_LOG(LogTemp, Error,
				TEXT("Tin Tally gallery rejected unknown selection Component='%s' Theme='%s' State='%s'"),
				*Component, *Theme, *State);
			return;
		}
		OutputPath = GalleryValue(
			TEXT("TinTallyGalleryOutput="),
			*(FPaths::ProjectSavedDir() / TEXT("TinTallyGallery/full.png")));
		WorldInitializedHandle = FWorldDelegates::OnPostWorldInitialization.AddUObject(
			this, &ThisClass::OnWorldInitialized);
	}
#endif
}

void UMordecaiTinTallyGallerySubsystem::Deinitialize()
{
	if (WorldInitializedHandle.IsValid())
	{
		FWorldDelegates::OnPostWorldInitialization.Remove(WorldInitializedHandle);
		WorldInitializedHandle.Reset();
	}
	if (GalleryWidget)
	{
		GalleryWidget->RemoveFromParent();
		GalleryWidget = nullptr;
	}
	Super::Deinitialize();
}

void UMordecaiTinTallyGallerySubsystem::OnWorldInitialized(
	UWorld* World, const UWorld::InitializationValues InitializationValues)
{
	(void)InitializationValues;
	if (!World || !World->IsGameWorld() || GalleryWorld.IsValid())
	{
		return;
	}
	GalleryWorld = World;
	World->GetTimerManager().SetTimer(ShowTimer, this, &ThisClass::ShowGallery, 1.5f, false);
}

void UMordecaiTinTallyGallerySubsystem::ShowGallery()
{
	UWorld* World = GalleryWorld.Get();
	APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
	if (!Controller)
	{
		return;
	}
	if (UMordecaiUIThemeSubsystem* ThemeSubsystem =
		UMordecaiUIThemeSubsystem::ResolveForWorld(World))
	{
		const FString ThemeName =
			GalleryValue(TEXT("TinTallyGalleryTheme="), TEXT("diorama"));
		ThemeSubsystem->SetActiveTheme(
			ThemeName.Equals(TEXT("high-contrast"), ESearchCase::IgnoreCase)
				? EMordecaiUITheme::HighContrast
				: EMordecaiUITheme::Diorama);
	}
	GalleryWidget = CreateWidget<UMordecaiTinTallyGalleryWidget>(Controller);
	if (GalleryWidget)
	{
		GalleryWidget->AddToViewport(10000);
		World->GetTimerManager().SetTimer(CaptureTimer, this, &ThisClass::CaptureGallery, 1.f, false);
	}
}

void UMordecaiTinTallyGallerySubsystem::CaptureGallery()
{
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(OutputPath), true);
	// The gallery itself is Slate/UMG. Omitting UI would capture only the map
	// behind it and could produce a plausible, non-black false positive.
	FScreenshotRequest::RequestScreenshot(OutputPath, true, false);

	TSharedRef<FJsonObject> Metadata = MakeShared<FJsonObject>();
	Metadata->SetNumberField(TEXT("schema"), 1);
	const FString Component =
		GalleryValue(TEXT("TinTallyGalleryComponent="), TEXT("Plate"));
	Metadata->SetStringField(TEXT("component"), Component);
	FString ResolvedTheme = TEXT("unknown");
	if (UMordecaiUIThemeSubsystem* ThemeSubsystem =
		UMordecaiUIThemeSubsystem::ResolveForWorld(GalleryWorld.Get()))
	{
		ResolvedTheme = ThemeSubsystem->GetActiveTheme() == EMordecaiUITheme::HighContrast
			? TEXT("high-contrast")
			: TEXT("diorama");
	}
	Metadata->SetStringField(TEXT("theme"), ResolvedTheme);
	Metadata->SetStringField(TEXT("state"),
		GalleryValue(TEXT("TinTallyGalleryState="), TEXT("sheet")));
	Metadata->SetStringField(TEXT("commit"),
		GalleryValue(TEXT("TinTallyGalleryCommit="), TEXT("unknown")));
	Metadata->SetStringField(TEXT("package_built_at"),
		GalleryValue(TEXT("TinTallyGalleryBuiltAt="), TEXT("unknown")));
	FString BuildStamp = FApp::GetBuildVersion();
	if (BuildStamp.IsEmpty())
	{
		BuildStamp = FEngineVersion::Current().ToString();
	}
	Metadata->SetStringField(TEXT("build_stamp"), BuildStamp);
	FIntPoint ViewportSize = FIntPoint::ZeroValue;
	if (GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport)
	{
		ViewportSize = GEngine->GameViewport->Viewport->GetSizeXY();
	}
	Metadata->SetArrayField(TEXT("resolution"), {
		MakeShared<FJsonValueNumber>(ViewportSize.X),
		MakeShared<FJsonValueNumber>(ViewportSize.Y) });
	if (Component.Equals(TEXT("HUDLayout"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("DeathScreen"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("Dialog"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("ItemCard"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("TitleScreen"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("ExpeditionSelect"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("LoadingScreen"), ESearchCase::IgnoreCase))
	{
		Metadata->SetArrayField(TEXT("crop_rect"), {
			MakeShared<FJsonValueNumber>(0), MakeShared<FJsonValueNumber>(0),
			MakeShared<FJsonValueNumber>(1920), MakeShared<FJsonValueNumber>(1080) });
	}
	else if (Component.Equals(TEXT("EnemyTag"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("DamageNumber"), ESearchCase::IgnoreCase)
		|| Component.Equals(TEXT("PickupLabel"), ESearchCase::IgnoreCase))
	{
		const int32 TopH = Component.Equals(TEXT("EnemyTag"), ESearchCase::IgnoreCase) ? 686
			: (Component.Equals(TEXT("DamageNumber"), ESearchCase::IgnoreCase) ? 870 : 700);
		const int32 BotH = Component.Equals(TEXT("EnemyTag"), ESearchCase::IgnoreCase) ? 580
			: (Component.Equals(TEXT("DamageNumber"), ESearchCase::IgnoreCase) ? 716 : 424);
		Metadata->SetArrayField(TEXT("crop_rect"), {
			MakeShared<FJsonValueNumber>(0), MakeShared<FJsonValueNumber>(0),
			MakeShared<FJsonValueNumber>(1920), MakeShared<FJsonValueNumber>(FMath::Max(TopH, BotH)) });
		TArray<TSharedPtr<FJsonValue>> TopRect = {
			MakeShared<FJsonValueNumber>(0), MakeShared<FJsonValueNumber>(0),
			MakeShared<FJsonValueNumber>(960), MakeShared<FJsonValueNumber>(TopH) };
		TArray<TSharedPtr<FJsonValue>> BotRect = {
			MakeShared<FJsonValueNumber>(960), MakeShared<FJsonValueNumber>(0),
			MakeShared<FJsonValueNumber>(960), MakeShared<FJsonValueNumber>(BotH) };
		Metadata->SetArrayField(TEXT("stitch_rects"), {
			MakeShared<FJsonValueArray>(TopRect),
			MakeShared<FJsonValueArray>(BotRect) });
	}
	else
	{
		Metadata->SetArrayField(TEXT("crop_rect"), {
			MakeShared<FJsonValueNumber>(480), MakeShared<FJsonValueNumber>(120),
			MakeShared<FJsonValueNumber>(960), MakeShared<FJsonValueNumber>(720) });
	}
	if (GalleryWidget && GalleryWidget->WidgetTree)
	{
		auto MakeRectArray = [](const UWidget* W) -> TArray<TSharedPtr<FJsonValue>>
		{
			const FGeometry& G = W->GetCachedGeometry();
			const FVector2D P(G.GetAbsolutePosition());
			const FVector2D S(G.GetAbsoluteSize());
			return {
				MakeShared<FJsonValueNumber>(P.X),
				MakeShared<FJsonValueNumber>(P.Y),
				MakeShared<FJsonValueNumber>(S.X),
				MakeShared<FJsonValueNumber>(S.Y),
			};
		};
		const TSharedRef<FJsonObject> GalleryGeom = MakeShared<FJsonObject>();
		if (Component.Equals(TEXT("Dialog"), ESearchCase::IgnoreCase))
		{
			if (const UMordecaiConfirmationDialog* Confirm =
				GalleryWidget->WidgetTree->FindWidget<UMordecaiConfirmationDialog>(TEXT("GalleryRealConfirmDialog")))
			{
				const UWidget* Plate = Confirm->GetDialogPlateWidget();
				const UWidget* Hint = Confirm->GetHintBarWidget();
				if (Plate && Hint)
				{
					GalleryGeom->SetArrayField(TEXT("confirm_plate_rect"), MakeRectArray(Plate));
					GalleryGeom->SetArrayField(TEXT("confirm_hint_bar_rect"), MakeRectArray(Hint));
					const FGeometry& PG = Plate->GetCachedGeometry();
					const FGeometry& HG = Hint->GetCachedGeometry();
					const FVector2D PP(PG.GetAbsolutePosition()), PS(PG.GetAbsoluteSize());
					const FVector2D HP(HG.GetAbsolutePosition()), HS(HG.GetAbsoluteSize());
					const bool bInside = PS.X > 0.f && PS.Y > 0.f && HS.X > 0.f && HS.Y > 0.f
						&& HP.X >= PP.X - 1.5f && HP.Y >= PP.Y - 1.5f
						&& HP.X + HS.X <= PP.X + PS.X + 1.5f
						&& HP.Y + HS.Y <= PP.Y + PS.Y + 1.5f;
					GalleryGeom->SetBoolField(TEXT("hint_bar_inside_plate"), bInside);
				}
			}
			Metadata->SetObjectField(TEXT("gallery_geometry"), GalleryGeom);
		}
		else if (Component.Equals(TEXT("ItemCard"), ESearchCase::IgnoreCase))
		{
			const TCHAR* const CardNames[] = {
				TEXT("GalleryRealItemCard_Rare"),
				TEXT("GalleryRealItemCard_Unid"),
				TEXT("GalleryRealItemCard_Gold"),
			};
			const TSharedRef<FJsonObject> CardsJson = MakeShared<FJsonObject>();
			for (const TCHAR* CardName : CardNames)
			{
				if (const UMordecaiItemCardWidget* Card =
					GalleryWidget->WidgetTree->FindWidget<UMordecaiItemCardWidget>(CardName))
				{
					const UWidget* Container = Card->GetCardContainerWidget();
					const FGeometry CG = Container ? Container->GetCachedGeometry() : FGeometry();
					const FVector2D CP(CG.GetAbsolutePosition()), CS(CG.GetAbsoluteSize());
					const UTextBlock* BottomText = nullptr;
					float MaxBottom = -FLT_MAX;
					bool bAllInside = CS.X > 0.f && CS.Y > 0.f;
					if (Card->WidgetTree)
					{
						Card->WidgetTree->ForEachWidget([&](UWidget* Child)
						{
							if (const UTextBlock* T = Cast<UTextBlock>(Child))
							{
								if (!T->GetText().IsEmpty() && T->IsVisible())
								{
									const FGeometry& TG = T->GetCachedGeometry();
									const FVector2D TP(TG.GetAbsolutePosition()), TS(TG.GetAbsoluteSize());
									if (TS.X > 0.f && TS.Y > 0.f)
									{
										if (TP.Y + TS.Y >= MaxBottom)
										{
											MaxBottom = TP.Y + TS.Y;
											BottomText = T;
										}
										if (TP.X < CP.X - 1.5f || TP.Y < CP.Y - 1.5f
											|| TP.X + TS.X > CP.X + CS.X + 1.5f
											|| TP.Y + TS.Y > CP.Y + CS.Y + 1.5f)
										{
											bAllInside = false;
										}
									}
								}
							}
						});
					}
					const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
					if (Container)
					{
						Entry->SetArrayField(TEXT("card_rect"), MakeRectArray(Container));
					}
					if (BottomText)
					{
						Entry->SetStringField(TEXT("last_text"), BottomText->GetText().ToString());
						Entry->SetArrayField(TEXT("last_text_rect"), MakeRectArray(BottomText));
					}
					Entry->SetBoolField(TEXT("all_texts_inside_card"), bAllInside);
					CardsJson->SetObjectField(CardName, Entry);
				}
			}
			GalleryGeom->SetObjectField(TEXT("cards"), CardsJson);
			Metadata->SetObjectField(TEXT("gallery_geometry"), GalleryGeom);
		}
		else if (Component.Equals(TEXT("TitleScreen"), ESearchCase::IgnoreCase))
		{
			if (const UMordecaiTitleScreenWidget* Title =
				GalleryWidget->WidgetTree->FindWidget<UMordecaiTitleScreenWidget>(TEXT("GalleryRealTitleScreen")))
			{
				auto SetIf = [&](const TCHAR* Key, const UWidget* W)
				{
					if (W) { GalleryGeom->SetArrayField(Key, MakeRectArray(W)); }
				};
				auto MakeKeycapEntry = [&](const TCHAR* Name, const TCHAR* Group, const UMordecaiKeycapWidget* Cap) -> TSharedPtr<FJsonValueObject>
				{
					if (!Cap) { return nullptr; }
					TSharedRef<FJsonObject> Obj = MakeShared<FJsonObject>();
					Obj->SetStringField(TEXT("name"), Name);
					Obj->SetStringField(TEXT("group"), Group);
					Obj->SetStringField(TEXT("text"), Cap->GetDisplayText().ToString());
					Obj->SetArrayField(TEXT("keycap_rect"), MakeRectArray(Cap));
					{
						const FGeometry& CapG = Cap->GetCachedGeometry();
						const FVector2D LocalScaled = FVector2D(CapG.GetLocalSize()) * CapG.GetAccumulatedLayoutTransform().GetScale();
						Obj->SetArrayField(TEXT("local_size"), {
							MakeShared<FJsonValueNumber>(LocalScaled.X),
							MakeShared<FJsonValueNumber>(LocalScaled.Y)
						});
					}
					if (const UTextBlock* Lbl = Cap->GetKeycapLabelWidget())
					{
						Obj->SetArrayField(TEXT("label_rect"), MakeRectArray(Lbl));
						const FVector2D Des = Lbl->GetDesiredSize();
						Obj->SetArrayField(TEXT("desired_label_size"), {
							MakeShared<FJsonValueNumber>(Des.X),
							MakeShared<FJsonValueNumber>(Des.Y)
						});
					}
					return MakeShared<FJsonValueObject>(Obj);
				};
				SetIf(TEXT("root_rect"), Title);
				SetIf(TEXT("wordmark_plate_rect"), Title->GetWordmarkPlateWidget());
				SetIf(TEXT("title_text_rect"), Title->GetTitleTextWidget());
				SetIf(TEXT("tagline_text_rect"), Title->GetTaglineTextWidget());
				SetIf(TEXT("rail_rect"), Title->GetRailImageWidget());
				SetIf(TEXT("cord_rect"), Title->GetCordImageWidget());
				SetIf(TEXT("cord_knot_rect"), Title->GetCordKnotImageWidget());
				SetIf(TEXT("play_button_rect"), Title->GetPlayButton());
				SetIf(TEXT("options_button_rect"), Title->GetOptionsButton());
				SetIf(TEXT("credits_button_rect"), Title->GetCreditsButton());
				SetIf(TEXT("quit_button_rect"), Title->GetQuitButton());
				SetIf(TEXT("action_bar_rect"), Title->GetActionBarWidget());
				GalleryGeom->SetBoolField(TEXT("version_stamp_visible"), Title->IsVersionStampVisible());
				TArray<TSharedPtr<FJsonValue>> KeycapEntries;
				if (auto E = MakeKeycapEntry(TEXT("TitleHintUp"), TEXT("hint_bar"), Title->GetHintMoveUpKeyWidget())) { KeycapEntries.Add(E); }
				if (auto E = MakeKeycapEntry(TEXT("TitleHintDown"), TEXT("hint_bar"), Title->GetHintMoveDownKeyWidget())) { KeycapEntries.Add(E); }
				if (auto E = MakeKeycapEntry(TEXT("TitleHintSelect"), TEXT("hint_bar"), Title->GetHintSelectKeyWidget())) { KeycapEntries.Add(E); }
				if (const UMordecaiMenuTagButton* PlayBtn = Title->GetPlayButton())
				{
					if (auto E = MakeKeycapEntry(TEXT("TitlePlayConfirm"), TEXT("tag"), PlayBtn->GetConfirmKeyWidget())) { KeycapEntries.Add(E); }
				}
				GalleryGeom->SetArrayField(TEXT("hint_keycaps"), KeycapEntries);
				TArray<TSharedPtr<FJsonValue>> DumpTexts;
				CollectWidgetTextsRecursive(Title, DumpTexts);
				GalleryGeom->SetArrayField(TEXT("texts"), DumpTexts);
			}
			Metadata->SetObjectField(TEXT("gallery_geometry"), GalleryGeom);
		}
		else if (Component.Equals(TEXT("ExpeditionSelect"), ESearchCase::IgnoreCase))
		{
			if (const UMordecaiExpeditionSelectScreen* Screen =
				GalleryWidget->WidgetTree->FindWidget<UMordecaiExpeditionSelectScreen>(TEXT("GalleryRealExpeditionSelect")))
			{
				auto SetIf = [&](const TCHAR* Key, const UWidget* W)
				{
					if (W) { GalleryGeom->SetArrayField(Key, MakeRectArray(W)); }
				};
				auto MakeKeycapEntry = [&](const TCHAR* Name, const TCHAR* Group, const UMordecaiKeycapWidget* Cap) -> TSharedPtr<FJsonValueObject>
				{
					if (!Cap) { return nullptr; }
					TSharedRef<FJsonObject> Obj = MakeShared<FJsonObject>();
					Obj->SetStringField(TEXT("name"), Name);
					Obj->SetStringField(TEXT("group"), Group);
					Obj->SetStringField(TEXT("text"), Cap->GetDisplayText().ToString());
					Obj->SetArrayField(TEXT("keycap_rect"), MakeRectArray(Cap));
					{
						const FGeometry& CapG = Cap->GetCachedGeometry();
						const FVector2D LocalScaled = FVector2D(CapG.GetLocalSize()) * CapG.GetAccumulatedLayoutTransform().GetScale();
						Obj->SetArrayField(TEXT("local_size"), {
							MakeShared<FJsonValueNumber>(LocalScaled.X),
							MakeShared<FJsonValueNumber>(LocalScaled.Y)
						});
					}
					if (const UTextBlock* Lbl = Cap->GetKeycapLabelWidget())
					{
						Obj->SetArrayField(TEXT("label_rect"), MakeRectArray(Lbl));
						const FVector2D Des = Lbl->GetDesiredSize();
						Obj->SetArrayField(TEXT("desired_label_size"), {
							MakeShared<FJsonValueNumber>(Des.X),
							MakeShared<FJsonValueNumber>(Des.Y)
						});
					}
					return MakeShared<FJsonValueObject>(Obj);
				};
				SetIf(TEXT("root_rect"), Screen);
				SetIf(TEXT("header_tag_rect"), Screen->GetHeaderTagWidget());
				SetIf(TEXT("rail_rect"), Screen->GetRailWidget());
				SetIf(TEXT("locked_slot_rect"), Screen->GetLockedSlotWidget());
				SetIf(TEXT("action_bar_rect"), Screen->GetActionBarWidget());
				GalleryGeom->SetBoolField(TEXT("empty_state_visible"), Screen->IsEmptyStateVisible());
				GalleryGeom->SetBoolField(TEXT("dev_column_visible"), Screen->IsDevColumnVisible());
				const UMordecaiExpeditionCard* Focused = Screen->GetFocusedCard();
				GalleryGeom->SetBoolField(TEXT("default_card_focused"), Focused != nullptr && Focused->HasVisualFocus());
				if (Focused && Focused->GetStartHintWidget())
				{
					SetIf(TEXT("focused_start_hint_rect"), Focused->GetStartHintWidget());
				}
				TArray<TSharedPtr<FJsonValue>> KeycapEntries;
				if (auto E = MakeKeycapEntry(TEXT("ExpeditionHintLeft"), TEXT("hint_bar"), Screen->GetHintMoveLeftKeyWidget())) { KeycapEntries.Add(E); }
				if (auto E = MakeKeycapEntry(TEXT("ExpeditionHintRight"), TEXT("hint_bar"), Screen->GetHintMoveRightKeyWidget())) { KeycapEntries.Add(E); }
				if (auto E = MakeKeycapEntry(TEXT("ExpeditionHintStart"), TEXT("hint_bar"), Screen->GetHintStartKeyWidget())) { KeycapEntries.Add(E); }
				if (auto E = MakeKeycapEntry(TEXT("ExpeditionHintBack"), TEXT("hint_bar"), Screen->GetHintBackKeyWidget())) { KeycapEntries.Add(E); }
				if (Focused)
				{
					if (auto E = MakeKeycapEntry(TEXT("ExpeditionCardStart"), TEXT("card"), Focused->GetStartHintKeyWidget())) { KeycapEntries.Add(E); }
				}
				GalleryGeom->SetArrayField(TEXT("hint_keycaps"), KeycapEntries);
				TArray<TSharedPtr<FJsonValue>> PrimaryRects;
				for (const UMordecaiExpeditionCard* Card : Screen->GetExpeditionCards())
				{
					if (Card) { PrimaryRects.Add(MakeShared<FJsonValueArray>(MakeRectArray(Card))); }
				}
				GalleryGeom->SetArrayField(TEXT("primary_card_rects"), PrimaryRects);
				TArray<TSharedPtr<FJsonValue>> DevRects;
				for (const UMordecaiExpeditionCard* Card : Screen->GetDevCards())
				{
					if (Card) { DevRects.Add(MakeShared<FJsonValueArray>(MakeRectArray(Card))); }
				}
				GalleryGeom->SetArrayField(TEXT("dev_card_rects"), DevRects);
				TArray<TSharedPtr<FJsonValue>> DumpTexts;
				CollectWidgetTextsRecursive(Screen, DumpTexts);
				GalleryGeom->SetArrayField(TEXT("texts"), DumpTexts);
			}
			Metadata->SetObjectField(TEXT("gallery_geometry"), GalleryGeom);
		}
		else if (Component.Equals(TEXT("LoadingScreen"), ESearchCase::IgnoreCase))
		{
			if (const UMordecaiLoadingScreenWidget* Loading =
				GalleryWidget->WidgetTree->FindWidget<UMordecaiLoadingScreenWidget>(TEXT("GalleryRealLoadingScreen")))
			{
				auto SetIf = [&](const TCHAR* Key, const UWidget* W)
				{
					if (W) { GalleryGeom->SetArrayField(Key, MakeRectArray(W)); }
				};
				SetIf(TEXT("root_rect"), Loading);
				SetIf(TEXT("background_rect"), Loading->GetBackgroundWidget());
				SetIf(TEXT("title_text_rect"), Loading->GetTitleTextWidget());
				SetIf(TEXT("tally_throbber_rect"), Loading->GetTallyThrobberWidget());
				SetIf(TEXT("status_text_rect"), Loading->GetStatusTextWidget());
				SetIf(TEXT("tip_border_rect"), Loading->GetTipBorderWidget());
				SetIf(TEXT("tip_label_rect"), Loading->GetTipLabelWidget());
				SetIf(TEXT("tip_key_rect"), Loading->GetTipKeyWidget());
				SetIf(TEXT("tip_text_rect"), Loading->GetTipTextWidget());
				GalleryGeom->SetNumberField(TEXT("throbber_frame"), Loading->GetThrobberFrameIndex());
				GalleryGeom->SetBoolField(TEXT("tip_visible"), Loading->IsTipStripVisible());
				TArray<TSharedPtr<FJsonValue>> KeycapEntries;
				if (const UMordecaiKeycapWidget* TipCap = Loading->GetTipKeyWidget())
				{
					TSharedRef<FJsonObject> Obj = MakeShared<FJsonObject>();
					Obj->SetStringField(TEXT("name"), TEXT("LoadingTipKey"));
					Obj->SetStringField(TEXT("group"), TEXT("tip"));
					Obj->SetStringField(TEXT("text"), TipCap->GetDisplayText().ToString());
					Obj->SetArrayField(TEXT("keycap_rect"), MakeRectArray(TipCap));
					{
						const FGeometry& CapG = TipCap->GetCachedGeometry();
						const FVector2D LocalScaled = FVector2D(CapG.GetLocalSize()) * CapG.GetAccumulatedLayoutTransform().GetScale();
						Obj->SetArrayField(TEXT("local_size"), {
							MakeShared<FJsonValueNumber>(LocalScaled.X),
							MakeShared<FJsonValueNumber>(LocalScaled.Y)
						});
					}
					if (const UTextBlock* Lbl = TipCap->GetKeycapLabelWidget())
					{
						Obj->SetArrayField(TEXT("label_rect"), MakeRectArray(Lbl));
						const FVector2D Des = Lbl->GetDesiredSize();
						Obj->SetArrayField(TEXT("desired_label_size"), {
							MakeShared<FJsonValueNumber>(Des.X),
							MakeShared<FJsonValueNumber>(Des.Y)
						});
					}
					KeycapEntries.Add(MakeShared<FJsonValueObject>(Obj));
				}
				GalleryGeom->SetArrayField(TEXT("hint_keycaps"), KeycapEntries);
				TArray<TSharedPtr<FJsonValue>> DumpTexts;
				CollectWidgetTextsRecursive(Loading, DumpTexts);
				GalleryGeom->SetArrayField(TEXT("texts"), DumpTexts);
			}
			Metadata->SetObjectField(TEXT("gallery_geometry"), GalleryGeom);
		}
	}

	FString Json;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Json);
	FJsonSerializer::Serialize(Metadata, Writer);
	FFileHelper::SaveStringToFile(Json, *(FPaths::ChangeExtension(OutputPath, TEXT("json"))));
}
