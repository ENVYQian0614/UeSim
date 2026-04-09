#include "Recording/Go2EpisodeRecorderComponent.h"

#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Recording/Go2DatasetRecorderSubsystem.h"
#include "Recording/Go2RawEpisodeWriter.h"
#include "Serialization/JsonTypes.h"
#include "UeSimGo2Character.h"

namespace
{
	constexpr TCHAR FrontCameraName[] = TEXT("front");
	constexpr TCHAR RearCameraName[] = TEXT("rear");
	constexpr TCHAR LeftCameraName[] = TEXT("left");
	constexpr TCHAR RightCameraName[] = TEXT("right");

	TArray<FString> GetCameraNames()
	{
		return {FrontCameraName, RearCameraName, LeftCameraName, RightCameraName};
	}

	UCameraComponent* ResolveSourceCamera(AUeSimGo2Character* Character, const FString& CameraName)
	{
		if (CameraName == FrontCameraName) return Character->GetFrontCamera();
		if (CameraName == RearCameraName) return Character->GetRearCamera();
		if (CameraName == LeftCameraName) return Character->GetLeftCamera();
		if (CameraName == RightCameraName) return Character->GetRightCamera();
		return nullptr;
	}
}

UGo2EpisodeRecorderComponent::UGo2EpisodeRecorderComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UGo2EpisodeRecorderComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopRecording();
	ResetCaptureSetup();
	Super::EndPlay(EndPlayReason);
}

void UGo2EpisodeRecorderComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bRecording)
	{
		return;
	}

	SampleAccumulator += DeltaTime;
	const float SampleInterval = GetSampleInterval();
	if (SampleAccumulator >= SampleInterval)
	{
		CaptureSample();
		SampleAccumulator = 0.0f;
	}
}

bool UGo2EpisodeRecorderComponent::StartRecording(const FString& InSceneDescription)
{
	if (bRecording)
	{
		return true;
	}

	OutputDirectory.Reset();

	AUeSimGo2Character* Character = GetGo2Character();
	if (!Character || !GetWorld())
	{
		return false;
	}

	ResetCaptureSetup();

	UGameInstance* GameInstance = GetWorld()->GetGameInstance();
	UGo2DatasetRecorderSubsystem* RecorderSubsystem = GameInstance ? GameInstance->GetSubsystem<UGo2DatasetRecorderSubsystem>() : nullptr;
	if (!RecorderSubsystem || !EnsureCaptureSetup())
	{
		return false;
	}

	SceneDescription = InSceneDescription.IsEmpty() ? DefaultSceneDescription : InSceneDescription;
	EpisodeIndex = RecorderSubsystem->ReserveEpisodeIndex(SceneDescription);

	RawWriter = MakeUnique<FGo2RawEpisodeWriter>();
	FGo2EpisodeWriterConfig Config;
	Config.OutputDirectory = RecorderSubsystem->BuildEpisodeDirectory(SceneDescription, EpisodeIndex);
	Config.SceneDescription = SceneDescription;
	Config.EpisodeIndex = EpisodeIndex;
	Config.CaptureWidth = CaptureWidth;
	Config.CaptureHeight = CaptureHeight;
	Config.FramesPerSecond = GetFramesPerSecond();
	Config.CameraNames = GetCameraNames();
	OutputDirectory = Config.OutputDirectory;
	if (!RawWriter->Initialize(Config))
	{
		OutputDirectory.Reset();
		RawWriter.Reset();
		return false;
	}

	FrameIndex = 0;
	SampleAccumulator = 0.0f;
	bPreviousFalling = Character->GetCharacterMovement() && Character->GetCharacterMovement()->IsFalling();
	PreviousViewMode = GetViewModeString();
	bRecording = true;
	AppendEvent(TEXT("episode_started"));
	return true;
}

void UGo2EpisodeRecorderComponent::StopRecording()
{
	if (!bRecording)
	{
		return;
	}

	AppendEvent(TEXT("episode_stopped"));
	if (RawWriter)
	{
		RawWriter->WriteEpisodeMeta(BuildEpisodeMeta());
		RawWriter->Finalize();
		RawWriter.Reset();
	}

	bRecording = false;
	EpisodeIndex = INDEX_NONE;
	SceneDescription.Reset();
}

