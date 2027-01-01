"""Idempotently create/save the minimal playable DayTen slice map.

Contains PlayerStart, default directional and sky lights; the engine-Cube
ground and six fictional site blocks SITE_00..SITE_05 are spawned at runtime
by ADayTenGameMode::BeginPlay. No custom materials, no HEX, no real-world names
or coordinates.

Note: editor-side spawning of any UStaticMeshComponent-bearing actor hits an
engine EXCEPTION_INT_DIVIDE_BY_ZERO in this UE 5.5.4 install, so persistent
mesh actors cannot be authored by the editor Python script on this machine.

Usage (UE 5.5.4):
  UnrealEditor-Cmd.exe <uproject> \
    -ExecutePythonScript=<repo>/tools/ue/create_playable_slice_map.py \
    -unattended -nop4 -NullRHI -log
"""
import math
import unreal

MAP_DIR = "/Game/Maps"
MAP_PATH = "/Game/Maps/L_PlayableSlice"
BLOCK_CLASS_NAME = "DayTenSiteBlock"
MANAGED_LABELS = {"DT_Ground", "DT_PlayerStart", "DT_DirectionalLight", "DT_SkyLight"}
SITE_COUNT = 6


def get_level_subsystem():
    try:
        return unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    except Exception:
        return None


def get_actor_subsystem():
    try:
        return unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    except Exception:
        return None


def spawn_actor(actor_class, location, rotation=None):
    rot = rotation if rotation is not None else unreal.Rotator(0.0, 0.0, 0.0)
    subsys = get_actor_subsystem()
    if subsys:
        return subsys.spawn_actor_from_class(actor_class, location, rot)
    return unreal.EditorLevelLibrary.spawn_actor_from_class(actor_class, location, rot)


def main():
    if not unreal.EditorAssetLibrary.does_directory_exist(MAP_DIR):
        if not unreal.EditorAssetLibrary.make_directory(MAP_DIR):
            raise RuntimeError("Failed to create directory: " + MAP_DIR)

    level = get_level_subsystem()
    if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
        unreal.log("[DayTenPlayable] existing map detected, loading: " + MAP_PATH)
        ok = level.load_level(MAP_PATH) if level else unreal.EditorLevelLibrary.load_level(MAP_PATH)
    else:
        unreal.log("[DayTenPlayable] creating playable map: " + MAP_PATH)
        ok = level.new_level(MAP_PATH) if level else unreal.EditorLevelLibrary.new_level(MAP_PATH)
    if not ok:
        raise RuntimeError("Failed to open/create map: " + MAP_PATH)

    actor_subsys = get_actor_subsystem()
    if actor_subsys:
        for actor in list(actor_subsys.get_all_level_actors()):
            label = actor.get_actor_label()
            if label in MANAGED_LABELS or label.startswith("SITE_"):
                actor_subsys.destroy_actor(actor)

    start = spawn_actor(unreal.PlayerStart, unreal.Vector(0.0, 0.0, 120.0))
    start.set_actor_label("DT_PlayerStart")

    # Ground and SITE_00..SITE_05 blocks are spawned at runtime by
    # ADayTenGameMode::BeginPlay: editor-side UStaticMeshComponent registration
    # hits an engine divide-by-zero in this UE 5.5.4 install.

    light = spawn_actor(
        unreal.DirectionalLight,
        unreal.Vector(0.0, 0.0, 1000.0),
        unreal.Rotator(roll=0.0, pitch=-45.0, yaw=30.0))
    light.set_actor_label("DT_DirectionalLight")

    sky = spawn_actor(unreal.SkyLight, unreal.Vector(0.0, 0.0, 1000.0))
    sky.set_actor_label("DT_SkyLight")

    saved = level.save_current_level() if level else unreal.EditorLevelLibrary.save_current_level()
    if not saved:
        raise RuntimeError("Failed to save map: " + MAP_PATH)
    if not unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
        raise RuntimeError("Map asset missing after save: " + MAP_PATH)

    unreal.log("[DayTenPlayable] SAVED " + MAP_PATH + " (PlayerStart + 2 lights; blocks spawn at runtime)")


main()
