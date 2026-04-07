#include "Recording/Go2RgbVideoWriter.h"

#if PLATFORM_MAC

#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#import <Foundation/Foundation.h>
#include <dispatch/dispatch.h>

struct FGo2RgbVideoWriterImpl
{
	AVAssetWriter* Writer = nil;
	AVAssetWriterInput* Input = nil;
	AVAssetWriterInputPixelBufferAdaptor* Adaptor = nil;
	int32 Width = 0;
	int32 Height = 0;
	int32 FramesPerSecond = 30;
	bool bStarted = false;
	bool bInitialized = false;
};

namespace
{
	bool CopyPixelsToBuffer(const TArray<FColor>& BgraPixels, CVPixelBufferRef PixelBuffer, int32 Width, int32 Height)
	{
		if (!PixelBuffer || BgraPixels.Num() != Width * Height)
		{
			return false;
		}

		CVPixelBufferLockBaseAddress(PixelBuffer, 0);
		uint8* Destination = static_cast<uint8*>(CVPixelBufferGetBaseAddress(PixelBuffer));
		const size_t BytesPerRow = CVPixelBufferGetBytesPerRow(PixelBuffer);
		const size_t SourceBytesPerRow = static_cast<size_t>(Width) * sizeof(FColor);

		for (int32 RowIndex = 0; RowIndex < Height; ++RowIndex)
		{
			const uint8* SourceRow = reinterpret_cast<const uint8*>(BgraPixels.GetData() + (RowIndex * Width));
			FMemory::Memcpy(Destination + (RowIndex * BytesPerRow), SourceRow, SourceBytesPerRow);
		}

		CVPixelBufferUnlockBaseAddress(PixelBuffer, 0);
		return true;
	}
}

FGo2RgbVideoWriter::FGo2RgbVideoWriter()
	: Impl(new FGo2RgbVideoWriterImpl())
{
}

FGo2RgbVideoWriter::~FGo2RgbVideoWriter()
{
	Finalize();
	delete static_cast<FGo2RgbVideoWriterImpl*>(Impl);
	Impl = nullptr;
}

bool FGo2RgbVideoWriter::Initialize(const FString& OutputPath, int32 Width, int32 Height, int32 FramesPerSecond)
{
	FGo2RgbVideoWriterImpl* State = static_cast<FGo2RgbVideoWriterImpl*>(Impl);
	if (!State || State->bInitialized)
	{
		return State && State->bInitialized;
	}

	@autoreleasepool
	{
		NSError* Error = nil;
		NSString* NsOutputPath = [NSString stringWithUTF8String:TCHAR_TO_UTF8(*OutputPath)];
		NSURL* OutputUrl = [NSURL fileURLWithPath:NsOutputPath];
		[[NSFileManager defaultManager] removeItemAtURL:OutputUrl error:nil];

		State->Writer = [[AVAssetWriter alloc] initWithURL:OutputUrl fileType:AVFileTypeMPEG4 error:&Error];
		if (Error || !State->Writer)
		{
			UE_LOG(LogTemp, Error, TEXT("Failed to create AVAssetWriter for %s"), *OutputPath);
			return false;
		}

		NSDictionary* CompressionProperties =
		@{
			AVVideoAverageBitRateKey: @(FMath::Max(Width * Height * 4, 1)),
			AVVideoProfileLevelKey: AVVideoProfileLevelH264HighAutoLevel
		};

		NSDictionary* VideoSettings =
		@{
			AVVideoCodecKey: AVVideoCodecTypeH264,
			AVVideoWidthKey: @(Width),
			AVVideoHeightKey: @(Height),
			AVVideoCompressionPropertiesKey: CompressionProperties
		};

		State->Input = [[AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeVideo outputSettings:VideoSettings] retain];
		State->Input.expectsMediaDataInRealTime = NO;

		NSDictionary* PixelBufferAttributes =
		@{
			(id)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA),
			(id)kCVPixelBufferWidthKey: @(Width),
			(id)kCVPixelBufferHeightKey: @(Height),
			(id)kCVPixelBufferCGImageCompatibilityKey: @YES,
			(id)kCVPixelBufferCGBitmapContextCompatibilityKey: @YES
		};

		State->Adaptor = [[AVAssetWriterInputPixelBufferAdaptor assetWriterInputPixelBufferAdaptorWithAssetWriterInput:State->Input sourcePixelBufferAttributes:PixelBufferAttributes] retain];

		if (![State->Writer canAddInput:State->Input])
		{
			UE_LOG(LogTemp, Error, TEXT("AVAssetWriter cannot add input for %s"), *OutputPath);
			return false;
		}

		[State->Writer addInput:State->Input];
		State->Width = Width;
		State->Height = Height;
		State->FramesPerSecond = FMath::Max(FramesPerSecond, 1);
		State->bInitialized = true;
		return true;
	}
}

