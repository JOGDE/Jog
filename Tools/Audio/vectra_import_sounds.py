"""
Run inside the Unreal Editor (Output Log -> Python, or File -> Execute Python Script):
    py "<project>/Tools/Audio/vectra_import_sounds.py"
    py "<project>/Tools/Audio/vectra_import_sounds.py" --force      # re-import over existing assets
    py "<project>/Tools/Audio/vectra_import_sounds.py" --force --clean   # also delete SW_ assets whose WAV is gone

Turns every WAV under <project>/Audio/Placeholder/<Group>/ into a Sound Wave asset at
/Game/Vectra/Audio/<Group>/SW_<Cue>_NN. The game finds sounds by asset name (see Docs/AUDIO.md),
so nothing else has to be wired up: after the import, press Play and the sounds are there.
(If the editor was already in PIE, run `Vectra.SoundReload` in the console.)

Safe to re-run: existing assets are skipped unless --force is given, so sounds that Astra or Jonah
replaced by hand (same asset name, different WAV) are never overwritten by accident.

To replace one sound with a real recording: re-import your WAV over /Game/Vectra/Audio/<Group>/SW_<Cue>_01
(right-click the asset -> Reimport With New File), or add/remove SW_<Cue>_NN variations freely.
"""

import os
import sys

import unreal

SOURCE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Audio", "Placeholder")
DEST = "/Game/Vectra/Audio"


def main():
    force = "--force" in sys.argv
    clean = "--clean" in sys.argv
    if not os.path.isdir(SOURCE):
        unreal.log_error("[VectraSound] %s not found. Run Tools/Audio/vectra_make_placeholder_sounds.py first." % SOURCE)
        return

    tasks = []
    skipped = 0
    for group in sorted(os.listdir(SOURCE)):
        folder = os.path.join(SOURCE, group)
        if not os.path.isdir(folder):
            continue
        for name in sorted(os.listdir(folder)):
            if not name.lower().endswith(".wav"):
                continue
            asset_name = os.path.splitext(name)[0]
            dest_path = "%s/%s" % (DEST, group)
            if not force and unreal.EditorAssetLibrary.does_asset_exist("%s/%s" % (dest_path, asset_name)):
                skipped += 1
                continue
            task = unreal.AssetImportTask()
            task.filename = os.path.join(folder, name)
            task.destination_path = dest_path
            task.destination_name = asset_name
            task.replace_existing = True
            task.automated = True
            task.save = False
            tasks.append(task)

    if clean:
        wanted = set()
        for group in os.listdir(SOURCE):
            folder = os.path.join(SOURCE, group)
            if os.path.isdir(folder):
                wanted |= {"%s/%s/%s" % (DEST, group, os.path.splitext(n)[0]) for n in os.listdir(folder) if n.lower().endswith(".wav")}
        removed = 0
        for path in unreal.EditorAssetLibrary.list_assets(DEST, recursive=True, include_folder=False):
            package = path.split(".")[0]
            if package.rsplit("/", 1)[-1].startswith("SW_") and package not in wanted:
                unreal.EditorAssetLibrary.delete_asset(package)
                removed += 1
        unreal.log("[VectraSound] removed %d sounds that no longer have a WAV" % removed)

    if not tasks:
        unreal.log("[VectraSound] nothing to import (%d already there; use --force to re-import)" % skipped)
        return

    with unreal.ScopedSlowTask(len(tasks), "Importing Vectra sounds") as slow:
        slow.make_dialog(True)
        # import in batches so the progress bar moves and a cancel is possible
        batch = 40
        for i in range(0, len(tasks), batch):
            if slow.should_cancel():
                break
            chunk = tasks[i : i + batch]
            unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(chunk)
            slow.enter_progress_frame(len(chunk))

    imported = 0
    for task in tasks:
        for path in task.imported_object_paths or []:
            wave = unreal.load_asset(path)
            if not isinstance(wave, unreal.SoundWave):
                continue
            imported += 1
            name = wave.get_name()
            # loops loop; everything else is a one-shot. Class/attenuation are set by the game at runtime.
            wave.set_editor_property("looping", "_Loop_" in name)  # SW_<Cue>_Loop_NN
            unreal.EditorAssetLibrary.save_loaded_asset(wave, False)

    unreal.log("[VectraSound] imported %d sounds into %s (%d skipped as already there)" % (imported, DEST, skipped))


main()
