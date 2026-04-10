#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RHIGPUReadback.h"
#include "Recording/Go2RawEpisodeWriter.h"
#include "Go2EpisodeRecorderComponent.generated.h"

class AUeSimGo2Character;
class UCameraComponent;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

/** One in-flight async GPU readback. */
struct FGo2PendingReadback
{
	FRHIGPUTextureReadback* Readback = nullptr;
	FString CameraName;
	int64 FrameIndex = 0;
	int32 Width = 0;
	int32 Height = 0;
	bool bIsDepth = false;
};

UCLASS(ClassGroup=(Go2), meta=(BlueprintSpawnableComponent))
class UESIM_API UGo2EpisodeRecorderComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGo2EpisodeRecorderComponent();

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintCallable, Category = "Go2|Recording")
	bool StartRecording(const FString& SceneDescription = TEXT(""));

	UFUNCTION(BlueprintCallable, Category = "Go2|Recording")
	void StopRecording();

	UFUNCTION(BlueprintPure, Category = "Go2|Recording")
	bool IsRecording() const;

	UFUNCTION(BlueprintCallable, Category = "Go2|Recording")
	void ApplyCaptureSettings(int32 InFramesPerSecond, int32 InCaptureWidth, int32 InCaptureHeight);

	UFUNCTION(BlueprintPure, Category = "Go2|Recording")
	int64 GetCurrentFrameIndex() const;

	UFUNCTION(BlueprintPure, Category = "Go2|Recording")
	FString GetRecordingOutputDirectory() const;

	UFUNCTION(BlueprintCallable, Category = "Go2|Recording")
	void DiscardRecording();

protected:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Go2|Recording")
	FString DefaultSceneDescription = TEXT("scene_description0");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Go2|Recording", meta = (ClampMin = "1.0"))
	float SampleRateHz = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Go2|Recording", meta = (ClampMin = "1"))
	int32 CaptureWidth = 640;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Go2|Recording", meta = (ClampMin = "1"))
	int32 CaptureHeight = 480;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Go2|Recording")
	bool bRecordRgb = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Go2|Recording")
	bool bRecordDepth = true;

private:
	/** Maximum number of pending GPU readbacks before we skip a sample. */
	static constexpr int32 MaxPendingReadbacks = 24;

	/** How many CaptureScene() calls to issue per game tick (temporal distribution). */
	static constexpr int32 CapturesPerTick = 2;

	/** One scheduled capture waiting to be dispatched. */
	struct FScheduledCapture
	{
		FString CameraName;
		bool bIsDepth = false;
	};

	AUeSimGo2Character* GetGo2Character() const;
	bool EnsureCaptureSetup();
	void ResetCaptureSetup();
	void ConfigureCaptureComponent(USceneCaptureComponent2D* CaptureComponent, UCameraComponent* SourceCamera, UTextureRenderTarget2D* RenderTarget, bool bIsDepth) const;

	/** Prepare metadata and populate capture queue for a new sample. */
	void BeginSample();

	/** Dispatch up to CapturesPerTick queued captures. */
	void DispatchQueuedCaptures();

	void AppendEvent(const FString& EventType, const TSharedPtr<FJsonObject>& Payload = nullptr);
	TSharedRef<FJsonObject> BuildEpisodeMeta() const;
	TArray<TSharedPtr<FJsonValue>> BuildPoseArray(const FTransform& Transform) const;
	TArray<TSharedPtr<FJsonValue>> BuildIntrinsicArray(const UCameraComponent* CameraComponent) const;
	FString GetViewModeString() const;
	int32 GetFramesPerSecond() const;
	float GetSampleInterval() const;
	USceneCaptureComponent2D* CreateCaptureComponent(const FString& ComponentName, UCameraComponent* SourceCamera, bool bIsDepth);
	UTextureRenderTarget2D* CreateRenderTarget(const FString& AssetName, bool bIsDepth) const;

	/** Enqueue an async GPU readback for a render target. */
	void EnqueueAsyncReadback(UTextureRenderTarget2D* RenderTarget, const FString& CameraName, int64 InFrameIndex, bool bIsDepth);

	/** Poll pending readbacks — process any that have completed (non-blocking). */
	void PollReadbacks();

	/** Block until all pending readbacks complete and process them. */
	void FlushReadbacks();

	float SampleAccumulator = 0.0f;
	int64 FrameIndex = 0;
	int32 EpisodeIndex = INDEX_NONE;
	FString SceneDescription;
	bool bRecording = false;
	bool bPreviousFalling = false;
	FString PreviousViewMode;
	FString OutputDirectory;
	TUniquePtr<FGo2RawEpisodeWriter> RawWriter;
	TMap<FString, TObjectPtr<USceneCaptureComponent2D>> RgbCaptures;
	TMap<FString, TObjectPtr<USceneCaptureComponent2D>> DepthCaptures;
	TMap<FString, TObjectPtr<UTextureRenderTarget2D>> RgbTargets;
	TMap<FString, TObjectPtr<UTextureRenderTarget2D>> DepthTargets;

	/** In-flight GPU readbacks waiting to complete. */
	TArray<FGo2PendingReadback> PendingReadbacks;

	/** Captures scheduled for the current sample, dispatched over multiple ticks. */
	TArray<FScheduledCapture> CaptureQueue;
};
