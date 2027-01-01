"""Minimal, non-destructive reproduction / workaround probe for the UE 5.5.4
Editor Python EXCEPTION_INT_DIVIDE_BY_ZERO on UStaticMeshComponent actors.

Only writes the temporary map /Game/Maps/L_DiagMeshRepro; never modifies
L_DayTen_Minimal.umap or L_PlayableSlice.umap.

Modes (env DAYTEN_DIAG_MODE):
  mesh       (default) spawn AStaticMeshActor, assign /Engine/BasicShapes/Cube
  assetcheck load /Engine/BasicShapes/Cube and report its properties only
  subobject  spawn AActor then add StaticMeshComponent via SubobjectDataSubsystem
  native     spawn ADayTenSiteBlock (constructor assigns Cube) via ActorFactory
  verify     load the temp map and list actors / StaticMeshComponent meshes
"""
import os
import unreal

MAP_PATH = os.environ.get("DAYTEN_DIAG_MAP", "/Game/Maps/L_DiagMeshRepro")
CUBE_PATH = "/Engine/BasicShapes/Cube.Cube"
MODE = os.environ.get("DAYTEN_DIAG_MODE", "mesh")


def log(step, detail=""):
    unreal.log("[DIAG-MESH] %s %s" % (step, detail))


def open_temp_level():
    level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
        ok = level.load_level(MAP_PATH)
    else:
        ok = level.new_level(MAP_PATH)
    log("LEVEL", "path=%s ok=%s" % (MAP_PATH, ok))
    if not ok:
        raise RuntimeError("Failed to open temp diagnostic level")
    return level


def spawn(cls, location=unreal.Vector(0.0, 0.0, 0.0)):
    actor_subsys = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if actor_subsys:
        return actor_subsys.spawn_actor_from_class(cls, location, unreal.Rotator(0.0, 0.0, 0.0))
    return unreal.EditorLevelLibrary.spawn_actor_from_class(cls, location, unreal.Rotator(0.0, 0.0, 0.0))


def main():
    log("START", "mode=%s engine=%s" % (MODE, unreal.SystemLibrary.get_engine_version()))

    log("ASSET", "loading " + CUBE_PATH)
    cube = unreal.EditorAssetLibrary.load_asset(CUBE_PATH)
    log("ASSET", "loaded=%s class=%s" % (cube, cube.get_class().get_name() if cube else "None"))
    if MODE == "assetcheck":
        if cube:
            log("ASSET", "bounds=%s materials=%s" % (cube.get_bounds(), cube.get_num_sections(0)))
        log("DONE", "assetcheck")
        return

    if MODE == "verify":
        level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        ok = level.load_level(MAP_PATH)
        log("VERIFY", "load=%s" % ok)
        actor_subsys = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        for actor in actor_subsys.get_all_level_actors():
            comp = actor.get_component_by_class(unreal.StaticMeshComponent)
            mesh = comp.get_editor_property("static_mesh") if comp else None
            tags = [str(t) for t in actor.get_editor_property("tags")]
            log("ACTOR", "%s class=%s mesh=%s tags=%s" % (
                actor.get_actor_label(), actor.get_class().get_name(),
                mesh.get_path_name() if mesh else "None", tags))
        log("DONE", "verify")
        return

    level = open_temp_level()

    if MODE == "subobject":
        actor = spawn(unreal.Actor)
        log("PLAIN_ACTOR", str(actor))
        subobj = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
        handles = subobj.k2_gather_subobject_data_for_instance(actor)
        log("SUBOBJECT", "handles=%d" % len(handles))
        params = unreal.AddNewSubobjectParams(
            parent_handle=handles[0],
            new_class=unreal.StaticMeshComponent,
            blueprint_context=None)
        result = subobj.add_new_subobject(params)
        log("SUBOBJECT", "added=%s" % str(result))
        if cube:
            comp = actor.get_component_by_class(unreal.StaticMeshComponent)
            comp.set_static_mesh(cube)
            log("SUBOBJECT", "mesh assigned")
    elif MODE == "native":
        cls = getattr(unreal, "DayTenSiteBlock", None)
        log("CLASS", "DayTenSiteBlock=%s" % cls)
        actor = spawn(cls)
        log("NATIVE_BLOCK", str(actor))
    else:
        log("SPAWN", "AStaticMeshActor")
        actor = spawn(unreal.StaticMeshActor)
        log("SPAWN", "actor=%s" % actor)
        if cube:
            comp = actor.get_component_by_class(unreal.StaticMeshComponent)
            log("COMPONENT", str(comp))
            comp.set_static_mesh(cube)
            log("MESH", "assigned")

    saved = level.save_current_level()
    log("SAVED", "ok=%s" % saved)
    log("DONE", MODE)


main()
