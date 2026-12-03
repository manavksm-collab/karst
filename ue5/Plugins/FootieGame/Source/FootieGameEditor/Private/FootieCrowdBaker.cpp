#include "FootieCrowdBaker.h"
#include "Animation/SkeletalMeshActor.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Editor.h"
#include "MeshUtilities.h"
#include "Modules/ModuleManager.h"
#include "RenderingThread.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "Misc/PackageName.h"
#include "AssetRegistry/AssetRegistryModule.h"

UStaticMesh* UFootieCrowdBaker::BakePosedMesh(USkeletalMesh* Mesh, UAnimSequenceBase* Anim, float Time, const FString& AssetPath, bool bNanite)
{
	if (!Mesh || !GEditor) return nullptr;
	UWorld* World = GEditor->GetEditorWorldContext().World();
	if (!World) return nullptr;
	FActorSpawnParameters SP; SP.ObjectFlags = RF_Transient; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ASkeletalMeshActor* Actor = World->SpawnActor<ASkeletalMeshActor>(ASkeletalMeshActor::StaticClass(), FTransform::Identity, SP);
	if (!Actor) return nullptr;
	USkeletalMeshComponent* C = Actor->GetSkeletalMeshComponent();
	C->SetSkeletalMesh(Mesh);
	C->SetUpdateAnimationInEditor(true);
	if (Anim)
	{
		C->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		C->SetAnimation(Anim);
		C->SetPlayRate(0.f);
		C->SetPosition(FMath::Clamp(Time, 0.f, Anim->GetPlayLength()), false);
	}
	C->TickAnimation(0.f, false);
	C->RefreshBoneTransforms();
	C->FinalizeBoneTransform();
	C->UpdateComponentToWorld();
	C->MarkRenderDynamicDataDirty();
	FlushRenderingCommands();

	// delete an older bake at the same path so the conversion does not prompt
	const FString PackageName = FPackageName::ObjectPathToPackageName(AssetPath);
	if (UObject* Old = StaticFindObject(UStaticMesh::StaticClass(), nullptr, *(PackageName + TEXT(".") + FPackageName::GetShortName(PackageName))))
		Old->Rename(*MakeUniqueObjectName(GetTransientPackage(), UStaticMesh::StaticClass()).ToString(), GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);

	IMeshUtilities& MU = FModuleManager::Get().LoadModuleChecked<IMeshUtilities>("MeshUtilities");
	TArray<UMeshComponent*> Comps = { C };
	UStaticMesh* SM = MU.ConvertMeshesToStaticMesh(Comps, FTransform::Identity, PackageName);
	Actor->Destroy();
	if (!SM) return nullptr;
	if (bNanite)
	{
		SM->Modify();
		FMeshNaniteSettings N = SM->GetNaniteSettings(); N.bEnabled = true; SM->SetNaniteSettings(N);
		SM->NotifyNaniteSettingsChanged();
	}
	SM->Build(false);
	SM->MarkPackageDirty();
	UPackage* Pkg = SM->GetOutermost();
	const FString File = FPackageName::LongPackageNameToFilename(Pkg->GetName(), FPackageName::GetAssetPackageExtension());
	FSavePackageArgs Args; Args.TopLevelFlags = RF_Public | RF_Standalone;
	UPackage::SavePackage(Pkg, SM, *File, Args);
	FAssetRegistryModule::AssetCreated(SM);
	return SM;
}
