using UnrealBuildTool;

public class HollowDeepGeneratorEditorTarget : TargetRules
{
	public HollowDeepGeneratorEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("HollowDeepGenerator");
	}
}
