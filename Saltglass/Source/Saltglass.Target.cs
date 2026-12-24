using UnrealBuildTool;

public class SaltglassTarget : TargetRules
{
	public SaltglassTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("Saltglass");
	}
}
