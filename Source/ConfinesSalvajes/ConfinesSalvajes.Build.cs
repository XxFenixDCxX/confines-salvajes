// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class ConfinesSalvajes : ModuleRules
{
	public ConfinesSalvajes(ReadOnlyTargetRules Target) : base(Target)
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
			"SlateCore"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });

		PublicIncludePaths.AddRange(new string[] {
			"ConfinesSalvajes",
			"ConfinesSalvajes/Variant_Platforming",
			"ConfinesSalvajes/Variant_Platforming/Animation",
			"ConfinesSalvajes/Variant_Combat",
			"ConfinesSalvajes/Variant_Combat/AI",
			"ConfinesSalvajes/Variant_Combat/Animation",
			"ConfinesSalvajes/Variant_Combat/Gameplay",
			"ConfinesSalvajes/Variant_Combat/Interfaces",
			"ConfinesSalvajes/Variant_Combat/UI",
			"ConfinesSalvajes/Variant_SideScrolling",
			"ConfinesSalvajes/Variant_SideScrolling/AI",
			"ConfinesSalvajes/Variant_SideScrolling/Gameplay",
			"ConfinesSalvajes/Variant_SideScrolling/Interfaces",
			"ConfinesSalvajes/Variant_SideScrolling/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