bool UGo2EpisodeRecorderComponent::IsRecording() const
{
	return bRecording;
}

void UGo2EpisodeRecorderComponent::ApplyCaptureSettings(int32 InFramesPerSecond, int32 InCaptureWidth, int32 InCaptureHeight)
{
	SampleRateHz = FMath::Max(InFramesPerSecond, 1);
	CaptureWidth = FMath::Max(InCaptureWidth, 1);
	CaptureHeight = FMath::Max(InCaptureHeight, 1);
}

int64 UGo2EpisodeRecorderComponent::GetCurrentFrameIndex() const
{
	return FrameIndex;
}

FString UGo2EpisodeRecorderComponent::GetRecordingOutputDirectory() const
{
	return OutputDirectory;
}

void UGo2EpisodeRecorderComponent::DiscardRecording()
{
	if (!bRecording && OutputDirectory.IsEmpty())
	{
		return;
	}

	if (RawWriter)
	{
		RawWriter->Finalize();
		RawWriter.Reset();
	}

	const FString DirectoryToDelete = OutputDirectory;
	OutputDirectory.Reset();
	bRecording = false;
	SampleAccumulator = 0.0f;
	FrameIndex = 0;
	EpisodeIndex = INDEX_NONE;
	SceneDescription.Reset();
	PreviousViewMode.Reset();
	bPreviousFalling = false;

	if (!DirectoryToDelete.IsEmpty())
	{
		IFileManager::Get().DeleteDirectory(*DirectoryToDelete, false, true);
	}
}

AUeSimGo2Character* UGo2EpisodeRecorderComponent::GetGo2Character() const
{
	return Cast<AUeSimGo2Character>(GetOwner());
}

bool UGo2EpisodeRecorderComponent::EnsureCaptureSetup()
{
	AUeSimGo2Character* Character = GetGo2Character();
	if (!Character)
	{
		return false;
	}

	for (const FString& CameraName : GetCameraNames())
	{
		UCameraComponent* SourceCamera = ResolveSourceCamera(Character, CameraName);
		if (!SourceCamera)
		{
			return false;
		}

		if (bRecordRgb && !RgbCaptures.Contains(CameraName))
		{
			UTextureRenderTarget2D* Target = CreateRenderTarget(FString::Printf(TEXT("Go2RgbTarget_%s"), *CameraName), false);
			USceneCaptureComponent2D* Capture = CreateCaptureComponent(FString::Printf(TEXT("Go2RgbCapture_%s"), *CameraName), SourceCamera, false);
			if (!Target || !Capture)
			{
				return false;
			}

			ConfigureCaptureComponent(Capture, SourceCamera, Target);
			RgbTargets.Add(CameraName, Target);
			RgbCaptures.Add(CameraName, Capture);
		}

		if (bRecordDepth && !DepthCaptures.Contains(CameraName))
		{
			UTextureRenderTarget2D* Target = CreateRenderTarget(FString::Printf(TEXT("Go2DepthTarget_%s"), *CameraName), true);
			USceneCaptureComponent2D* Capture = CreateCaptureComponent(FString::Printf(TEXT("Go2DepthCapture_%s"), *CameraName), SourceCamera, true);
			if (!Target || !Capture)
			{
				return false;
			}

			ConfigureCaptureComponent(Capture, SourceCamera, Target);
			DepthTargets.Add(CameraName, Target);
			DepthCaptures.Add(CameraName, Capture);
		}
	}

	return true;
}

void UGo2EpisodeRecorderComponent::ResetCaptureSetup()
{
	for (TPair<FString, TObjectPtr<USceneCaptureComponent2D>>& Pair : RgbCaptures)
	{
		if (Pair.Value)
		{
			Pair.Value->DestroyComponent();
		}
	}

	for (TPair<FString, TObjectPtr<USceneCaptureComponent2D>>& Pair : DepthCaptures)
	{
		if (Pair.Value)
		{
			Pair.Value->DestroyComponent();
		}
	}

	RgbCaptures.Empty();
	DepthCaptures.Empty();
	RgbTargets.Empty();
	DepthTargets.Empty();
}

