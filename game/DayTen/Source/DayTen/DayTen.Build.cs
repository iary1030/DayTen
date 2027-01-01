using UnrealBuildTool;

public class DayTen : ModuleRules
{
	public DayTen(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Only modules actually referenced by the skeleton are listed here.
		// MassEntity / StateTree plugins are enabled in DayTen.uproject, but their
		// exact C++ module names are not verified on this machine (no UE 5.5 installed).
		// Add them in Sprint 01 after checking the engine source locally.
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",
			"EnhancedInput",
			"InputCore",
			"Niagara",
			"UMG"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
		});
	}
}
