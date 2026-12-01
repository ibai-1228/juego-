using UnrealBuildTool;

public class CopsVsRobbersEditorTarget : TargetRules
{
	public CopsVsRobbersEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("CopsVsRobbers");
	}
}
