#include "Recording/Go2RecordingControlSubsystem.h"

#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Player/UeSimGo2Character.h"
#include "Recording/Go2EpisodeRecorderComponent.h"
#include "Stats/Stats.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	struct FPreviewResolution
	{
		int32 Width;
		int32 Height;
		const TCHAR* Label;
	};

	// 0=Low 1=Mid 2=High 3=Off
	static const FPreviewResolution PreviewLevels[] =
	{
		{160, 120, TEXT("160x120")},
		{320, 240, TEXT("320x240")},
		{640, 480, TEXT("640x480")},
		{0, 0, TEXT("OFF")},
	};

	static constexpr int32 NumPreviewLevels = UE_ARRAY_COUNT(PreviewLevels);

	// Display size of the preview window in the overlay (pixels).
	static constexpr float PreviewDisplayWidth = 200.0f;
	static constexpr float PreviewDisplayHeight = 150.0f;
}

class FGo2RecordingInputProcessor : public IInputProcessor
{
public:
	TWeakObjectPtr<UGo2RecordingControlSubsystem> SubsystemWeak;

	virtual void Tick(const float, FSlateApplication&, TSharedRef<ICursor>) override {}

	virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& Event) override
	{
		UGo2RecordingControlSubsystem* Subsystem = SubsystemWeak.Get();
		if (!Subsystem || Subsystem->IsDialogOpen())
		{
			return false;
		}

		const FKey Key = Event.GetKey();
		if (Key == EKeys::J)
		{
			if (Subsystem->IsTaskRecording())
			{
				return false;
			}

			Subsystem->IsRecording() ? Subsystem->StopExploreRecording() : Subsystem->StartExploreRecording();
			return true;
		}

		if (Key == EKeys::K)
		{
			if (Subsystem->IsRecording() && !Subsystem->IsTaskRecording())
			{
				return false;
			}

			Subsystem->IsTaskRecording() ? Subsystem->StopTaskRecording() : Subsystem->StartTaskRecording();
			return true;
		}

		if (Key == EKeys::L && Subsystem->IsTaskRecording())
		{
			Subsystem->MarkSubtaskSplit();
			return true;
		}

		if (Key == EKeys::N && (Subsystem->IsRecording() || Subsystem->IsTaskRecording()))
		{
			Subsystem->DiscardRecording();
			return true;
		}

		if (Key == EKeys::Five)
		{
			Subsystem->CycleCaptureFps();
			return true;
		}

		if (Key == EKeys::Six)
		{
			Subsystem->CycleCaptureResolution();
			return true;
		}

		if (Key == EKeys::One)
		{
			Subsystem->CycleLeftPreview();
			return true;
		}

		if (Key == EKeys::Two)
		{
			Subsystem->CycleRightPreview();
			return true;
		}

		return false;
	}
};

void UGo2RecordingControlSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	bSubsystemInitialized = true;

	if (FSlateApplication::IsInitialized())
	{
		InputProcessor = MakeShared<FGo2RecordingInputProcessor>();
		InputProcessor->SubsystemWeak = this;
		FSlateApplication::Get().RegisterInputPreProcessor(InputProcessor, 0);
	}

	BuildAndAddOverlay();
	BuildAndAddPreviewOverlay();
}

void UGo2RecordingControlSubsystem::Deinitialize()
{
	if (bDialogOpen)
	{
		CloseSubtaskDialog();
	}

	if (bIsRecording)
	{
		StopEpisodeRecordingInternal();
	}

	if (InputProcessor.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(InputProcessor);
	}

	InputProcessor.Reset();
	CleanupPreviewCaptures();
	RemovePreviewOverlay();
	RemoveOverlay();
	Super::Deinitialize();
}

void UGo2RecordingControlSubsystem::Tick(float DeltaTime)
{
	if (!InputProcessor.IsValid() && FSlateApplication::IsInitialized())
	{
		InputProcessor = MakeShared<FGo2RecordingInputProcessor>();
		InputProcessor->SubsystemWeak = this;
		FSlateApplication::Get().RegisterInputPreProcessor(InputProcessor, 0);
	}

	if (!OverlayWidget.IsValid())
	{
		BuildAndAddOverlay();
	}

	if (!PreviewOverlayWidget.IsValid())
	{
		BuildAndAddPreviewOverlay();
	}

	// Lazily create preview capture components once a character exists.
	EnsurePreviewCaptures();

	if (!bDialogOpen)
	{
		if (bIsRecording)
		{
			ElapsedRecordTime += DeltaTime;
		}

		if (bIsTaskRecording)
		{
			TaskElapsedTime += DeltaTime;
		}
	}

	UpdateUIState();
}

bool UGo2RecordingControlSubsystem::IsTickable() const
{
	return GetWorld() != nullptr;
}

TStatId UGo2RecordingControlSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UGo2RecordingControlSubsystem, STATGROUP_Tickables);
}

void UGo2RecordingControlSubsystem::StartExploreRecording()
{
	if (bIsRecording)
	{
		return;
	}

	TaskSplitFrames.Empty();
	SubtaskNames.Empty();
	TaskElapsedTime = 0.0f;
	bIsTaskRecording = false;

	StartEpisodeRecordingInternal();
}

