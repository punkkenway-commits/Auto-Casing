using UnrealBuildTool;

public class Saltglass : ModuleRules
{
	public Saltglass(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Core/ keeps its helpers in unnamed namespaces and reuses short names between files,
		// so every file has to be compiled on its own.
		bUseUnity = false;

		// Headers are included as "Core/..." and "Unreal/...".
		PrivateIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"AudioMixer",
			"ProceduralMeshComponent"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Slate",
			"SlateCore"
		});
	}
}
