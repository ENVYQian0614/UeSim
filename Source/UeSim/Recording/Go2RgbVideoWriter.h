#pragma once

#include "CoreMinimal.h"

class UESIM_API FGo2RgbVideoWriter
{
public:
	FGo2RgbVideoWriter();
	~FGo2RgbVideoWriter();

	bool Initialize(const FString& OutputPath, int32 Width, int32 Height, int32 FramesPerSecond);
	bool WriteFrame(const TArray<FColor>& BgraPixels, int64 FrameIndex);
	void Finalize();
	bool IsInitialized() const;

private:
	void* Impl;
};
