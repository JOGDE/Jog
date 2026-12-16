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
			// server browser, Steam friends and parties (sessions): Steam in the game, Null (LAN) in the editor
			"OnlineSubsystem",
			"OnlineSubsystemUtils",
			// sound settings page (Project Settings -> Game -> Vectra Sound) and finding sounds by name
			"DeveloperSettings",
			"AssetRegistry"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });

		// Steam is picked by config ([OnlineSubsystem] in DefaultEngine.ini), never called directly,
		// so it only has to be loaded at runtime
		DynamicallyLoadedModuleNames.Add("OnlineSubsystemSteam");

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
	}
}
