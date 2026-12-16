using UnrealBuildTool;

public class JingDrive : ModuleRules
{
    public JingDrive(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        bUseUnity = false;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "ProceduralMeshComponent", "UMG", "Slate", "SlateCore", "AudioMixer", "Chaos", "PhysicsCore" });
    }
}
