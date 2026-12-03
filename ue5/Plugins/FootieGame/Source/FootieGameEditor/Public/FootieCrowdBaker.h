#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "FootieCrowdBaker.generated.h"

class USkeletalMesh;
class UAnimSequenceBase;
class UStaticMesh;

// Editor helper: bake a skeletal mesh, posed by an animation at a given time, into a
// (Nanite) static mesh asset. Used to build the instanced crowd from the mannequins.
// Python: unreal.FootieCrowdBaker.bake_posed_mesh(mesh, anim, time, "/Game/Footie/Crowd/SM_Fan_Idle", True)
UCLASS()
class FOOTIEGAMEEDITOR_API UFootieCrowdBaker : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintCallable, Category = "Footie|Editor")
	static UStaticMesh* BakePosedMesh(USkeletalMesh* Mesh, UAnimSequenceBase* Anim, float Time, const FString& AssetPath, bool bNanite = true);
};