void UGo2EpisodeRecorderComponent::ConfigureCaptureComponent(USceneCaptureComponent2D* CaptureComponent, UCameraComponent* SourceCamera, UTextureRenderTarget2D* RenderTarget) const
{
	CaptureComponent->TextureTarget = RenderTarget;
	CaptureComponent->CaptureSource = RenderTarget->RenderTargetFormat == RTF_RGBA8 ? ESceneCaptureSource::SCS_FinalColorLDR : ESceneCaptureSource::SCS_SceneDepth;
	CaptureComponent->bCaptureEveryFrame = false;
	CaptureComponent->bCaptureOnMovement = false;
	CaptureComponent->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_RenderScenePrimitives;
	CaptureComponent->SetRelativeLocation(FVector::ZeroVector);
	CaptureComponent->SetRelativeRotation(FRotator::ZeroRotator);
	CaptureComponent->FOVAngle = SourceCamera->FieldOfView;
}

void UGo2EpisodeRecorderComponent::CaptureSample()
{
	AUeSimGo2Character* Character = GetGo2Character();
	if (!Character || !RawWriter)
	{
		return;
	}

	for (const FString& CameraName : GetCameraNames())
	{
		UCameraComponent* SourceCamera = ResolveSourceCamera(Character, CameraName);
		if (USceneCaptureComponent2D* Capture = RgbCaptures.FindRef(CameraName))
		{
			Capture->FOVAngle = SourceCamera->FieldOfView;
			Capture->CaptureScene();
		}
		if (USceneCaptureComponent2D* Capture = DepthCaptures.FindRef(CameraName))
		{
			Capture->FOVAngle = SourceCamera->FieldOfView;
			Capture->CaptureScene();
		}
	}

	const FString CurrentViewMode = GetViewModeString();
	if (FrameIndex > 0 && CurrentViewMode != PreviousViewMode)
	{
		TSharedPtr<FJsonObject> Payload = MakeShared<FJsonObject>();
		Payload->SetStringField(TEXT("view_mode"), CurrentViewMode);
		AppendEvent(TEXT("view_mode_changed"), Payload);
	}
	PreviousViewMode = CurrentViewMode;

	const bool bIsFalling = Character->GetCharacterMovement() && Character->GetCharacterMovement()->IsFalling();
	if (FrameIndex > 0 && bIsFalling != bPreviousFalling)
	{
		AppendEvent(bIsFalling ? TEXT("jump_started") : TEXT("jump_landed"));
	}
	bPreviousFalling = bIsFalling;

	TSharedRef<FJsonObject> FrameObject = MakeShared<FJsonObject>();
	FrameObject->SetNumberField(TEXT("episode_index"), EpisodeIndex);
	FrameObject->SetNumberField(TEXT("frame_index"), FrameIndex);
	FrameObject->SetNumberField(TEXT("timestamp_wall_sec"), FPlatformTime::Seconds());
	FrameObject->SetNumberField(TEXT("timestamp_sim_sec"), GetWorld()->GetTimeSeconds());
	FrameObject->SetArrayField(TEXT("pose"), BuildPoseArray(Character->GetActorTransform()));
	FrameObject->SetStringField(TEXT("view_mode"), CurrentViewMode);

	for (const FString& CameraName : GetCameraNames())
	{
		if (UCameraComponent* CameraComponent = ResolveSourceCamera(Character, CameraName))
		{
			FrameObject->SetArrayField(FString::Printf(TEXT("camera_pose_%s"), *CameraName), BuildPoseArray(CameraComponent->GetComponentTransform()));
			FrameObject->SetArrayField(FString::Printf(TEXT("K_%s"), *CameraName), BuildIntrinsicArray(CameraComponent));
		}

		if (bRecordRgb)
		{
			if (UTextureRenderTarget2D* RenderTarget = RgbTargets.FindRef(CameraName))
			{
				TArray<FColor> Pixels;
				if (FRenderTarget* RenderTargetResource = RenderTarget->GameThread_GetRenderTargetResource())
				{
					if (RenderTargetResource->ReadPixels(Pixels))
					{
						RawWriter->AppendRgbFrame(CameraName, Pixels, FrameIndex);
					}
				}
			}
		}

		if (bRecordDepth)
		{
			if (UTextureRenderTarget2D* RenderTarget = DepthTargets.FindRef(CameraName))
			{
				TArray<FLinearColor> LinearPixels;
				if (FRenderTarget* RenderTargetResource = RenderTarget->GameThread_GetRenderTargetResource())
				{
					if (RenderTargetResource->ReadLinearColorPixels(LinearPixels))
					{
						TArray<uint16> DepthPixels;
						DepthPixels.Reserve(LinearPixels.Num());
						for (const FLinearColor& Pixel : LinearPixels)
						{
							DepthPixels.Add(static_cast<uint16>(FMath::Clamp(FMath::RoundToInt(Pixel.R), 0, 65535)));
						}
						RawWriter->AppendDepthFrame(CameraName, DepthPixels, CaptureWidth, CaptureHeight, FrameIndex);
					}
				}
			}
		}
	}

	RawWriter->AppendFrame(FrameObject);
	++FrameIndex;
}

