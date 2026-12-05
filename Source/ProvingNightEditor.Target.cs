using UnrealBuildTool;

public class ProvingNightEditorTarget : TargetRules
{
	public ProvingNightEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("ProvingNight");
	}
}
