"""
Run inside the Unreal Editor (Output Log -> Python, or File -> Execute Python Script):
    py "<project>/Tools/Menu/vectra_make_menu_map.py"

Makes the main menu map, /Game/Vectra/Maps/Lvl_MainMenu, the map the game opens on
(GameDefaultMap in Config/DefaultEngine.ini). It is an empty level with:
  - World Settings -> GameMode Override = VectraMenuGameMode (no body, the menu on screen)
  - a camera tagged "MenuCamera" the menu looks through (Astra can dress the scene behind it later)

Safe to re-run: if the map exists it is opened and fixed up instead of replaced.
"""

import unreal

MAP = "/Game/Vectra/Maps/Lvl_MainMenu"
GAME_MODE = "/Script/Vectra.VectraMenuGameMode"

level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
editor_subsystem = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)


def main():
    if unreal.EditorAssetLibrary.does_asset_exist(MAP):
        if not level_subsystem.load_level(MAP):
            unreal.log_error("[VectraMenu] couldn't open %s" % MAP)
            return
    elif not level_subsystem.new_level(MAP):
        unreal.log_error("[VectraMenu] couldn't create %s" % MAP)
        return

    world = editor_subsystem.get_editor_world()
    settings = world.get_world_settings()
    game_mode = unreal.load_class(None, GAME_MODE)
    if not game_mode:
        unreal.log_error("[VectraMenu] %s not found: build the C++ code first" % GAME_MODE)
        return
    settings.set_editor_property("default_game_mode", game_mode)

    has_camera = any(isinstance(a, unreal.CameraActor) and "MenuCamera" in [str(t) for t in a.tags]
                     for a in actor_subsystem.get_all_level_actors())
    if not has_camera:
        camera = actor_subsystem.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(0, 0, 200), unreal.Rotator(0, 0, 0))
        camera.set_actor_label("MenuCamera")
        camera.tags = [unreal.Name("MenuCamera")]

    if level_subsystem.save_current_level():
        unreal.log("[VectraMenu] saved %s with game mode %s" % (MAP, GAME_MODE))
    else:
        unreal.log_error("[VectraMenu] couldn't save %s" % MAP)


main()
