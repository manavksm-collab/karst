"""Editor Python: build footballer MetaHumans for FootieGame.

For each entry of footie_squad.json (next to this script) it copies a MetaHuman Creator preset, gives it the
listed hair and facial hair and the crew-neck shirt and shorts outfit, requests the cloud auto-rig and textures
when needed, and builds it with the Optimized pipeline into /Game/Footie/MetaHumans/<group>/MHC_<name>.
Entry: {"preset": "Mateo", "name": "Mateo2", "hair": "S_BuzzCut", "beard": "Beard_S_Stubble" or null,
"group": "Players" or "Keepers"}. Already-built entries are skipped.

Needs the MetaHumanCharacter plugin, the "MetaHuman Creator core data" engine component and an Epic sign-in
(auto-rigging and texture synthesis run in the cloud). Each build holds a lot of memory: on a 16 GB machine,
build a few at a time and restart the editor in between (pass FOOTIE_SQUAD_ONLY=<name> to build one)."""
import json
import os
import traceback

import unreal

D = os.path.dirname(os.path.abspath(__file__))
LOG = os.path.join(D, "make_metahuman_squad.log")
OPT = "/MetaHumanCharacter/Optional"
SRC = "/Game/Footie/MetaHumans/Source"
eal = unreal.EditorAssetLibrary
sub = unreal.get_editor_subsystem(unreal.MetaHumanCharacterEditorSubsystem)
lines = []


def log(m):
    lines.append(str(m))
    with open(LOG, "w") as f:
        f.write("\n".join(lines) + "\n")


def add_item(ch, slot, wi_path):
    wi = unreal.load_asset(wi_path)
    if not wi:
        log("  missing wardrobe item %s" % wi_path)
        return
    key = ch.internal_collection.try_add_item_from_wardrobe_item(slot, wi)
    # replace whatever the preset had in this slot (e.g. its own hair)
    ch.internal_collection.default_instance.set_single_slot_selection(slot, key)


def make(spec):
    name = spec["name"]
    path = "%s/MHC_%s" % (SRC, name)
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    ch = eal.duplicate_asset("%s/Presets/%s" % (OPT, spec["preset"]), path)
    if not ch:
        log("%s: duplicate failed" % name)
        return
    if not sub.try_add_object_to_edit(ch):
        log("%s: cannot edit" % name)
        return
    try:
        # body: the preset's own build (scripted body constraints are not applied in UE 5.8), so pick lean presets
        add_item(ch, "Hair", "%s/Grooms/Bindings/Hair/WI_Hair_%s.WI_Hair_%s" % (OPT, spec["hair"], spec["hair"]))
        if spec.get("beard"):
            add_item(ch, "Beard", "%s/Grooms/Bindings/Beards/WI_%s.WI_%s" % (OPT, spec["beard"], spec["beard"]))
        add_item(ch, "Outfits", "%s/Clothing/WI_DefaultGarment.WI_DefaultGarment" % OPT)
        if not sub.can_build_meta_human(ch):
            log("%s: needs rig/textures, requesting" % name)
            p = unreal.MetaHumanCharacterAutoRiggingRequestParams(); p.blocking = True
            sub.request_auto_rigging(ch, p)
            t = unreal.MetaHumanCharacterTextureRequestParams(); t.blocking = True
            sub.request_texture_sources(ch, t)
        log("%s: can build=%s" % (name, sub.can_build_meta_human(ch)))
        bp = unreal.MetaHumanCharacterEditorBuildParameters()
        bp.pipeline_type = unreal.MetaHumanDefaultPipelineType.OPTIMIZED
        bp.pipeline_quality = getattr(unreal.MetaHumanQualityLevel, spec.get("quality", "MEDIUM"))
        bp.absolute_build_path = "/Game/Footie/MetaHumans/%s" % spec["group"]
        bp.common_folder_path = "/Game/Footie/MetaHumans/Common"
        bp.enable_wardrobe_item_validation = False
        try:
            sub.build_meta_human(character=ch, params=bp)
        except Exception as e:  # noqa: BLE001 - control-rig copy warnings surface as errors; assembly still completes
            log("%s: build reported: %s" % (name, str(e).splitlines()[0][:160]))
        bpp = "/Game/Footie/MetaHumans/%s/MHC_%s/BP_MHC_%s" % (spec["group"], name, name)
        log("%s: built BP exists=%s" % (name, eal.does_asset_exist(bpp)))
    finally:
        if sub.is_object_added_for_editing(ch):
            sub.remove_object_to_edit(ch)
    eal.save_directory("/Game/Footie/MetaHumans", only_if_is_dirty=True, recursive=True)


try:
    only = os.environ.get("FOOTIE_SQUAD_ONLY")
    for s in json.load(open(os.path.join(D, "footie_squad.json"))):
        if only and s["name"] != only:
            continue
        if eal.does_asset_exist("/Game/Footie/MetaHumans/%s/MHC_%s/BP_MHC_%s" % (s["group"], s["name"], s["name"])):
            log("%s: already built" % s["name"])
            continue
        try:
            make(s)
        except Exception:  # noqa: BLE001
            log("%s failed:\n%s" % (s.get("name"), traceback.format_exc()))
    log("ALL DONE")
except Exception:  # noqa: BLE001
    log(traceback.format_exc())