void UGo2RecordingControlSubsystem::StopExploreRecording()
{
	if (!bIsRecording || bIsTaskRecording)
	{
		return;
	}

	StopEpisodeRecordingInternal();
}

void UGo2RecordingControlSubsystem::StartTaskRecording()
{
	if (bIsTaskRecording)
	{
		return;
	}

	TaskSplitFrames.Empty();
	SubtaskNames.Empty();
	TaskElapsedTime = 0.0f;

	if (!StartEpisodeRecordingInternal())
	{
		return;
	}

	TaskStartFrame = GetRecorderFrameIndex();
	bIsTaskRecording = true;
}

void UGo2RecordingControlSubsystem::StopTaskRecording()
{
	if (!bIsTaskRecording || bDialogOpen)
	{
		return;
	}

	DialogEndFrame = FMath::Max(GetRecorderFrameIndex() - 1, TaskStartFrame);
	bDialogIsFinal = true;
	UGameplayStatics::SetGamePaused(GetWorld(), true);
	ShowSubtaskNamingDialog();
}

void UGo2RecordingControlSubsystem::MarkSubtaskSplit()
{
	if (!bIsTaskRecording || bDialogOpen)
	{
		return;
	}

	TaskSplitFrames.Add(GetRecorderFrameIndex());
	bDialogIsFinal = false;
	UGameplayStatics::SetGamePaused(GetWorld(), true);
	ShowSubtaskNamingDialog();
}

void UGo2RecordingControlSubsystem::DiscardRecording()
{
	if (!bIsRecording && !bIsTaskRecording)
	{
		return;
	}

	if (bDialogOpen)
	{
		CloseSubtaskDialog();
	}

	if (UGo2EpisodeRecorderComponent* Recorder = GetRecorderComponent())
	{
		Recorder->DiscardRecording();
	}

	bIsRecording = false;
	bIsTaskRecording = false;
	bDialogIsFinal = false;
	ElapsedRecordTime = 0.0f;
	TaskElapsedTime = 0.0f;
	TaskStartFrame = 0;
	DialogEndFrame = 0;
	TaskSplitFrames.Empty();
	SubtaskNames.Empty();
	SessionDirectory.Reset();
}

void UGo2RecordingControlSubsystem::CycleCaptureFps()
{
	if (bIsRecording)
	{
		return;
	}

	static const int32 Options[] = {5, 10, 15, 30};
	int32 OptionIndex = 0;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Options); ++Index)
	{
		if (Options[Index] == CaptureFps)
		{
			OptionIndex = Index;
			break;
		}
	}

	CaptureFps = Options[(OptionIndex + 1) % UE_ARRAY_COUNT(Options)];
	UpdateSettingsUI();
}

void UGo2RecordingControlSubsystem::CycleCaptureResolution()
{
	if (bIsRecording)
	{
		return;
	}

	struct FResolutionOption
	{
		int32 Width;
		int32 Height;
	};

	static const FResolutionOption Options[] = {{320, 240}, {640, 480}, {1280, 720}};
	int32 OptionIndex = 0;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Options); ++Index)
	{
		if (Options[Index].Width == CaptureWidth && Options[Index].Height == CaptureHeight)
		{
			OptionIndex = Index;
			break;
		}
	}

	OptionIndex = (OptionIndex + 1) % UE_ARRAY_COUNT(Options);
	CaptureWidth = Options[OptionIndex].Width;
	CaptureHeight = Options[OptionIndex].Height;
	UpdateSettingsUI();
}

void UGo2RecordingControlSubsystem::CycleLeftPreview()
{
	LeftPreviewLevel = (LeftPreviewLevel + 1) % NumPreviewLevels;
	UpdatePreviewCapture(true, LeftPreviewLevel);
}

void UGo2RecordingControlSubsystem::CycleRightPreview()
{
	RightPreviewLevel = (RightPreviewLevel + 1) % NumPreviewLevels;
	UpdatePreviewCapture(false, RightPreviewLevel);
}

FReply UGo2RecordingControlSubsystem::OnSubtaskDialogConfirm()
{
	SubtaskNames.Empty();
	for (const TSharedPtr<SEditableTextBox>& TextBox : SubtaskTextBoxes)
	{
		SubtaskNames.Add(TextBox.IsValid() ? TextBox->GetText().ToString() : TEXT(""));
	}

	const bool bWasFinalDialog = bDialogIsFinal;
	CloseSubtaskDialog();

	if (bWasFinalDialog)
	{
		SaveTaskInfo();
		bIsTaskRecording = false;
		TaskElapsedTime = 0.0f;
		StopEpisodeRecordingInternal();
	}

	return FReply::Handled();
}

