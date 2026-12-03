using UnrealBuildTool;

public class ThroughBallEditorTarget : TargetRules
{
	public ThroughBallEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("ThroughBall");
	}
}
