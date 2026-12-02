using UnrealBuildTool;

public class CopsVsRobbers : ModuleRules
{
	public CopsVsRobbers(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore",
			"EnhancedInput", "ChaosVehicles", "PhysicsCore",
			"UMG", "Slate", "SlateCore", "NetCore", "CoreOnline", "AIModule", "NavigationSystem", "Niagara"
		});
	}
}
