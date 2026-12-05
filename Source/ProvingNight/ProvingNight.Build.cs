using UnrealBuildTool;

public class ProvingNight : ModuleRules
{
	public ProvingNight(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput",
			"HeadMountedDisplay", "XRBase", "ProceduralMeshComponent", "EngineSettings"
		});
	}
}
