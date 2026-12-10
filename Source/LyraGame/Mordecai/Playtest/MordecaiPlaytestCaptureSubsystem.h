// Project Mordecai

#pragma once

#include "Containers/Ticker.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Subsystems/GameInstanceSubsystem.h"

#include "MordecaiPlaytestCaptureSubsystem.generated.h"

class ULoadingScreenManager;

/**
 * Capture settings from the command line:
 *   -PlaytestCapture [-PlaytestShotDir=<dir>] [-PlaytestShots=3] [-PlaytestShotDelay=6] [-PlaytestShotInterval=2]
 */
struct FMordecaiPlaytestCaptureConfig
{
	bool bEnabled = false;
	bool bPlaytestCapture = false;
	bool bMarketingFrameCapture = false;
	bool bMarketingCaptureSession = false;
	bool bSuppressDebugPresentation = false;
	bool bFreezeAIUntilMarketingFrames = false;
	bool bConflictingCaptureModes = false;
	int32 NumShots = 3;
	int32 MarketingFrameLimit = 1200;
	float DelaySeconds = 6.f;
	float IntervalSeconds = 2.f;
	FString ShotDir;
	FString MarketingFrameDir;

	static FMordecaiPlaytestCaptureConfig FromCommandLine(const TCHAR* CommandLine);

	/** Returns true only in non-Shipping builds when -MordecaiMarketingCapture is on CommandLine. */
	static bool IsMarketingCaptureRequested(const TCHAR* CommandLine)
	{
#if UE_BUILD_SHIPPING
		return false;
#else
		return CommandLine && FParse::Param(CommandLine, TEXT("MordecaiMarketingCapture"));
#endif
	}

	/** Returns true only in non-Shipping builds when -MordecaiMarketingCapture is on the process command line. */
	static bool IsMarketingCaptureRequested()
	{
#if UE_BUILD_SHIPPING
		return false;
#else
		return IsMarketingCaptureRequested(FCommandLine::Get());
#endif
	}

	/** Returns true only in non-Shipping builds when both -MordecaiMarketingCapture and -MordecaiMarketingShowCritWindow are set. */
	static bool IsMarketingCritWindowRequested(const TCHAR* CommandLine)
	{
#if UE_BUILD_SHIPPING
		return false;
#else
		return IsMarketingCaptureRequested(CommandLine)
			&& FParse::Param(CommandLine, TEXT("MordecaiMarketingShowCritWindow"));
#endif
	}

	static bool IsMarketingCritWindowRequested()
	{
#if UE_BUILD_SHIPPING
		return false;
#else
		return IsMarketingCritWindowRequested(FCommandLine::Get());
#endif
	}

	/** <ShotDir>/engine_01.png for Index 0, and so on. */
	FString GetShotPath(int32 Index) const;

	/** <ShotDir>/engine_loading.png: the frame taken when the loading screen first shows. */
	FString GetLoadingShotPath() const;

	/** <MarketingFrameDir>/frame_000001.png for Index 0, and so on. */
	FString GetMarketingFramePath(int32 Index) const;

	/** Seconds after the experience finishes loading that shot Index is taken. */
	float GetShotTime(int32 Index) const { return DelaySeconds + Index * IntervalSeconds; }
};

/**
 * UMordecaiPlaytestCaptureSubsystem
 *
 *	Saves screenshots from the game's own viewport once the experience has loaded, for
 *	packaged-build playtests (Scripts/playtest_boot.py). Desktop capture comes back black when
 *	the machine is locked or the window is covered; this reads the rendered frame instead.
 *	Also saves engine_loading.png when the loading screen first shows: it is gone ~2 s after the
 *	experience loads, before any scheduled shot (issue #39).
 *	Only created in non-Shipping builds launched with -PlaytestCapture.
 */
UCLASS()
class UMordecaiPlaytestCaptureSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	bool Tick(float DeltaTime);
	void HandleLoadingScreenVisibilityChanged(bool bIsVisible);

#if !UE_BUILD_SHIPPING
	void ApplyMarketingPresentation();
	void RestoreMarketingPresentation();

	bool bMarketingPresentationApplied = false;
	bool bMarketingAIReleased = false;
	bool bPreviousScreenMessagesEnabled = true;
	int32 PreviousDrawDebugHelpers = 1;
	int32 PreviousMeleeHitShapes = 1;
#endif

	FMordecaiPlaytestCaptureConfig Config;
	FTSTicker::FDelegateHandle TickHandle;
	TWeakObjectPtr<ULoadingScreenManager> LoadingScreenManager;
	double ExperienceLoadedTime = -1.0;
	int32 NextShot = 0;
	int32 MarketingTickCount = 0;
	int32 MarketingWarmupTickCount = 0;
	bool bLoadingShotTaken = false;
};
