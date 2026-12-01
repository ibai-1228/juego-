using UnrealBuildTool;

// Servidor dedicado (requiere compilar el motor desde código fuente).
public class CopsVsRobbersServerTarget : TargetRules
{
	public CopsVsRobbersServerTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Server;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("CopsVsRobbers");
	}
}