void UGo2RecordingControlSubsystem::BuildAndAddOverlay()
{
	if (!GEngine || !GEngine->GameViewport || OverlayWidget.IsValid())
	{
		return;
	}

	const FSlateFontInfo BoldFont = FCoreStyle::GetDefaultFontStyle("Bold", 13);
	const FSlateFontInfo SmallFont = FCoreStyle::GetDefaultFontStyle("Regular", 11);
	const FSlateFontInfo TinyFont = FCoreStyle::GetDefaultFontStyle("Regular", 9);
	const FLinearColor White(1.0f, 1.0f, 1.0f, 1.0f);
	const FLinearColor Gray(0.6f, 0.6f, 0.6f, 1.0f);
	const FLinearColor Yellow(1.0f, 0.9f, 0.2f, 1.0f);
	const FLinearColor Cyan(0.3f, 0.9f, 0.9f, 1.0f);
	const FLinearColor Shadow(0.0f, 0.0f, 0.0f, 1.0f);

	SAssignNew(OverlayWidget, SOverlay)
	+ SOverlay::Slot()
	.HAlign(HAlign_Left)
	.VAlign(VAlign_Top)
	.Padding(FMargin(10.0f, 10.0f, 0.0f, 0.0f))
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock)
			.Font(BoldFont)
			.ColorAndOpacity(FSlateColor(Yellow))
			.ShadowColorAndOpacity(Shadow)
			.ShadowOffset(FVector2D(1.0f, 1.0f))
			.Text(FText::FromString(TEXT("-- Capture Settings --")))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 3.0f, 0.0f, 0.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(STextBlock)
				.Font(SmallFont)
				.ColorAndOpacity(FSlateColor(White))
				.ShadowColorAndOpacity(Shadow)
				.ShadowOffset(FVector2D(1.0f, 1.0f))
				.Text(FText::FromString(TEXT("FPS: ")))
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SAssignNew(FpsTextBlock, STextBlock)
				.Font(SmallFont)
				.ColorAndOpacity(FSlateColor(Yellow))
				.ShadowColorAndOpacity(Shadow)
				.ShadowOffset(FVector2D(1.0f, 1.0f))
				.Text(FText::FromString(FString::FromInt(CaptureFps)))
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 3.0f, 0.0f, 0.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(STextBlock)
				.Font(SmallFont)
				.ColorAndOpacity(FSlateColor(White))
				.ShadowColorAndOpacity(Shadow)
				.ShadowOffset(FVector2D(1.0f, 1.0f))
				.Text(FText::FromString(TEXT("Size: ")))
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SAssignNew(ResolutionTextBlock, STextBlock)
				.Font(SmallFont)
				.ColorAndOpacity(FSlateColor(Yellow))
				.ShadowColorAndOpacity(Shadow)
				.ShadowOffset(FVector2D(1.0f, 1.0f))
				.Text(FText::FromString(FString::Printf(TEXT("%dx%d"), CaptureWidth, CaptureHeight)))
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock)
			.Font(TinyFont)
			.ColorAndOpacity_Lambda([this]() -> FSlateColor
			{
				return bIsRecording
					? FSlateColor(FLinearColor(0.4f, 0.4f, 0.4f, 1.0f))
					: FSlateColor(FLinearColor(0.4f, 0.8f, 0.4f, 1.0f));
			})
			.Text_Lambda([this]() -> FText
			{
				return bIsRecording
					? FText::FromString(TEXT("(recording in progress)"))
					: FText::FromString(TEXT("([5] FPS  [6] Size)"));
			})
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 2.0f)
		[
			SNew(STextBlock)
			.Font(BoldFont)
			.ColorAndOpacity(FSlateColor(Cyan))
			.ShadowColorAndOpacity(Shadow)
			.ShadowOffset(FVector2D(1.0f, 1.0f))
			.Text(FText::FromString(TEXT("-- Position --")))
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SAssignNew(CoordTextBlock, STextBlock)
			.Font(SmallFont)
			.ColorAndOpacity(FSlateColor(Cyan))
			.ShadowColorAndOpacity(Shadow)
			.ShadowOffset(FVector2D(1.0f, 1.0f))
			.Text(FText::FromString(TEXT("X: --  Y: --  Z: --")))
		]
	]
	+ SOverlay::Slot()
	.HAlign(HAlign_Right)
	.VAlign(VAlign_Top)
	.Padding(FMargin(0.0f, 10.0f, 14.0f, 0.0f))
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SAssignNew(StatusTextBlock, STextBlock)
			.Font(BoldFont)
			.ColorAndOpacity(FSlateColor(Gray))
			.ShadowColorAndOpacity(Shadow)
			.ShadowOffset(FVector2D(1.0f, 1.0f))
			.Text(FText::FromString(TEXT("[ IDLE ]")))
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SAssignNew(TimerTextBlock, STextBlock)
			.Font(SmallFont)
			.ColorAndOpacity(FSlateColor(White))
			.ShadowColorAndOpacity(Shadow)
			.ShadowOffset(FVector2D(1.0f, 1.0f))
			.Text(FText::GetEmpty())
		]
	]
	+ SOverlay::Slot()
	.HAlign(HAlign_Center)
	.VAlign(VAlign_Bottom)
	.Padding(FMargin(0.0f, 0.0f, 0.0f, 18.0f))
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 4.0f)
		[
			SNew(STextBlock)
			.Font(TinyFont)
			.ColorAndOpacity(FSlateColor(Gray))
			.ShadowColorAndOpacity(Shadow)
			.ShadowOffset(FVector2D(1.0f, 1.0f))
			.Text(FText::FromString(TEXT("[J] Video Only   [K] Video+Task   [L] Mark Split   [N] Discard   [5] FPS   [6] Size   [1] Left Cam   [2] Right Cam")))
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(8.0f, 0.0f)
			[
				SAssignNew(VideoStatusLabel, STextBlock)
				.Font(BoldFont)
				.ColorAndOpacity(FSlateColor(Gray))
				.ShadowColorAndOpacity(Shadow)
				.ShadowOffset(FVector2D(1.0f, 1.0f))
				.Text(FText::FromString(TEXT("Video: IDLE")))
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8.0f, 0.0f)
			[
				SAssignNew(TaskStatusLabel, STextBlock)
				.Font(BoldFont)
				.ColorAndOpacity(FSlateColor(Gray))
				.ShadowColorAndOpacity(Shadow)
				.ShadowOffset(FVector2D(1.0f, 1.0f))
				.Text(FText::FromString(TEXT("Task: IDLE")))
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8.0f, 0.0f)
			[
				SAssignNew(SplitCountLabel, STextBlock)
				.Font(BoldFont)
				.ColorAndOpacity(FSlateColor(Gray))
				.ShadowColorAndOpacity(Shadow)
				.ShadowOffset(FVector2D(1.0f, 1.0f))
				.Text(FText::GetEmpty())
			]
		]
	];

	GEngine->GameViewport->AddViewportWidgetContent(OverlayWidget.ToSharedRef(), 100);
	UpdateSettingsUI();
}

