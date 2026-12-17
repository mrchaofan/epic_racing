using UnrealBuildTool;

public class JingDrive : ModuleRules
{
    public JingDrive(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        bUseUnity = false;
        PrivateDependencyModuleNames.Add("MediaAssets");
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "ProceduralMeshComponent", "UMG", "Slate", "SlateCore", "AudioMixer", "Chaos", "PhysicsCore" });
    }
}
