// Project Mordecai — Front-End Backdrop Camera Rig (US-118 / P1)

#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraActor.h"

#include "MordecaiFrontEndBackdropCamera.generated.h"

/**
 * AMordecaiFrontEndBackdropCamera
 *
 * Placed on the front-end diorama to frame the Tin Tally toy-island display-case backdrop (P1).
 * Matches the game diorama camera pitch (-50 deg, yaw 0, roll 0, FOV 60; see MordecaiCameraMode_Diorama.cpp)
 * with zero sway and no Title dolly: the island sits cleanly in the right-hand area with nothing of it at
 * x < 980 on a 1920 px reference. On ExpeditionSelect, dollies straight in along the diorama axis only
 * (preserving pitch -50, yaw 0, roll 0).
 */
UCLASS(BlueprintType, Blueprintable)
class LYRAGAME_API AMordecaiFrontEndBackdropCamera : public ACameraActor
{
	GENERATED_BODY()

public:
	static constexpr float DioramaPitchDeg = -50.0f;
	static constexpr float DioramaFovDeg = 60.0f;
	static inline const FName IslandActorTag = FName(TEXT("MordecaiFrontEndIsland"));
	static inline const FName RelicActorTag = FName(TEXT("MordecaiFrontEndRelic"));

	AMordecaiFrontEndBackdropCamera(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category = "Mordecai|FrontEnd")
	void SetExpeditionViewActive(bool bInExpeditionView);

	UFUNCTION(BlueprintPure, Category = "Mordecai|FrontEnd")
	bool IsExpeditionViewActive() const { return TargetBlendAlpha > 0.5f; }

	UFUNCTION(BlueprintPure, Category = "Mordecai|FrontEnd")
	bool HasAppliedViewTarget() const { return bViewTargetApplied; }

	/** Apply Player0 view target once (never called every tick). */
	bool ApplyViewTargetOnce();

	/** Shift every AMordecaiFrontEndBackdropCamera in the given world between Title and Expedition framing. */
	static void SetFrontEndViewMode(UWorld* World, bool bExpeditionView);

	/**
	 * Project all toy-island actors' world AABB corners to screen space (both viewport pixels and
	 * 1920x1080-normalized coordinates) and collect island/relic actor names for bridge & playtest proof.
	 */
	static bool ComputeIslandScreenBounds(
		UWorld* World,
		APlayerController* PC,
		FBox2D& OutViewportBounds,
		FBox2D& OutNormalized1080pBounds,
		bool& bOutAllCornersOnScreen,
		TArray<FString>& OutIslandActors,
		TArray<FString>& OutRelicActors);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|FrontEnd")
	FTransform TitleCameraTransform;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|FrontEnd")
	FTransform ExpeditionCameraTransform;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mordecai|FrontEnd")
	float ViewBlendSpeed = 4.0f;

private:
	void LogDioramaRelicActorsOnce();

	float CurrentBlendAlpha = 0.0f;
	float TargetBlendAlpha = 0.0f;
	bool bViewTargetApplied = false;
	bool bLoggedRelicActors = false;
};
