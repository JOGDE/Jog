// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Vectra : ModuleRules
{
	public Vectra(ReadOnlyTargetRules Target) : base(Target)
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
			"SlateCore", "CoreOnline",
			"NavigationSystem",
			// server browser (sessions): Null subsystem now, Steam / EOS later by config
			"OnlineSubsystem",
			"OnlineSubsystemUtils"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });

		PublicIncludePaths.AddRange(new string[] {
			"Vectra",
			"Vectra/Variant_Horror",
			"Vectra/Variant_Horror/UI",
			"Vectra/Variant_Shooter",
			"Vectra/Variant_Shooter/AI",
			"Vectra/Variant_Shooter/UI",
			"Vectra/Variant_Shooter/Weapons"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
