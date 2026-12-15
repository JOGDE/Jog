// Vectra dedicated server build. Needs Unreal Engine built from source (the Epic Games
// Launcher version can't build Server targets). In Visual Studio pick "Development Server".

using UnrealBuildTool;
using System.Collections.Generic;

public class VectraServerTarget : TargetRules
{
	public VectraServerTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Server;
		DefaultBuildSettings = BuildSettingsVersion.V6;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_7;
		ExtraModuleNames.Add("Vectra");
	}
}
