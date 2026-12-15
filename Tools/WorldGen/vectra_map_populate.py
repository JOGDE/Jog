"""
Step 3 (run inside the Unreal Editor with Lvl_Vectra open, after the landscape is imported):
    py "<project>/Tools/WorldGen/vectra_map_populate.py"

Reads WorldGen/Vectra_MapData.json and:
  - imports the colour map and builds the blockout terrain material
  - adds an ocean plane
  - places beach player starts and outpost markers (grey-box buildings + loot)
  - sets the shooter game mode on the level
Safe to run again: everything it made before (tag VectraGen) is removed first.
"""

import json
import math
import os

import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
GEN_DIR = os.path.join(PROJECT, "WorldGen")
DATA_FILE = os.path.join(GEN_DIR, "Vectra_MapData.json")
COLOR_FILE = os.path.join(GEN_DIR, "Vectra_Color.png")

CONTENT_DIR = "/Game/Vectra/WorldGen"
MAP_PATH = "/Game/Vectra/Maps/Lvl_Vectra"
GAME_MODE = "/Game/Variant_Shooter/Blueprints/BP_ShooterGameMode.BP_ShooterGameMode_C"

actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
assets = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary


def log(msg):
    unreal.log("[VectraGen] " + msg)


with open(DATA_FILE) as f:
    data = json.load(f)

# ------------------------------------------------------------------ landscape bounds

landscapes = [a for a in actors.get_all_level_actors() if isinstance(a, unreal.LandscapeProxy)]
if not landscapes:
    raise RuntimeError("No landscape in the level. Import Vectra_Height.png first.")

land = landscapes[0]
origin, extent = land.get_actor_bounds(False)
min_x, min_y = origin.x - extent.x, origin.y - extent.y
size_x, size_y = extent.x * 2.0, extent.y * 2.0
log("landscape bounds min=(%.0f, %.0f) size=(%.0f, %.0f) cm" % (min_x, min_y, size_x, size_y))


def to_world(uv, height_m, lift_cm=0.0):
    return unreal.Vector(min_x + uv[0] * size_x, min_y + uv[1] * size_y, height_m * 100.0 + lift_cm)


# ------------------------------------------------------------------ clean up the previous run

for a in actors.get_all_level_actors():
    if "VectraGen" in [str(t) for t in a.tags] and not isinstance(a, (unreal.DirectionalLight, unreal.SkyAtmosphere,
                                                                     unreal.SkyLight, unreal.ExponentialHeightFog,
                                                                     unreal.VolumetricCloud)):
        actors.destroy_actor(a)


def spawn(cls, loc, rot=unreal.Rotator(0, 0, 0)):
    a = actors.spawn_actor_from_class(cls, loc, rot)
    a.tags = ["VectraGen"]
    return a


# ------------------------------------------------------------------ colour map texture

task = unreal.AssetImportTask()
task.filename = COLOR_FILE
task.destination_path = CONTENT_DIR
task.destination_name = "T_VectraColor"
task.replace_existing = True
task.automated = True
task.save = True
assets.import_asset_tasks([task])
color_tex = unreal.load_asset(CONTENT_DIR + "/T_VectraColor")
log("imported colour map: %s" % color_tex)


# ------------------------------------------------------------------ materials

def fresh_material(name):
    path = CONTENT_DIR + "/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    return assets.create_asset(name, CONTENT_DIR, unreal.Material, unreal.MaterialFactoryNew())


# terrain: the colour map stretched over the whole landscape by world position
terrain = fresh_material("M_VectraTerrain")
wp = mel.create_material_expression(terrain, unreal.MaterialExpressionWorldPosition, -900, 0)
mask = mel.create_material_expression(terrain, unreal.MaterialExpressionComponentMask, -750, 0)
mask.set_editor_property("r", True)
mask.set_editor_property("g", True)
mask.set_editor_property("b", False)
mask.set_editor_property("a", False)
corner = mel.create_material_expression(terrain, unreal.MaterialExpressionConstant2Vector, -750, 150)
corner.set_editor_property("r", min_x)
corner.set_editor_property("g", min_y)
sub = mel.create_material_expression(terrain, unreal.MaterialExpressionSubtract, -600, 0)
div = mel.create_material_expression(terrain, unreal.MaterialExpressionDivide, -450, 0)
div.set_editor_property("const_b", size_x)
tex = mel.create_material_expression(terrain, unreal.MaterialExpressionTextureSample, -300, 0)
tex.set_editor_property("texture", color_tex)
rough = mel.create_material_expression(terrain, unreal.MaterialExpressionConstant, -300, 250)
rough.set_editor_property("r", 0.9)