void UGo2RecordingControlSubsystem::RemoveOverlay()
{
	if (GEngine && GEngine->GameViewport && OverlayWidget.IsValid())
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(OverlayWidget.ToSharedRef());
	}

	OverlayWidget.Reset();
	StatusTextBlock.Reset();
	TimerTextBlock.Reset();
	FpsTextBlock.Reset();
	ResolutionTextBlock.Reset();
	CoordTextBlock.Reset();
	VideoStatusLabel.Reset();
	TaskStatusLabel.Reset();
	SplitCountLabel.Reset();
}

void UGo2RecordingControlSubsystem::BuildAndAddPreviewOverlay()
{
	if (!GEngine || !GEngine->GameViewport || PreviewOverlayWidget.IsValid())
	{
		return;
	}

	const FSlateFontInfo SmallFont = FCoreStyle::GetDefaultFontStyle("Regular", 9);
	const FLinearColor Shadow(0.0f, 0.0f, 0.0f, 1.0f);

	// Initialize brushes.
	LeftPreviewBrush = FSlateBrush();
	LeftPreviewBrush.ImageSize = FVector2D(PreviewDisplayWidth, PreviewDisplayHeight);
	LeftPreviewBrush.DrawAs = ESlateBrushDrawType::Image;
	if (LeftPreviewTarget)
	{
		LeftPreviewBrush.SetResourceObject(LeftPreviewTarget);
	}

	RightPreviewBrush = FSlateBrush();
	RightPreviewBrush.ImageSize = FVector2D(PreviewDisplayWidth, PreviewDisplayHeight);
	RightPreviewBrush.DrawAs = ESlateBrushDrawType::Image;
	if (RightPreviewTarget)
	{
		RightPreviewBrush.SetResourceObject(RightPreviewTarget);
	}

	const bool bLeftVisible = LeftPreviewLevel < 3;
	const bool bRightVisible = RightPreviewLevel < 3;

	SAssignNew(PreviewOverlayWidget, SOverlay)
	// Left preview — left side, upper area.
	+ SOverlay::Slot()
	.HAlign(HAlign_Left)
	.VAlign(VAlign_Top)
	.Padding(FMargin(10.0f, 250.0f, 0.0f, 0.0f))
	[
		SNew(SVerticalBox)
		.Visibility_Lambda([this]() { return LeftPreviewLevel < 3 ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.6f))
			.Padding(FMargin(2.0f))
			[
				SNew(SBox)
				.WidthOverride(PreviewDisplayWidth)
				.HeightOverride(PreviewDisplayHeight)
				[
					SAssignNew(LeftPreviewImage, SImage)
					.Image(&LeftPreviewBrush)
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 2.0f, 0.0f, 0.0f)
		[
			SAssignNew(LeftPreviewLabel, STextBlock)
			.Font(SmallFont)
			.ColorAndOpacity(FSlateColor(FLinearColor(0.8f, 0.8f, 0.8f, 1.0f)))
			.ShadowColorAndOpacity(Shadow)
			.ShadowOffset(FVector2D(1.0f, 1.0f))
			.Text(FText::FromString(FString::Printf(TEXT("Left [1] %s"), PreviewLevels[LeftPreviewLevel].Label)))
		]
	]
	// Right preview — right side, upper area.
	+ SOverlay::Slot()
	.HAlign(HAlign_Right)
	.VAlign(VAlign_Top)
	.Padding(FMargin(0.0f, 250.0f, 10.0f, 0.0f))
	[
		SNew(SVerticalBox)
		.Visibility_Lambda([this]() { return RightPreviewLevel < 3 ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.6f))
			.Padding(FMargin(2.0f))
			[
				SNew(SBox)
				.WidthOverride(PreviewDisplayWidth)
				.HeightOverride(PreviewDisplayHeight)
				[
					SAssignNew(RightPreviewImage, SImage)
					.Image(&RightPreviewBrush)
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 2.0f, 0.0f, 0.0f)
		[
			SAssignNew(RightPreviewLabel, STextBlock)
			.Font(SmallFont)
			.ColorAndOpacity(FSlateColor(FLinearColor(0.8f, 0.8f, 0.8f, 1.0f)))
			.ShadowColorAndOpacity(Shadow)
			.ShadowOffset(FVector2D(1.0f, 1.0f))
			.Text(FText::FromString(FString::Printf(TEXT("Right [2] %s"), PreviewLevels[RightPreviewLevel].Label)))
		]
	];

	GEngine->GameViewport->AddViewportWidgetContent(PreviewOverlayWidget.ToSharedRef(), 50);
}

void UGo2RecordingControlSubsystem::RemovePreviewOverlay()
{
	if (GEngine && GEngine->GameViewport && PreviewOverlayWidget.IsValid())
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(PreviewOverlayWidget.ToSharedRef());
	}

	PreviewOverlayWidget.Reset();
	LeftPreviewImage.Reset();
	RightPreviewImage.Reset();
	LeftPreviewLabel.Reset();
	RightPreviewLabel.Reset();
}

void UGo2RecordingControlSubsystem::EnsurePreviewCaptures()
{
	AUeSimGo2Character* Character = GetControlledCharacter();
	if (!Character)
	{
		return;
	}

	// Create left preview capture if not yet created.
	if (!LeftPreviewCapture)
	{
		UCameraComponent* LeftCamera = Character->GetLeftCamera();
		if (LeftCamera)
		{
			const FPreviewResolution& Res = PreviewLevels[LeftPreviewLevel];

			LeftPreviewTarget = NewObject<UTextureRenderTarget2D>(Character, TEXT("LeftPreviewRT"));
			LeftPreviewTarget->ClearColor = FLinearColor::Black;
			LeftPreviewTarget->RenderTargetFormat = RTF_RGBA8;
			LeftPreviewTarget->InitAutoFormat(Res.Width > 0 ? Res.Width : 160, Res.Height > 0 ? Res.Height : 120);
			LeftPreviewTarget->UpdateResourceImmediate(true);

			LeftPreviewCapture = NewObject<USceneCaptureComponent2D>(Character, TEXT("LeftPreviewCapture"));
			LeftPreviewCapture->SetupAttachment(LeftCamera);
			LeftPreviewCapture->RegisterComponent();
			LeftPreviewCapture->AttachToComponent(LeftCamera, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
			LeftPreviewCapture->SetRelativeLocation(FVector::ZeroVector);
			LeftPreviewCapture->SetRelativeRotation(FRotator::ZeroRotator);
			LeftPreviewCapture->TextureTarget = LeftPreviewTarget;
			LeftPreviewCapture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
			LeftPreviewCapture->bCaptureEveryFrame = (LeftPreviewLevel < 3);
			LeftPreviewCapture->bCaptureOnMovement = false;
			LeftPreviewCapture->FOVAngle = LeftCamera->FieldOfView;
			LeftPreviewCapture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_RenderScenePrimitives;

			LeftPreviewBrush.SetResourceObject(LeftPreviewTarget);
		}
	}

	// Create right preview capture if not yet created.
	if (!RightPreviewCapture)
	{
		UCameraComponent* RightCamera = Character->GetRightCamera();
		if (RightCamera)
		{
			const FPreviewResolution& Res = PreviewLevels[RightPreviewLevel];

			RightPreviewTarget = NewObject<UTextureRenderTarget2D>(Character, TEXT("RightPreviewRT"));
			RightPreviewTarget->ClearColor = FLinearColor::Black;
			RightPreviewTarget->RenderTargetFormat = RTF_RGBA8;
			RightPreviewTarget->InitAutoFormat(Res.Width > 0 ? Res.Width : 160, Res.Height > 0 ? Res.Height : 120);
			RightPreviewTarget->UpdateResourceImmediate(true);

			RightPreviewCapture = NewObject<USceneCaptureComponent2D>(Character, TEXT("RightPreviewCapture"));
			RightPreviewCapture->SetupAttachment(RightCamera);
			RightPreviewCapture->RegisterComponent();
			RightPreviewCapture->AttachToComponent(RightCamera, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
			RightPreviewCapture->SetRelativeLocation(FVector::ZeroVector);
			RightPreviewCapture->SetRelativeRotation(FRotator::ZeroRotator);
			RightPreviewCapture->TextureTarget = RightPreviewTarget;
			RightPreviewCapture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
			RightPreviewCapture->bCaptureEveryFrame = (RightPreviewLevel < 3);
			RightPreviewCapture->bCaptureOnMovement = false;
			RightPreviewCapture->FOVAngle = RightCamera->FieldOfView;
			RightPreviewCapture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_RenderScenePrimitives;

			RightPreviewBrush.SetResourceObject(RightPreviewTarget);
		}
	}

	// Keep FOV in sync with camera.
	if (LeftPreviewCapture)
	{
		if (UCameraComponent* LeftCamera = Character->GetLeftCamera())
		{
			LeftPreviewCapture->FOVAngle = LeftCamera->FieldOfView;
		}
	}
	if (RightPreviewCapture)
	{
		if (UCameraComponent* RightCamera = Character->GetRightCamera())
		{
			RightPreviewCapture->FOVAngle = RightCamera->FieldOfView;
		}
	}
}

void UGo2RecordingControlSubsystem::UpdatePreviewCapture(bool bIsLeft, int32 Level)
{
	USceneCaptureComponent2D* Capture = bIsLeft ? LeftPreviewCapture.Get() : RightPreviewCapture.Get();
	UTextureRenderTarget2D* Target = bIsLeft ? LeftPreviewTarget.Get() : RightPreviewTarget.Get();
	FSlateBrush& Brush = bIsLeft ? LeftPreviewBrush : RightPreviewBrush;
	TSharedPtr<STextBlock>& Label = bIsLeft ? LeftPreviewLabel : RightPreviewLabel;

	const FPreviewResolution& Res = PreviewLevels[Level];
	const bool bVisible = Level < 3;

	if (Capture)
	{
		Capture->bCaptureEveryFrame = bVisible;
	}

	// Resize render target if switching between resolution levels.
	if (bVisible && Target && Capture)
	{
		Target->InitAutoFormat(Res.Width, Res.Height);
		Target->UpdateResourceImmediate(true);
		Capture->TextureTarget = Target;
		Brush.SetResourceObject(Target);
		Brush.ImageSize = FVector2D(PreviewDisplayWidth, PreviewDisplayHeight);
	}

	// Update label.
	if (Label.IsValid())
	{
		const TCHAR* Side = bIsLeft ? TEXT("Left [1]") : TEXT("Right [2]");
		Label->SetText(FText::FromString(FString::Printf(TEXT("%s %s"), Side, Res.Label)));
	}
}

void UGo2RecordingControlSubsystem::CleanupPreviewCaptures()
{
	if (LeftPreviewCapture)
	{
		LeftPreviewCapture->DestroyComponent();
		LeftPreviewCapture = nullptr;
	}
	if (RightPreviewCapture)
	{
		RightPreviewCapture->DestroyComponent();
		RightPreviewCapture = nullptr;
	}

	LeftPreviewBrush.SetResourceObject(nullptr);
	RightPreviewBrush.SetResourceObject(nullptr);
	LeftPreviewTarget = nullptr;
	RightPreviewTarget = nullptr;
}

void UGo2RecordingControlSubsystem::UpdateUIState()
{
	AUeSimGo2Character* Character = GetControlledCharacter();

	if (CoordTextBlock.IsValid())
	{
		if (Character)
		{
			const FVector RelativeLocation = Character->GetActorLocation() - InitialLocation;
			CoordTextBlock->SetText(FText::FromString(FString::Printf(TEXT("X: %.1f  Y: %.1f  Z: %.1f"), RelativeLocation.X, RelativeLocation.Y, RelativeLocation.Z)));
		}
		else
		{
			CoordTextBlock->SetText(FText::FromString(TEXT("X: --  Y: --  Z: --")));
		}
	}

	if (StatusTextBlock.IsValid())
	{
		if (bIsRecording)
		{
			StatusTextBlock->SetText(FText::FromString(TEXT("* REC *")));
			StatusTextBlock->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.15f, 0.15f, 1.0f)));
		}
		else
		{
			StatusTextBlock->SetText(FText::FromString(TEXT("[ IDLE ]")));
			StatusTextBlock->SetColorAndOpacity(FSlateColor(FLinearColor(0.6f, 0.6f, 0.6f, 1.0f)));
		}
	}

	if (TimerTextBlock.IsValid())
	{
		if (bIsRecording)
		{
			const int32 TotalSeconds = FMath::FloorToInt(ElapsedRecordTime);
			TimerTextBlock->SetText(FText::FromString(FString::Printf(TEXT("%02d:%02d"), TotalSeconds / 60, TotalSeconds % 60)));
		}
		else if (!SessionDirectory.IsEmpty())
		{
			TimerTextBlock->SetText(FText::FromString(TEXT("Saved: ") + FPaths::GetCleanFilename(SessionDirectory)));
		}
		else
		{
			TimerTextBlock->SetText(FText::GetEmpty());
		}
	}

	if (VideoStatusLabel.IsValid())
	{
		if (bIsRecording)
		{
			const int32 TotalSeconds = FMath::FloorToInt(ElapsedRecordTime);
			VideoStatusLabel->SetText(FText::FromString(FString::Printf(TEXT("Video: REC %02d:%02d"), TotalSeconds / 60, TotalSeconds % 60)));
			VideoStatusLabel->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.2f, 0.2f, 1.0f)));
		}
		else
		{
			VideoStatusLabel->SetText(FText::FromString(TEXT("Video: IDLE")));
			VideoStatusLabel->SetColorAndOpacity(FSlateColor(FLinearColor(0.6f, 0.6f, 0.6f, 1.0f)));
		}
	}

	if (TaskStatusLabel.IsValid())
	{
		if (bIsTaskRecording)
		{
			const int32 TotalSeconds = FMath::FloorToInt(TaskElapsedTime);
			TaskStatusLabel->SetText(FText::FromString(FString::Printf(TEXT("Task: REC %02d:%02d"), TotalSeconds / 60, TotalSeconds % 60)));
			TaskStatusLabel->SetColorAndOpacity(FSlateColor(FLinearColor(0.2f, 0.8f, 0.2f, 1.0f)));
		}
		else
		{
			TaskStatusLabel->SetText(FText::FromString(TEXT("Task: IDLE")));
			TaskStatusLabel->SetColorAndOpacity(FSlateColor(FLinearColor(0.6f, 0.6f, 0.6f, 1.0f)));
		}
	}

	if (SplitCountLabel.IsValid())
	{
		if (bIsTaskRecording && TaskSplitFrames.Num() > 0)
		{
			SplitCountLabel->SetText(FText::FromString(FString::Printf(TEXT("[L] Splits: %d"), TaskSplitFrames.Num())));
			SplitCountLabel->SetColorAndOpacity(FSlateColor(FLinearColor(0.2f, 0.9f, 0.5f, 1.0f)));
		}
		else
		{
			SplitCountLabel->SetText(FText::GetEmpty());
		}
	}
}

