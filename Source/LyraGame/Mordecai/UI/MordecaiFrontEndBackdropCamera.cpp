// Project Mordecai — Front-End Backdrop Camera Rig (US-118 / P1)

#include "Mordecai/UI/MordecaiFrontEndBackdropCamera.h"

#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(MordecaiFrontEndBackdropCamera)

AMordecaiFrontEndBackdropCamera::AMordecaiFrontEndBackdropCamera(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	TitleCameraTransform = FTransform(
		FRotator(-22.0f, -15.0f, 0.0f),
		FVector(-760.0f, -260.0f, 410.0f),
		FVector::OneVector);
	ExpeditionCameraTransform = FTransform(
		FRotator(-25.0f, -8.0f, 0.0f),
		FVector(-860.0f, -180.0f, 470.0f),
		FVector::OneVector);

	if (UCameraComponent* Cam = GetCameraComponent())
	{
		Cam->FieldOfView = 42.0f;
		Cam->bConstrainAspectRatio = false;
	}
}

void AMordecaiFrontEndBackdropCamera::BeginPlay()
{
	Super::BeginPlay();

	SetActorTransform(TitleCameraTransform);

	if (UWorld* World = GetWorld())
	{
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			PC->SetViewTarget(this);
		}
	}
}

void AMordecaiFrontEndBackdropCamera::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	ElapsedSeconds += DeltaSeconds;
	CurrentBlendAlpha = FMath::FInterpTo(CurrentBlendAlpha, TargetBlendAlpha, DeltaSeconds, ViewBlendSpeed);

	const FVector BaseLoc = FMath::Lerp(
		TitleCameraTransform.GetLocation(),
		ExpeditionCameraTransform.GetLocation(),
		CurrentBlendAlpha);
	const FQuat BaseRot = FQuat::Slerp(
		TitleCameraTransform.GetRotation(),
		ExpeditionCameraTransform.GetRotation(),
		CurrentBlendAlpha);

	const float Period = FMath::Max(1.0f, AmbientSwayPeriodSeconds);
	const float Phase = (ElapsedSeconds / Period) * 2.0f * PI;
	const FVector SwayOffset(
		FMath::Cos(Phase * 0.5f) * AmbientSwayAmplitudeCm * 0.4f,
		FMath::Sin(Phase) * AmbientSwayAmplitudeCm,
		FMath::Sin(Phase * 0.7f) * AmbientSwayAmplitudeCm * 0.35f);

	SetActorLocationAndRotation(BaseLoc + SwayOffset, BaseRot);

	// Keep Player0 locked onto this diorama camera if the controller spawned after BeginPlay
	if (UWorld* World = GetWorld())
	{
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			if (PC->GetViewTarget() != this)
			{
				PC->SetViewTarget(this);
			}
		}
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
			Cam->SetExpeditionViewActive(bExpeditionView);
		}
	}
}