void UGo2EpisodeRecorderComponent::AppendEvent(const FString& EventType, const TSharedPtr<FJsonObject>& Payload)
{
	if (!RawWriter)
	{
		return;
	}

	TSharedRef<FJsonObject> EventObject = MakeShared<FJsonObject>();
	EventObject->SetNumberField(TEXT("episode_index"), EpisodeIndex);
	EventObject->SetNumberField(TEXT("frame_index"), FrameIndex);
	EventObject->SetNumberField(TEXT("timestamp_wall_sec"), FPlatformTime::Seconds());
	EventObject->SetNumberField(TEXT("timestamp_sim_sec"), GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
	EventObject->SetStringField(TEXT("event_type"), EventType);
	if (Payload.IsValid())
	{
		EventObject->SetObjectField(TEXT("payload"), Payload);
	}
	RawWriter->AppendEvent(EventObject);
}

TSharedRef<FJsonObject> UGo2EpisodeRecorderComponent::BuildEpisodeMeta() const
{
	TSharedRef<FJsonObject> MetaObject = MakeShared<FJsonObject>();
	MetaObject->SetStringField(TEXT("scene_description"), SceneDescription);
	MetaObject->SetNumberField(TEXT("episode_index"), EpisodeIndex);
	MetaObject->SetStringField(TEXT("map_name"), GetWorld() ? GetWorld()->GetMapName() : FString());
	MetaObject->SetNumberField(TEXT("capture_width"), CaptureWidth);
	MetaObject->SetNumberField(TEXT("capture_height"), CaptureHeight);
	MetaObject->SetNumberField(TEXT("sample_rate_hz"), SampleRateHz);
	MetaObject->SetNumberField(TEXT("frame_count"), FrameIndex);

	if (AUeSimGo2Character* Character = GetGo2Character())
	{
		for (const FString& CameraName : GetCameraNames())
		{
			if (UCameraComponent* CameraComponent = ResolveSourceCamera(Character, CameraName))
			{
				MetaObject->SetArrayField(FString::Printf(TEXT("K_%s"), *CameraName), BuildIntrinsicArray(CameraComponent));
				MetaObject->SetField(FString::Printf(TEXT("sx_%s"), *CameraName), MakeShared<FJsonValueNull>());
				MetaObject->SetField(FString::Printf(TEXT("sy_%s"), *CameraName), MakeShared<FJsonValueNull>());
			}
		}
	}

	return MetaObject;
}

TArray<TSharedPtr<FJsonValue>> UGo2EpisodeRecorderComponent::BuildPoseArray(const FTransform& Transform) const
{
	const FVector Location = Transform.GetLocation();
	const FRotator Rotation = Transform.Rotator();
	TArray<TSharedPtr<FJsonValue>> PoseValues;
	PoseValues.Reserve(6);
	PoseValues.Add(MakeShared<FJsonValueNumber>(Location.X));
	PoseValues.Add(MakeShared<FJsonValueNumber>(Location.Y));
	PoseValues.Add(MakeShared<FJsonValueNumber>(Location.Z));
	PoseValues.Add(MakeShared<FJsonValueNumber>(Rotation.Roll));
	PoseValues.Add(MakeShared<FJsonValueNumber>(Rotation.Pitch));
	PoseValues.Add(MakeShared<FJsonValueNumber>(Rotation.Yaw));
	return PoseValues;
}

TArray<TSharedPtr<FJsonValue>> UGo2EpisodeRecorderComponent::BuildIntrinsicArray(const UCameraComponent* CameraComponent) const
{
	const float HorizontalFovRadians = FMath::DegreesToRadians(CameraComponent ? CameraComponent->FieldOfView : 90.0f);
	const float VerticalFovRadians = 2.0f * FMath::Atan(FMath::Tan(HorizontalFovRadians * 0.5f) * (static_cast<float>(CaptureHeight) / static_cast<float>(CaptureWidth)));
	const double Fx = static_cast<double>(CaptureWidth) / (2.0 * FMath::Tan(HorizontalFovRadians * 0.5f));
	const double Fy = static_cast<double>(CaptureHeight) / (2.0 * FMath::Tan(VerticalFovRadians * 0.5f));
	const double Cx = static_cast<double>(CaptureWidth) * 0.5;
	const double Cy = static_cast<double>(CaptureHeight) * 0.5;

	TArray<TSharedPtr<FJsonValue>> IntrinsicValues;
	IntrinsicValues.Reserve(9);
	IntrinsicValues.Add(MakeShared<FJsonValueNumber>(Fx));
	IntrinsicValues.Add(MakeShared<FJsonValueNumber>(0.0));
	IntrinsicValues.Add(MakeShared<FJsonValueNumber>(Cx));
	IntrinsicValues.Add(MakeShared<FJsonValueNumber>(0.0));
	IntrinsicValues.Add(MakeShared<FJsonValueNumber>(Fy));
	IntrinsicValues.Add(MakeShared<FJsonValueNumber>(Cy));
	IntrinsicValues.Add(MakeShared<FJsonValueNumber>(0.0));
	IntrinsicValues.Add(MakeShared<FJsonValueNumber>(0.0));
	IntrinsicValues.Add(MakeShared<FJsonValueNumber>(1.0));
	return IntrinsicValues;
}

FString UGo2EpisodeRecorderComponent::GetViewModeString() const
{
	if (const AUeSimGo2Character* Character = GetGo2Character())
	{
		return Character->GetViewMode() == EGo2ViewMode::ThirdPerson ? TEXT("third_person") : TEXT("first_person");
	}
	return TEXT("first_person");
}

int32 UGo2EpisodeRecorderComponent::GetFramesPerSecond() const
{
	return FMath::Max(FMath::RoundToInt(SampleRateHz), 1);
}

float UGo2EpisodeRecorderComponent::GetSampleInterval() const
{
	return 1.0f / FMath::Max(SampleRateHz, 1.0f);
}

USceneCaptureComponent2D* UGo2EpisodeRecorderComponent::CreateCaptureComponent(const FString& ComponentName, UCameraComponent* SourceCamera, bool bIsDepth)
{
	USceneCaptureComponent2D* CaptureComponent = NewObject<USceneCaptureComponent2D>(GetOwner(), *ComponentName);
	if (!CaptureComponent)
	{
		return nullptr;
	}

	CaptureComponent->SetupAttachment(SourceCamera);
	CaptureComponent->RegisterComponent();
	CaptureComponent->AttachToComponent(SourceCamera, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	CaptureComponent->SetRelativeLocation(FVector::ZeroVector);
	CaptureComponent->SetRelativeRotation(FRotator::ZeroRotator);
	CaptureComponent->CaptureSource = bIsDepth ? ESceneCaptureSource::SCS_SceneDepth : ESceneCaptureSource::SCS_FinalColorLDR;
	return CaptureComponent;
}

UTextureRenderTarget2D* UGo2EpisodeRecorderComponent::CreateRenderTarget(const FString& AssetName, bool bIsDepth) const
{
	UTextureRenderTarget2D* RenderTarget = NewObject<UTextureRenderTarget2D>(GetOwner(), *AssetName);
	if (!RenderTarget)
	{
		return nullptr;
	}

	RenderTarget->ClearColor = FLinearColor::Black;
	RenderTarget->RenderTargetFormat = bIsDepth ? RTF_RGBA16f : RTF_RGBA8;
	RenderTarget->InitAutoFormat(CaptureWidth, CaptureHeight);
	RenderTarget->UpdateResourceImmediate(true);
	return RenderTarget;
}