void UGo2RecordingControlSubsystem::UpdateSettingsUI()
{
	if (FpsTextBlock.IsValid())
	{
		FpsTextBlock->SetText(FText::FromString(FString::FromInt(CaptureFps)));
	}

	if (ResolutionTextBlock.IsValid())
	{
		ResolutionTextBlock->SetText(FText::FromString(FString::Printf(TEXT("%dx%d"), CaptureWidth, CaptureHeight)));
	}
}

void UGo2RecordingControlSubsystem::ShowSubtaskNamingDialog()
{
	if (!GEngine || !GEngine->GameViewport)
	{
		return;
	}

	bDialogOpen = true;

	if (APlayerController* PlayerController = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
	{
		PlayerController->SetInputMode(FInputModeUIOnly());
		PlayerController->SetShowMouseCursor(true);
	}

	TArray<int32> Bounds;
	Bounds.Add(TaskStartFrame);
	Bounds.Append(TaskSplitFrames);
	if (bDialogIsFinal)
	{
		Bounds.Add(DialogEndFrame);
	}

	const int32 SegmentCount = FMath::Max(1, Bounds.Num() - 1);
	SubtaskTextBoxes.Empty();

	const FSlateFontInfo NormalFont = FCoreStyle::GetDefaultFontStyle("Regular", 13);
	const FSlateFontInfo SmallFont = FCoreStyle::GetDefaultFontStyle("Regular", 11);

	TSharedPtr<SScrollBox> ScrollBox;
	SAssignNew(ScrollBox, SScrollBox);

	for (int32 SegmentIndex = 0; SegmentIndex < SegmentCount; ++SegmentIndex)
	{
		const int32 StartFrame = Bounds[SegmentIndex];
		const int32 EndFrame = Bounds[SegmentIndex + 1];
		const FString Label = FString::Printf(TEXT("Subtask %d  (frame %06d -> %06d)"), SegmentIndex, StartFrame, EndFrame);
		const FString ExistingName = SubtaskNames.IsValidIndex(SegmentIndex) ? SubtaskNames[SegmentIndex] : TEXT("");

		TSharedPtr<SEditableTextBox> TextBox;
		SAssignNew(TextBox, SEditableTextBox)
			.Text(FText::FromString(ExistingName))
			.HintText(FText::FromString(TEXT("Enter subtask name...")))
			.Font(NormalFont);
		SubtaskTextBoxes.Add(TextBox);

		ScrollBox->AddSlot().Padding(FMargin(0.0f, 4.0f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock)
				.Font(SmallFont)
				.ColorAndOpacity(FSlateColor(FLinearColor(0.7f, 0.85f, 1.0f)))
				.Text(FText::FromString(Label))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 0.0f)
			[
				TextBox.ToSharedRef()
			]
		];
	}

	SAssignNew(DialogOverlayWidget, SOverlay)
	+ SOverlay::Slot()
	[
		SNew(SBorder)
		.BorderBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.75f))
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
	]
	+ SOverlay::Slot()
	.HAlign(HAlign_Center)
	.VAlign(VAlign_Center)
	[
		SNew(SBox)
		.WidthOverride(520.0f)
		.MaxDesiredHeight(480.0f)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("ToolPanel.GroupBorder"))
			.Padding(FMargin(16.0f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
				[
					SNew(STextBlock)
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 15))
					.Text(FText::FromString(TEXT("Name Your Subtasks")))
				]
				+ SVerticalBox::Slot().FillHeight(1.0f)
				[
					ScrollBox.ToSharedRef()
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 12.0f, 0.0f, 0.0f)
				.HAlign(HAlign_Right)
				[
					SNew(SButton)
					.OnClicked_UObject(this, &UGo2RecordingControlSubsystem::OnSubtaskDialogConfirm)
					[
						SNew(STextBlock)
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 13))
						.Text(FText::FromString(TEXT("  Confirm  ")))
					]
				]
			]
		]
	];

	GEngine->GameViewport->AddViewportWidgetContent(DialogOverlayWidget.ToSharedRef(), 200);

	if (SubtaskTextBoxes.Num() > 0 && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetKeyboardFocus(SubtaskTextBoxes[0], EFocusCause::SetDirectly);
	}
}

