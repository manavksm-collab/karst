using UnrealBuildTool;

public class FootieGame : ModuleRules
{
	public FootieGame(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "AIModule", "ProceduralMeshComponent", "AssetRegistry", "Slate", "SlateCore", "RenderCore", "RHI", "AnimToTexture", "HairStrandsCore" });
	}
}
