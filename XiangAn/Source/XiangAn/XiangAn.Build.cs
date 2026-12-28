using UnrealBuildTool;

public class XiangAn : ModuleRules
{
    public XiangAn(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore" });
        PrivateDependencyModuleNames.AddRange(new[] { "Json", "ImageCore", "ImageWrapper", "ApplicationCore" });
        AddEngineThirdPartyPrivateStaticDependencies(Target, "zlib");
        bUseUnity = false;
    }
}
