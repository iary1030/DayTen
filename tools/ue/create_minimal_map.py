"""Idempotently create/save the minimal DayTen bootstrap map.

Usage (UE 5.5.4):
  UnrealEditor-Cmd.exe <uproject> \
    -ExecutePythonScript=<repo>/tools/ue/create_minimal_map.py \
    -unattended -nop4 -NullRHI -log
"""
import unreal

MAP_DIR = "/Game/Maps"
MAP_PATH = "/Game/Maps/L_DayTen_Minimal"


def get_level_subsystem():
    try:
        return unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    except Exception:
        return None


def ensure_directory(path):
    if not unreal.EditorAssetLibrary.does_directory_exist(path):
        if not unreal.EditorAssetLibrary.make_directory(path):
            raise RuntimeError("Failed to create content directory: " + path)


def main():
    ensure_directory(MAP_DIR)
    subsys = get_level_subsystem()

    if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
        unreal.log("[DayTenMap] existing map detected, loading: " + MAP_PATH)
        ok = subsys.load_level(MAP_PATH) if subsys else unreal.EditorLevelLibrary.load_level(MAP_PATH)
    else:
        unreal.log("[DayTenMap] creating minimal map: " + MAP_PATH)
        ok = subsys.new_level(MAP_PATH) if subsys else unreal.EditorLevelLibrary.new_level(MAP_PATH)
    if not ok:
        raise RuntimeError("Failed to open/create map: " + MAP_PATH)

    saved = subsys.save_current_level() if subsys else unreal.EditorLevelLibrary.save_current_level()
    if not saved:
        raise RuntimeError("Failed to save map: " + MAP_PATH)
    if not unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
        raise RuntimeError("Map asset missing after save: " + MAP_PATH)

    unreal.log("[DayTenMap] SAVED " + MAP_PATH)


main()
