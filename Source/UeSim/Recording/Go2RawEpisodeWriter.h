#pragma once

#include "CoreMinimal.h"

class FArchive;

struct FGo2EpisodeWriterConfig
{
	FString OutputDirectory;
	FString SceneDescription;
	int32 EpisodeIndex = INDEX_NONE;
	int32 CaptureWidth = 640;
	int32 CaptureHeight = 480;
	int32 FramesPerSecond = 10;
	TArray<FString> CameraNames;
};

class UESIM_API FGo2RawEpisodeWriter
{
public:
	FGo2RawEpisodeWriter();
	~FGo2RawEpisodeWriter();

	bool Initialize(const FGo2EpisodeWriterConfig& InConfig);
	void AppendFrame(const TSharedRef<FJsonObject>& FrameObject);
	void AppendEvent(const TSharedRef<FJsonObject>& EventObject);
	bool AppendRgbFrame(const FString& CameraName, const TArray<FColor>& Pixels, int64 FrameIndex);
	bool AppendDepthFrame(const FString& CameraName, const TArray<uint16>& Pixels, int32 Width, int32 Height, int64 FrameIndex);
	void WriteEpisodeMeta(const TSharedRef<FJsonObject>& MetaObject);
	void Finalize();
	bool IsInitialized() const;

private:
	bool WriteJsonLine(FArchive& Archive, const TSharedRef<FJsonObject>& Object) const;
	FString BuildRgbPngPath(const FString& CameraName, int64 FrameIndex) const;
	FString BuildDepthPngPath(const FString& CameraName, int64 FrameIndex) const;

	FGo2EpisodeWriterConfig Config;
	TUniquePtr<FArchive> FramesArchive;
	TUniquePtr<FArchive> EventsArchive;
	TMap<FString, FString> RgbDirectories;
	TMap<FString, FString> DepthDirectories;
	bool bInitialized = false;
};