void UGo2RecordingControlSubsystem::CloseSubtaskDialog()
{
	if (GEngine && GEngine->GameViewport && DialogOverlayWidget.IsValid())
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(DialogOverlayWidget.ToSharedRef());
	}

	DialogOverlayWidget.Reset();
	SubtaskTextBoxes.Empty();
	bDialogOpen = false;
	bDialogIsFinal = false;

	UGameplayStatics::SetGamePaused(GetWorld(), false);

	if (APlayerController* PlayerController = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
	{
		PlayerController->SetInputMode(FInputModeGameOnly());
		PlayerController->SetShowMouseCursor(false);
	}
}

void UGo2RecordingControlSubsystem::SaveTaskInfo()
{
	if (SessionDirectory.IsEmpty())
	{
		return;
	}

	TArray<int32> Bounds;
	Bounds.Add(TaskStartFrame);
	Bounds.Append(TaskSplitFrames);
	Bounds.Add(DialogEndFrame);

	FString Content = TEXT("sep=,\nsubtask_index,start_frame,end_frame,name\n");
	const int32 SegmentCount = FMath::Max(1, Bounds.Num() - 1);
	for (int32 SegmentIndex = 0; SegmentIndex < SegmentCount; ++SegmentIndex)
	{
		const int32 StartFrame = Bounds[SegmentIndex];
		const int32 EndFrame = Bounds[SegmentIndex + 1];
		const FString Name = SubtaskNames.IsValidIndex(SegmentIndex) ? SubtaskNames[SegmentIndex] : TEXT("");
		Content += FString::Printf(TEXT("%d,%06d,%06d,%s\n"), SegmentIndex, StartFrame, EndFrame, *Name);
	}

	FFileHelper::SaveStringToFile(Content, *(SessionDirectory / TEXT("task_info.csv")));
}

