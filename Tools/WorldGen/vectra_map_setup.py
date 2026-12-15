"""
Step 1 (run inside the Unreal Editor):  py "<project>/Tools/WorldGen/vectra_map_setup.py"

Creates /Game/Vectra/Maps/Lvl_Vectra with sun, sky, clouds and fog, and saves it.
After this, import Vectra_Height.png as a landscape (see README), then run vectra_map_populate.py.
"""

import unreal

MAP_PATH = "/Game/Vectra/Maps/Lvl_Vectra"

level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
    unreal.log("[VectraGen] %s already exists, opening it" % MAP_PATH)
    level_subsystem.load_level(MAP_PATH)
else:
    level_subsystem.new_level(MAP_PATH, False)
    unreal.log("[VectraGen] created %s" % MAP_PATH)

existing = actors.get_all_level_actors()


def has(cls):
    return any(isinstance(a, cls) for a in existing)


def spawn(cls, loc=unreal.Vector(0, 0, 0), rot=unreal.Rotator(0, 0, 0)):
    a = actors.spawn_actor_from_class(cls, loc, rot)
    a.tags = ["VectraGen"]
    return a


if not has(unreal.DirectionalLight):
    sun = spawn(unreal.DirectionalLight, unreal.Vector(0, 0, 50000), unreal.Rotator(roll=0, pitch=-42, yaw=35))
    comp = sun.get_component_by_class(unreal.DirectionalLightComponent)
    comp.set_editor_property("atmosphere_sun_light", True)
    comp.set_editor_property("intensity", 8.0)
    comp.set_mobility(unreal.ComponentMobility.MOVABLE)

if not has(unreal.SkyAtmosphere):
    spawn(unreal.SkyAtmosphere)

if not has(unreal.SkyLight):
    sky = spawn(unreal.SkyLight, unreal.Vector(0, 0, 20000))
    comp = sky.get_component_by_class(unreal.SkyLightComponent)
    comp.set_editor_property("real_time_capture", True)
    comp.set_mobility(unreal.ComponentMobility.MOVABLE)

if not has(unreal.ExponentialHeightFog):
    fog = spawn(unreal.ExponentialHeightFog)
    comp = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
    comp.set_editor_property("fog_density", 0.004)
    for prop in ("enable_volumetric_fog", "volumetric_fog"):
        try:
            comp.set_editor_property(prop, True)
            break
        except Exception:
            pass

if not has(unreal.VolumetricCloud):
    spawn(unreal.VolumetricCloud)

world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
unreal.EditorLoadingAndSavingUtils.save_map(world, MAP_PATH)
unreal.log("[VectraGen] setup done: %s saved. Next: import the landscape heightmap." % MAP_PATH)
