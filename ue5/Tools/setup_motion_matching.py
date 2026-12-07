# Run in the FOOTie editor (Tools > Execute Python Script) after copying the Game Animation Sample content in
# (see README, "Motion-matched movement"). Lets the kick, header and dive clips (UE5 Manny skeleton) play in the
# motion-matching graph's slot on the sample's UEFN mannequin.
import unreal
uefn = unreal.load_asset('/Game/Characters/UEFN_Mannequin/Meshes/SK_UEFN_Mannequin')
manny = unreal.load_asset('/Game/Characters/Mannequins/Meshes/SK_Mannequin')
if uefn and manny:
    uefn.add_compatible_skeleton(manny)
    unreal.EditorAssetLibrary.save_loaded_asset(uefn, False)
    unreal.log('FOOTie: UEFN skeleton now accepts Manny clips')
else:
    unreal.log_warning('FOOTie: copy the Game Animation Sample content first')
