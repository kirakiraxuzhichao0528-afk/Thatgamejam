// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class that : ModuleRules
{
	public that(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate",
			"AudioMixer",
			"Niagara"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { "SlateCore" });

		PublicIncludePaths.AddRange(new string[] {
			"that",
			"that/Echo",
			"that/Variant_Platforming",
			"that/Variant_Platforming/Animation",
			"that/Variant_Combat",
			"that/Variant_Combat/AI",
			"that/Variant_Combat/Animation",
			"that/Variant_Combat/Gameplay",
			"that/Variant_Combat/Interfaces",
			"that/Variant_Combat/UI",
			"that/Variant_SideScrolling",
			"that/Variant_SideScrolling/AI",
			"that/Variant_SideScrolling/Gameplay",
			"that/Variant_SideScrolling/Interfaces",
			"that/Variant_SideScrolling/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
