using UnrealBuildTool;

public class CopsVsRobbersTarget : TargetRules
{
	public CopsVsRobbersTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("CopsVsRobbers");
	}
}
