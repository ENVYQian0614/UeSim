#include "Recording/Go2DatasetRecorderSubsystem.h"

#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/Paths.h"

FString UGo2DatasetRecorderSubsystem::GetRawRootDirectory() const
{
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Go2Raw"));
}

FString UGo2DatasetRecorderSubsystem::BuildSceneDirectory(const FString& SceneDescription) const
{
	return FPaths::Combine(GetRawRootDirectory(), SceneDescription);
}

FString UGo2DatasetRecorderSubsystem::BuildEpisodeDirectory(const FString& SceneDescription, int32 EpisodeIndex) const
{
	return FPaths::Combine(BuildSceneDirectory(SceneDescription), FString::Printf(TEXT("episode_%06d"), EpisodeIndex));
}

int32 UGo2DatasetRecorderSubsystem::ReserveEpisodeIndex(const FString& SceneDescription)
{
	const FString EffectiveSceneDescription = SceneDescription.IsEmpty() ? TEXT("scene_description0") : SceneDescription;
	if (!NextEpisodeIndexByScene.Contains(EffectiveSceneDescription))
	{
		NextEpisodeIndexByScene.Add(EffectiveSceneDescription, FindNextEpisodeIndexOnDisk(EffectiveSceneDescription));
	}

	int32& NextEpisodeIndex = NextEpisodeIndexByScene.FindChecked(EffectiveSceneDescription);
	const int32 ReservedIndex = NextEpisodeIndex;
	++NextEpisodeIndex;

	IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
	PlatformFile.CreateDirectoryTree(*BuildEpisodeDirectory(EffectiveSceneDescription, ReservedIndex));

	return ReservedIndex;
}

int32 UGo2DatasetRecorderSubsystem::FindNextEpisodeIndexOnDisk(const FString& SceneDescription) const
{
	TArray<FString> FoundDirectories;
	IFileManager::Get().FindFiles(FoundDirectories, *(BuildSceneDirectory(SceneDescription) / TEXT("episode_*")), false, true);

	int32 MaxEpisodeIndex = -1;
	for (const FString& DirectoryName : FoundDirectories)
	{
		FString IndexString = DirectoryName;
		if (!IndexString.RemoveFromStart(TEXT("episode_")))
		{
			continue;
		}

		MaxEpisodeIndex = FMath::Max(MaxEpisodeIndex, FCString::Atoi(*IndexString));
	}

	return MaxEpisodeIndex + 1;
}
