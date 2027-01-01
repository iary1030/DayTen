"""Idempotently create/save the minimal playable DayTen slice map.

Contains an engine-Cube ground, PlayerStart, six fictional site placeholder
blocks labelled SITE_00..SITE_05 with tags DayTenSliceSite, and default
directional and sky lights. No custom materials, no HEX, no real-world names or
coordinates.

UE 5.5.4 workaround: spawning AStaticMeshActor / any UStaticMeshComponent-bearing
class through EditorActorSubsystem.spawn_actor_from_class triggers an engine
EXCEPTION_INT_DIVIDE_BY_ZERO in FSceneViewport::EnqueueBeginRenderFrame
(SceneViewport.cpp:1823, BufferedSlateHandles.Num()==0). Adding the
StaticMeshComponent via SubobjectDataSubsystem.add_new_subobject on a plain
AActor avoids the viewport render-frame path and persists cleanly.

Usage (UE 5.5.4):
  UnrealEditor-Cmd.exe <uproject> \
    -ExecutePythonScript=<repo>/tools/ue/create_playable_slice_map.py \
    -unattended -nop4 -NullRHI -log
"""
import math
import unreal

MAP_DIR = "/Game/Maps"
MAP_PATH = "/Game/Maps/L_PlayableSlice"
CUBE_PATH = "/Engine/BasicShapes/Cube.Cube"
MANAGED_LABELS = {"DT_Ground", "DT_PlayerStart", "DT_DirectionalLight", "DT_SkyLight"}
SITE_COUNT = 6
GROUND_TAG = "DayTenSliceGround"
SITE_TAG = "DayTenSliceSite"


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


def spawn_mesh_actor(cube, label, location, scale, tag):
    """Create a persistent Cube-bearing actor without invoking ActorFactory's
    StaticMeshActor path that trips FSceneViewport::EnqueueBeginRenderFrame."""
    actor = spawn_actor(unreal.Actor, location)
    if not actor:
        raise RuntimeError("Failed to spawn actor for " + label)
    actor.set_actor_label(label)
    actor.set_actor_scale3d(scale)
    actor.set_editor_property("tags", [unreal.Name(tag)])

    subobj = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    handles = subobj.k2_gather_subobject_data_for_instance(actor)
    if not handles:
        raise RuntimeError("No subobject handles for " + label)
    params = unreal.AddNewSubobjectParams(
        parent_handle=handles[0],
        new_class=unreal.StaticMeshComponent,
        blueprint_context=None)
    subobj.add_new_subobject(params)

    comp = actor.get_component_by_class(unreal.StaticMeshComponent)
    if not comp:
        raise RuntimeError("StaticMeshComponent missing on " + label)
    comp.set_static_mesh(cube)
    unreal.log("[DayTenPlayable] MESH " + label + " -> " + CUBE_PATH)
    return actor


def main():
    if not unreal.EditorAssetLibrary.does_directory_exist(MAP_DIR):
        if not unreal.EditorAssetLibrary.make_directory(MAP_DIR):
            raise RuntimeError("Failed to create directory: " + MAP_DIR)

    cube = unreal.EditorAssetLibrary.load_asset(CUBE_PATH)
    if not cube:
        raise RuntimeError("Failed to load engine Cube: " + CUBE_PATH)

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

    spawn_mesh_actor(cube, "DT_Ground",
        unreal.Vector(0.0, 0.0, -50.0), unreal.Vector(80.0, 80.0, 1.0), GROUND_TAG)

    start = spawn_actor(unreal.PlayerStart, unreal.Vector(0.0, 0.0, 120.0))
    start.set_actor_label("DT_PlayerStart")

    for index in range(SITE_COUNT):
        angle = math.radians(index * (360.0 / SITE_COUNT))
        radius = 1400.0
        location = unreal.Vector(radius * math.cos(angle), radius * math.sin(angle), 100.0)
        spawn_mesh_actor(cube, "SITE_%02d" % index, location,
            unreal.Vector(3.0, 3.0, 3.0), SITE_TAG)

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

    unreal.log("[DayTenPlayable] SAVED " + MAP_PATH + " (ground + PlayerStart + 6 sites + 2 lights)")


main()
