#pragma once

#include "CoreMinimal.h"
#include "Input/Reply.h"
#include "Styling/SlateBrush.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "Go2RecordingControlSubsystem.generated.h"

class SEditableTextBox;
class SImage;
class STextBlock;
class SWidget;
class FGo2RecordingInputProcessor;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

UCLASS()
class UESIM_API UGo2RecordingControlSubsystem
	: public UGameInstanceSubsystem
	, public FTickableGameObject
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override;
	virtual bool IsAllowedToTick() const override { return bSubsystemInitialized; }
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual TStatId GetStatId() const override;

	void StartExploreRecording();
	void StopExploreRecording();
	bool IsRecording() const { return bIsRecording; }

	void StartTaskRecording();
	void StopTaskRecording();
	void MarkSubtaskSplit();
	bool IsTaskRecording() const { return bIsTaskRecording; }
	bool IsDialogOpen() const { return bDialogOpen; }

	void DiscardRecording();
	void CycleCaptureFps();
	void CycleCaptureResolution();
	FReply OnSubtaskDialogConfirm();

	void CycleLeftPreview();
	void CycleRightPreview();

private:
	void BuildAndAddOverlay();
	void RemoveOverlay();
	void UpdateUIState();
	void UpdateSettingsUI();
	void ShowSubtaskNamingDialog();
	void CloseSubtaskDialog();
	void SaveTaskInfo();

	void BuildAndAddPreviewOverlay();
	void RemovePreviewOverlay();
	void EnsurePreviewCaptures();
	void UpdatePreviewCapture(bool bIsLeft, int32 Level);
	void CleanupPreviewCaptures();

	class AUeSimGo2Character* GetControlledCharacter() const;
	class UGo2EpisodeRecorderComponent* GetRecorderComponent() const;
	bool StartEpisodeRecordingInternal();
	void StopEpisodeRecordingInternal();
	int32 GetRecorderFrameIndex() const;

	bool bSubsystemInitialized = false;
	bool bIsRecording = false;
	bool bIsTaskRecording = false;
	bool bDialogOpen = false;
	bool bDialogIsFinal = false;

	float ElapsedRecordTime = 0.0f;
	float TaskElapsedTime = 0.0f;
	int32 CaptureFps = 10;
	int32 CaptureWidth = 640;
	int32 CaptureHeight = 480;
	FVector InitialLocation = FVector::ZeroVector;
	FString SessionDirectory;
	int32 TaskStartFrame = 0;
	int32 DialogEndFrame = 0;
	TArray<int32> TaskSplitFrames;
	TArray<FString> SubtaskNames;
	TSharedPtr<FGo2RecordingInputProcessor> InputProcessor;

	TSharedPtr<SWidget> OverlayWidget;
	TSharedPtr<STextBlock> StatusTextBlock;
	TSharedPtr<STextBlock> TimerTextBlock;
	TSharedPtr<STextBlock> FpsTextBlock;
	TSharedPtr<STextBlock> ResolutionTextBlock;
	TSharedPtr<STextBlock> CoordTextBlock;
	TSharedPtr<STextBlock> VideoStatusLabel;
	TSharedPtr<STextBlock> TaskStatusLabel;
	TSharedPtr<STextBlock> SplitCountLabel;

	TSharedPtr<SWidget> DialogOverlayWidget;
	TArray<TSharedPtr<SEditableTextBox>> SubtaskTextBoxes;

	// Camera preview state: 0=Low 1=Mid 2=High 3=Off
	int32 LeftPreviewLevel = 0;
	int32 RightPreviewLevel = 0;

	TSharedPtr<SWidget> PreviewOverlayWidget;
	TSharedPtr<SImage> LeftPreviewImage;
	TSharedPtr<SImage> RightPreviewImage;
	TSharedPtr<STextBlock> LeftPreviewLabel;
	TSharedPtr<STextBlock> RightPreviewLabel;
	FSlateBrush LeftPreviewBrush;
	FSlateBrush RightPreviewBrush;

	UPROPERTY()
	TObjectPtr<USceneCaptureComponent2D> LeftPreviewCapture;
	UPROPERTY()
	TObjectPtr<USceneCaptureComponent2D> RightPreviewCapture;
	UPROPERTY()
	TObjectPtr<UTextureRenderTarget2D> LeftPreviewTarget;
	UPROPERTY()
	TObjectPtr<UTextureRenderTarget2D> RightPreviewTarget;
};
