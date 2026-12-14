using UnrealBuildTool;

public class HollowDeepGeneratorTarget : TargetRules
{
	public HollowDeepGeneratorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("HollowDeepGenerator");
	}
}
