using UnrealBuildTool;

public class XiangAnEditorTarget : TargetRules
{
    public XiangAnEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V6;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_7;
        ExtraModuleNames.Add("XiangAn");
    }
}
