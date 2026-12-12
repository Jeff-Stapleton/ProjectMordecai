// Project Mordecai — Front-End Backdrop Camera Rig (US-118 / P1)

#include "Mordecai/UI/MordecaiFrontEndBackdropCamera.h"

#include "Camera/CameraComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiFrontEndBackdropCamera)

DEFINE_LOG_CATEGORY_STATIC(LogMordecaiFrontEndBackdrop, Log, All);

namespace
{
	bool IsIslandGeometryActor(const AActor* Actor)
	{
		if (!IsValid(Actor) || Actor->IsA<ACameraActor>())
		{
			return false;
		}
		if (Actor->Tags.Contains(AMordecaiFrontEndBackdropCamera::IslandActorTag)
			|| Actor->Tags.Contains(AMordecaiFrontEndBackdropCamera::RelicActorTag))
		{
			return true;
		}
		const FString Name = Actor->GetName();
		if (Name.StartsWith(TEXT("FE_Diorama_"))
			&& !Name.Contains(TEXT("DisplayCase"))
			&& !Name.Contains(TEXT("Light"))
			&& !Name.Contains(TEXT("PostProcess"))
			&& !Name.Contains(TEXT("BackdropCamera")))
		{
			return true;
		}
		return false;
	}

	bool IsRelicActor(const AActor* Actor)
	{
		if (!IsValid(Actor))
		{
			return false;
		}
		if (Actor->Tags.Contains(AMordecaiFrontEndBackdropCamera::RelicActorTag))
		{
			return true;
		}
		const FString Name = Actor->GetName();
		return Name.Contains(TEXT("CountingMachine")) || Name.Contains(TEXT("Relic"));
	}

	FString GetStableDioramaActorName(const AActor* Actor)
	{
		if (!IsValid(Actor))
		{
			return FString();
		}
		for (const FName& Tag : Actor->Tags)
		{
			const FString TagStr = Tag.ToString();
			if (TagStr.StartsWith(TEXT("FE_Diorama_")))
			{
				return TagStr;
			}
		}
		return Actor->GetName();
	}
}

AMordecaiFrontEndBackdropCamera::AMordecaiFrontEndBackdropCamera(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	// P1: match MordecaiCameraMode_Diorama pitch (-50 deg), zero yaw, zero roll, FOV 60.
	// With forward = (cos(-50), 0, sin(-50)) = (0.6428, 0, -0.7660) and right = (0, 1, 0),
	// placing the camera at (-1150, -450, 1400) looking toward the island at (0, +160, 0)
	// frames the entire toy island cleanly in the right-hand area (x >= 980 on 1920 px ref).
	// ExpeditionCameraTransform dollies straight in along the diorama axis (no yaw/roll change).
	const FRotator DioramaRotation(DioramaPitchDeg, 0.0f, 0.0f);
	TitleCameraTransform = FTransform(
		DioramaRotation,
		FVector(-1125.0f, -430.0f, 1360.0f),
		FVector::OneVector);
	ExpeditionCameraTransform = FTransform(
		DioramaRotation,
		FVector(-1009.0f, -430.0f, 1222.0f),
		FVector::OneVector);

	if (UCameraComponent* Cam = GetCameraComponent())
	{
		Cam->FieldOfView = DioramaFovDeg;
		Cam->bConstrainAspectRatio = false;
	}
}

void AMordecaiFrontEndBackdropCamera::BeginPlay()
{
	Super::BeginPlay();

	// Enforce exact diorama rotation (-50, 0, 0) on both transforms (no yaw, no roll)
	const FQuat FixedDioramaRot = FRotator(DioramaPitchDeg, 0.0f, 0.0f).Quaternion();
	TitleCameraTransform.SetRotation(FixedDioramaRot);
	ExpeditionCameraTransform.SetRotation(FixedDioramaRot);

	CurrentBlendAlpha = TargetBlendAlpha;
	const FVector InitialLoc = FMath::Lerp(
		TitleCameraTransform.GetLocation(),
		ExpeditionCameraTransform.GetLocation(),
		CurrentBlendAlpha);
	SetActorLocationAndRotation(InitialLoc, FixedDioramaRot);

	ApplyViewTargetOnce();
	LogDioramaRelicActorsOnce();
}

bool AMordecaiFrontEndBackdropCamera::ApplyViewTargetOnce()
{
	if (bViewTargetApplied)
	{
		return true;
	}
	if (UWorld* World = GetWorld())
	{
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			PC->SetViewTarget(this);
			bViewTargetApplied = true;
			return true;
		}
	}
	return false;
}

void AMordecaiFrontEndBackdropCamera::LogDioramaRelicActorsOnce()
{
	if (bLoggedRelicActors)
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	TArray<FString> RelicNames;
	int32 IslandCount = 0;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		const AActor* Actor = *It;
		if (IsIslandGeometryActor(Actor))
		{
			++IslandCount;
		}
		if (IsRelicActor(Actor))
		{
			RelicNames.Add(GetStableDioramaActorName(Actor));
		}
	}
	RelicNames.Sort();
	if (IslandCount > 0 || RelicNames.Num() > 0)
	{
		bLoggedRelicActors = true;
		UE_LOG(LogMordecaiFrontEndBackdrop, Log,
			TEXT("FrontEndDiorama: island_actors=%d relic_actors=[%s] camera_rot=(P=%.1f,Y=%.1f,R=%.1f) fov=%.1f"),
			IslandCount,
			*FString::Join(RelicNames, TEXT(", ")),
			GetActorRotation().Pitch,
			GetActorRotation().Yaw,
			GetActorRotation().Roll,
			GetCameraComponent() ? GetCameraComponent()->FieldOfView : DioramaFovDeg);
	}
}

