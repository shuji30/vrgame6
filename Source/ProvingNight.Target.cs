using UnrealBuildTool;

public class ProvingNightTarget : TargetRules
{
	public ProvingNightTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("ProvingNight");
	}
}
