using UnrealBuildTool;

public class ThroughBallTarget : TargetRules
{
	public ThroughBallTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("ThroughBall");
	}
}