void AMordecaiFrontEndBackdropCamera::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// One-shot fallback if PlayerController spawned after BeginPlay; never re-calls SetViewTarget once applied.
	if (!bViewTargetApplied)
	{
		ApplyViewTargetOnce();
	}
	if (!bLoggedRelicActors)
	{
		LogDioramaRelicActorsOnce();
	}

	// No sway, no Title dolly; ExpeditionSelect dollies straight in only while preserving (-50, 0, 0).
	if (!FMath::IsNearlyEqual(CurrentBlendAlpha, TargetBlendAlpha, KINDA_SMALL_NUMBER))
	{
		CurrentBlendAlpha = FMath::FInterpTo(CurrentBlendAlpha, TargetBlendAlpha, DeltaSeconds, ViewBlendSpeed);
		if (FMath::IsNearlyEqual(CurrentBlendAlpha, TargetBlendAlpha, 0.001f))
		{
			CurrentBlendAlpha = TargetBlendAlpha;
		}
		const FVector Loc = FMath::Lerp(
			TitleCameraTransform.GetLocation(),
			ExpeditionCameraTransform.GetLocation(),
			CurrentBlendAlpha);
		const FQuat FixedDioramaRot = FRotator(DioramaPitchDeg, 0.0f, 0.0f).Quaternion();
		SetActorLocationAndRotation(Loc, FixedDioramaRot);
	}
}

void AMordecaiFrontEndBackdropCamera::SetExpeditionViewActive(bool bInExpeditionView)
{
	TargetBlendAlpha = bInExpeditionView ? 1.0f : 0.0f;
}

void AMordecaiFrontEndBackdropCamera::SetFrontEndViewMode(UWorld* World, bool bExpeditionView)
{
	if (!World)
	{
		return;
	}
	for (TActorIterator<AMordecaiFrontEndBackdropCamera> It(World); It; ++It)
	{
		if (AMordecaiFrontEndBackdropCamera* Cam = *It)
		{
			Cam->ApplyViewTargetOnce();
			Cam->SetExpeditionViewActive(bExpeditionView);
		}
	}
}

bool AMordecaiFrontEndBackdropCamera::ComputeIslandScreenBounds(
	UWorld* World,
	APlayerController* PC,
	FBox2D& OutViewportBounds,
	FBox2D& OutNormalized1080pBounds,
	bool& bOutAllCornersOnScreen,
	TArray<FString>& OutIslandActors,
	TArray<FString>& OutRelicActors)
{
	OutViewportBounds = FBox2D(ForceInit);
	OutNormalized1080pBounds = FBox2D(ForceInit);
	bOutAllCornersOnScreen = false;
	OutIslandActors.Reset();
	OutRelicActors.Reset();

	if (!World || !PC)
	{
		return false;
	}

	FVector2D ViewportSize(1280.0, 720.0);
	if (UGameViewportClient* GVC = World->GetGameViewport())
	{
		GVC->GetViewportSize(ViewportSize);
	}
	if (ViewportSize.X <= 1.0 || ViewportSize.Y <= 1.0)
	{
		return false;
	}

	bool bAnyProjected = false;
	bool bAllInside = true;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		const AActor* Actor = *It;
		if (!IsIslandGeometryActor(Actor))
		{
			continue;
		}
		OutIslandActors.Add(GetStableDioramaActorName(Actor));
		if (IsRelicActor(Actor))
		{
			OutRelicActors.Add(GetStableDioramaActorName(Actor));
		}

		FVector Origin = FVector::ZeroVector;
		FVector Extent = FVector::ZeroVector;
		Actor->GetActorBounds(false, Origin, Extent);
		if (Extent.IsNearlyZero())
		{
			continue;
		}

		for (int32 CornerIdx = 0; CornerIdx < 8; ++CornerIdx)
		{
			const FVector Corner(
				Origin.X + ((CornerIdx & 1) ? Extent.X : -Extent.X),
				Origin.Y + ((CornerIdx & 2) ? Extent.Y : -Extent.Y),
				Origin.Z + ((CornerIdx & 4) ? Extent.Z : -Extent.Z));
			FVector2D ScreenPos = FVector2D::ZeroVector;
			if (PC->ProjectWorldLocationToScreen(Corner, ScreenPos, true))
			{
				bAnyProjected = true;
				OutViewportBounds += ScreenPos;
				if (ScreenPos.X < 0.0 || ScreenPos.X > ViewportSize.X
					|| ScreenPos.Y < 0.0 || ScreenPos.Y > ViewportSize.Y)
				{
					bAllInside = false;
				}
			}
			else
			{
				bAllInside = false;
			}
		}
	}

	OutIslandActors.Sort();
	OutRelicActors.Sort();
	if (!bAnyProjected || !OutViewportBounds.bIsValid)
	{
		return false;
	}

	const double ScaleX = 1920.0 / ViewportSize.X;
	const double ScaleY = 1080.0 / ViewportSize.Y;
	OutNormalized1080pBounds = FBox2D(
		FVector2D(OutViewportBounds.Min.X * ScaleX, OutViewportBounds.Min.Y * ScaleY),
		FVector2D(OutViewportBounds.Max.X * ScaleX, OutViewportBounds.Max.Y * ScaleY));
	bOutAllCornersOnScreen = bAllInside;
	return true;
}
