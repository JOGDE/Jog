"""
Run inside the Unreal Editor (Output Log -> Python, or File -> Execute Python Script):
    py "<project>/Tools/WorldGen/vectra_make_wipe_maps.py"

Makes the maps the server rotates through, one per wipe, so the biomes move every wipe while
the volcano stays in the centre:

    /Game/Vectra/Maps/Lvl_Vectra      wipe 1, 4, 7 ...  (the original)
    /Game/Vectra/Maps/Lvl_Vectra_W2   wipe 2, 5, 8 ...  (everything turned 120 degrees)
    /Game/Vectra/Maps/Lvl_Vectra_W3   wipe 3, 6, 9 ...  (everything turned 240 degrees)

Each copy turns the landscape, outposts, spawn points and everything else placed on the island
around the island centre (0, 0). Sun, sky, fog and other global actors stay as they are, so the
light comes from the same side. Re-run it after changing Lvl_Vectra: it overwrites the copies.

The matching biome grids (WorldGen/Vectra_BiomeGrid_Lvl_Vectra_W2.txt / _W3.txt) come from
vectra_rotate_grid.py and are already in the repo.
"""

import math
import unreal

SOURCE = "/Game/Vectra/Maps/Lvl_Vectra"
COPIES = [("/Game/Vectra/Maps/Lvl_Vectra_W2", 120.0), ("/Game/Vectra/Maps/Lvl_Vectra_W3", 240.0)]
CENTRE = unreal.Vector(0.0, 0.0, 0.0)

# global things that shouldn't move with the island
KEEP_CLASSES = (
    unreal.DirectionalLight,
    unreal.SkyLight,
    unreal.SkyAtmosphere,
    unreal.ExponentialHeightFog,
    unreal.VolumetricCloud,
    unreal.PostProcessVolume,
    unreal.WorldSettings,
)

level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def rotate_point(v, degrees):
    a = math.radians(degrees)
    x, y = v.x - CENTRE.x, v.y - CENTRE.y
    return unreal.Vector(x * math.cos(a) - y * math.sin(a) + CENTRE.x,
                         x * math.sin(a) + y * math.cos(a) + CENTRE.y,
                         v.z)


def make_copy(path, degrees):
    level_subsystem.save_current_level()
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    if not unreal.EditorAssetLibrary.duplicate_asset(SOURCE, path):
        unreal.log_error("[VectraWipe] couldn't copy %s to %s" % (SOURCE, path))
        return

    level_subsystem.load_level(path)
    moved = 0
    for actor in actor_subsystem.get_all_level_actors():
        if isinstance(actor, KEEP_CLASSES):
            continue
        # only top-level actors: attached children follow their parent
        if actor.get_attach_parent_actor() is not None:
            continue
        loc = actor.get_actor_location()
        rot = actor.get_actor_rotation()
        new_rot = unreal.Rotator(roll=rot.roll, pitch=rot.pitch, yaw=rot.yaw + degrees)
        actor.set_actor_location_and_rotation(rotate_point(loc, degrees), new_rot, False, True)
        moved += 1

    level_subsystem.save_current_level()
    unreal.log("[VectraWipe] %s: turned %d actors by %d degrees" % (path, moved, degrees))


if not unreal.EditorAssetLibrary.does_asset_exist(SOURCE):
    unreal.log_error("[VectraWipe] %s not found" % SOURCE)
else:
    for copy_path, angle in COPIES:
        make_copy(copy_path, angle)
    level_subsystem.load_level(SOURCE)
    unreal.log("[VectraWipe] done. Add the maps to WipeMaps in Config/DefaultGame.ini (already listed) and "
               "to Project Settings -> Packaging -> List of maps to include, then play-test each one.")
