// Project Mordecai — Front-End Backdrop Camera Rig (US-118 / P1)

#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraActor.h"

#include "MordecaiFrontEndBackdropCamera.generated.h"

/**
 * AMordecaiFrontEndBackdropCamera
 *
 * Placed on L_LyraFrontEnd to frame the Tin Tally toy-island display-case diorama.
 * Smoothly shifts between TitleCameraTransform (island framed right, x=0..940 clear left)
 * and ExpeditionCameraTransform (subtle dolly/angle shift beneath ExpeditionSelect's veil),
 * with gentle continuous ambient sway so live front-end captures show real 3D diorama motion.
 */
UCLASS(BlueprintType, Blueprintable)
class LYRAGAME_API AMordecaiFrontEndBackdropCamera : public ACameraActor
{
	GENERATED_BODY()

public:
	AMordecaiFrontEndBackdropCamera(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category = "Mordecai|FrontEnd")
	void SetExpeditionViewActive(bool bInExpeditionView);

	/** Shift every AMordecaiFrontEndBackdropCamera in the given world between Title and Expedition framing. */
	static void SetFrontEndViewMode(UWorld* World, bool bExpeditionView);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|FrontEnd")
	FTransform TitleCameraTransform;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|FrontEnd")
	FTransform ExpeditionCameraTransform;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|FrontEnd")
	float ViewBlendSpeed = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|FrontEnd")
	float AmbientSwayAmplitudeCm = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|FrontEnd")
	float AmbientSwayPeriodSeconds = 9.0f;

private:
	float CurrentBlendAlpha = 0.0f;
	float TargetBlendAlpha = 0.0f;
	float ElapsedSeconds = 0.0f;
};