mel.connect_material_expressions(wp, "", mask, "")
mel.connect_material_expressions(mask, "", sub, "A")
mel.connect_material_expressions(corner, "", sub, "B")
mel.connect_material_expressions(sub, "", div, "A")
mel.connect_material_expressions(div, "", tex, "UVs")
mel.connect_material_property(tex, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
mel.recompile_material(terrain)
unreal.EditorAssetLibrary.save_asset(terrain.get_path_name())

for l in landscapes:
    l.set_editor_property("landscape_material", terrain)
log("terrain material assigned")

# ocean: flat dark blue, slightly shiny
ocean_mat = fresh_material("M_VectraOcean")
col = mel.create_material_expression(ocean_mat, unreal.MaterialExpressionConstant3Vector, -400, 0)
col.set_editor_property("constant", unreal.LinearColor(0.02, 0.09, 0.16, 1.0))
orough = mel.create_material_expression(ocean_mat, unreal.MaterialExpressionConstant, -400, 200)
orough.set_editor_property("r", 0.08)
mel.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(orough, "", unreal.MaterialProperty.MP_ROUGHNESS)
mel.recompile_material(ocean_mat)
unreal.EditorAssetLibrary.save_asset(ocean_mat.get_path_name())

plane = unreal.load_asset("/Engine/BasicShapes/Plane.Plane")
ocean = spawn(unreal.StaticMeshActor, unreal.Vector(origin.x, origin.y, -40.0))
ocean.set_actor_label("Vectra_Ocean")
ocean.static_mesh_component.set_static_mesh(plane)
ocean.static_mesh_component.set_material(0, ocean_mat)
ocean.static_mesh_component.set_collision_profile_name("NoCollision")
ocean.set_actor_scale3d(unreal.Vector(size_x / 100.0 * 4.0, size_y / 100.0 * 4.0, 1.0))
log("ocean placed")

# ------------------------------------------------------------------ player starts on the beaches

cx, cy = origin.x, origin.y
for i, s in enumerate(data["spawns"]):
    loc = to_world(s["uv"], s["height_m"], 120.0)
    yaw = math.degrees(math.atan2(cy - loc.y, cx - loc.x))
    ps = spawn(unreal.PlayerStart, loc, unreal.Rotator(0, 0, yaw))
    ps.set_actor_label("Vectra_BeachSpawn_%02d" % i)
log("%d beach spawns placed" % len(data["spawns"]))

# ------------------------------------------------------------------ outposts

poi_class = unreal.load_class(None, "/Script/Vectra.VectraPOIMarker")
if poi_class is None:
    raise RuntimeError("VectraPOIMarker class not found - is the C++ code compiled?")


def set_prop(obj, names, value):
    for n in names:
        try:
            obj.set_editor_property(n, value)
            return
        except Exception:
            pass
    unreal.log_warning("[VectraGen] could not set %s on %s" % (names, obj))


for p in data["pois"]:
    loc = to_world(p["uv"], p["height_m"])
    m = spawn(poi_class, loc)
    m.set_actor_label("POI_" + p["name"].replace(" ", ""))
    set_prop(m, ["poi_name", "p_o_i_name", "POIName"], p["name"])
    set_prop(m, ["biome", "Biome"], p["biome"])
    set_prop(m, ["tier", "Tier"], int(p["tier"]))
    set_prop(m, ["radius_meters", "RadiusMeters"], float(p["radius_m"]))
    # the grey-box must move with its marker
    ism = m.get_component_by_class(unreal.InstancedStaticMeshComponent)
    if ism:
        ism.set_mobility(unreal.ComponentMobility.MOVABLE)
    m.set_actor_location(loc + unreal.Vector(0, 0, 1), False, False)
    m.set_actor_location(loc, False, False)
log("%d outposts placed" % len(data["pois"]))
for a in actors.get_all_level_actors():
    if a.get_class() == poi_class:
        log("  %s tier=%s at %s" % (a.get_editor_property("poi_name") if True else "", a.get_editor_property("tier"), a.get_actor_location()))

# ------------------------------------------------------------------ game mode + save

world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
settings = world.get_world_settings()
gm = unreal.load_class(None, GAME_MODE)
if gm:
    settings.set_editor_property("default_game_mode", gm)
    log("game mode set to BP_ShooterGameMode")
settings.set_editor_property("kill_z", -5000.0)

unreal.EditorLoadingAndSavingUtils.save_map(world, MAP_PATH)
log("populate done, map saved")
