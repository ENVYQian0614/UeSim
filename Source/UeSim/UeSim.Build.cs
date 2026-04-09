// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class UeSim : ModuleRules
{
	public UeSim(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"ImageWrapper",
			"Json",
			"JsonUtilities",
			"Projects",
			"RenderCore",
			"RHI",
			"Slate",
			"SlateCore"
		});

		PrivateIncludePaths.AddRange(new string[]
		{
			"UeSim",
			"UeSim/Player",
			"UeSim/Recording"
		});

		if (Target.Platform == UnrealTargetPlatform.Mac)
		{
			PublicFrameworks.AddRange(new string[]
			{
				"AVFoundation",
				"CoreMedia",
				"CoreVideo",
				"Foundation"
			});
		}

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