AUeSimGo2Character* UGo2RecordingControlSubsystem::GetControlledCharacter() const
{
	if (UWorld* World = GetWorld())
	{
		if (APlayerController* PlayerController = World->GetFirstPlayerController())
		{
			return Cast<AUeSimGo2Character>(PlayerController->GetPawn());
		}
	}

	return nullptr;
}

UGo2EpisodeRecorderComponent* UGo2RecordingControlSubsystem::GetRecorderComponent() const
{
	if (AUeSimGo2Character* Character = GetControlledCharacter())
	{
		return Character->FindComponentByClass<UGo2EpisodeRecorderComponent>();
	}

	return nullptr;
}

bool UGo2RecordingControlSubsystem::StartEpisodeRecordingInternal()
{
	AUeSimGo2Character* Character = GetControlledCharacter();
	UGo2EpisodeRecorderComponent* Recorder = GetRecorderComponent();
	if (!Character || !Recorder)
	{
		return false;
	}

	SessionDirectory.Reset();
	Recorder->ApplyCaptureSettings(CaptureFps, CaptureWidth, CaptureHeight);
	InitialLocation = Character->GetActorLocation();

	if (!Character->StartEpisodeRecording())
	{
		return false;
	}

	bIsRecording = true;
	ElapsedRecordTime = 0.0f;
	SessionDirectory = Recorder->GetRecordingOutputDirectory();
	return true;
}

void UGo2RecordingControlSubsystem::StopEpisodeRecordingInternal()
{
	if (!bIsRecording)
	{
		return;
	}

	UGo2EpisodeRecorderComponent* Recorder = GetRecorderComponent();
	if (AUeSimGo2Character* Character = GetControlledCharacter())
	{
		Character->StopEpisodeRecording();
	}

	if (Recorder)
	{
		SessionDirectory = Recorder->GetRecordingOutputDirectory();
	}

	bIsRecording = false;
	ElapsedRecordTime = 0.0f;
}

int32 UGo2RecordingControlSubsystem::GetRecorderFrameIndex() const
{
	if (UGo2EpisodeRecorderComponent* Recorder = GetRecorderComponent())
	{
		return static_cast<int32>(Recorder->GetCurrentFrameIndex());
	}

	return 0;
}
