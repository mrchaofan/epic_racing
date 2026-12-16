using UnrealBuildTool;

public class JingDriveEditorTarget : TargetRules
{
    public JingDriveEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("JingDrive");
    }
}
