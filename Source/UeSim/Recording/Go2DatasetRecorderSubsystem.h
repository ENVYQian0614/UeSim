#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Go2DatasetRecorderSubsystem.generated.h"

UCLASS()
class UESIM_API UGo2DatasetRecorderSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	FString GetRawRootDirectory() const;
	FString BuildSceneDirectory(const FString& SceneDescription) const;
	FString BuildEpisodeDirectory(const FString& SceneDescription, int32 EpisodeIndex) const;
	int32 ReserveEpisodeIndex(const FString& SceneDescription);

private:
	int32 FindNextEpisodeIndexOnDisk(const FString& SceneDescription) const;

	TMap<FString, int32> NextEpisodeIndexByScene;
};