bool FGo2RgbVideoWriter::WriteFrame(const TArray<FColor>& BgraPixels, int64 FrameIndex)
{
	FGo2RgbVideoWriterImpl* State = static_cast<FGo2RgbVideoWriterImpl*>(Impl);
	if (!State || !State->bInitialized)
	{
		return false;
	}

	@autoreleasepool
	{
		if (!State->bStarted)
		{
			if (![State->Writer startWriting])
			{
				UE_LOG(LogTemp, Error, TEXT("AVAssetWriter failed to start writing."));
				return false;
			}

			[State->Writer startSessionAtSourceTime:kCMTimeZero];
			State->bStarted = true;
		}

		if (!State->Input.readyForMoreMediaData)
		{
			return false;
		}

		CVPixelBufferRef PixelBuffer = nullptr;
		CVReturn PixelBufferResult = kCVReturnError;
		if (State->Adaptor.pixelBufferPool)
		{
			PixelBufferResult = CVPixelBufferPoolCreatePixelBuffer(kCFAllocatorDefault, State->Adaptor.pixelBufferPool, &PixelBuffer);
		}
		if (PixelBufferResult != kCVReturnSuccess || PixelBuffer == nullptr)
		{
			PixelBufferResult = CVPixelBufferCreate(kCFAllocatorDefault, State->Width, State->Height, kCVPixelFormatType_32BGRA, nullptr, &PixelBuffer);
		}

		if (PixelBufferResult != kCVReturnSuccess || PixelBuffer == nullptr)
		{
			UE_LOG(LogTemp, Error, TEXT("Failed to create pixel buffer for RGB video frame."));
			return false;
		}

		const bool bCopied = CopyPixelsToBuffer(BgraPixels, PixelBuffer, State->Width, State->Height);
		if (!bCopied)
		{
			CVPixelBufferRelease(PixelBuffer);
			return false;
		}

		const CMTime PresentationTime = CMTimeMake(FrameIndex, State->FramesPerSecond);
		const bool bAppended = [State->Adaptor appendPixelBuffer:PixelBuffer withPresentationTime:PresentationTime];
		CVPixelBufferRelease(PixelBuffer);

		if (!bAppended)
		{
			UE_LOG(LogTemp, Error, TEXT("Failed to append RGB video frame %lld."), FrameIndex);
		}

		return bAppended;
	}
}

void FGo2RgbVideoWriter::Finalize()
{
	FGo2RgbVideoWriterImpl* State = static_cast<FGo2RgbVideoWriterImpl*>(Impl);
	if (!State || !State->bInitialized)
	{
		return;
	}

	@autoreleasepool
	{
		if (State->Input)
		{
			[State->Input markAsFinished];
		}

		if (State->Writer && State->bStarted)
		{
			dispatch_semaphore_t Semaphore = dispatch_semaphore_create(0);
			[State->Writer finishWritingWithCompletionHandler:^
			{
				dispatch_semaphore_signal(Semaphore);
			}];
			dispatch_semaphore_wait(Semaphore, DISPATCH_TIME_FOREVER);
		}
		else if (State->Writer)
		{
			[State->Writer cancelWriting];
		}

		[State->Adaptor release];
		[State->Input release];
		[State->Writer release];

		State->Adaptor = nil;
		State->Input = nil;
		State->Writer = nil;
		State->bStarted = false;
		State->bInitialized = false;
	}
}

bool FGo2RgbVideoWriter::IsInitialized() const
{
	const FGo2RgbVideoWriterImpl* State = static_cast<const FGo2RgbVideoWriterImpl*>(Impl);
	return State && State->bInitialized;
}

#else

FGo2RgbVideoWriter::FGo2RgbVideoWriter()
	: Impl(nullptr)
{
}

FGo2RgbVideoWriter::~FGo2RgbVideoWriter() = default;
bool FGo2RgbVideoWriter::Initialize(const FString&, int32, int32, int32) { return false; }
bool FGo2RgbVideoWriter::WriteFrame(const TArray<FColor>&, int64) { return false; }
void FGo2RgbVideoWriter::Finalize() {}
bool FGo2RgbVideoWriter::IsInitialized() const { return false; }

#endif
