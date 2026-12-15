// Vectra dedicated server build. Needs Unreal Engine built from source (the Epic Games
// Launcher version can't build Server targets). In Visual Studio pick "Development Server".
// Steam: once Vectra has its own App ID, add the same UE_PROJECT_STEAM* definitions here and in
// Vectra.Target.cs (they must match or clients won't list the servers). See Docs/online-server.md.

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
