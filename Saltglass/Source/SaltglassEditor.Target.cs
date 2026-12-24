using UnrealBuildTool;

public class SaltglassEditorTarget : TargetRules
{
	public SaltglassEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("Saltglass");
	}
}
