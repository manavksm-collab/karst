using UnrealBuildTool;

public class FootieGameEditor : ModuleRules
{
	public FootieGameEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine" });
		PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "MeshUtilities", "AssetRegistry", "RenderCore" });
	}
}
