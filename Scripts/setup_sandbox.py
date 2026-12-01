"""
Prepara el proyecto dentro del editor de Unreal (UE 5.5):
  1. Crea /Game/Data/DT_Heists y /Game/Data/DT_Shop a partir de Content/Data/*.json
  2. Crea el mapa de pruebas /Game/Maps/L_Sandbox con iluminación Lumen, PlayerStarts por equipo,
     una tienda atracable y un piso franco.

Uso: Editor → Tools → Execute Python Script… → Scripts/setup_sandbox.py
     (o en la consola de Python del editor:  exec(open(r"<ruta>/Scripts/setup_sandbox.py").read()) )

Es idempotente: si los assets ya existen, los actualiza; el mapa solo se crea si no existe.
Las piezas de geometría del mapa son "blockout" de pruebas (no arte final).
"""
import os
import unreal

PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
DATA_DIR = os.path.join(PROJECT_DIR, "Content", "Data")
MAP_PATH = "/Game/Maps/L_Sandbox"

eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)


def log(msg):
    unreal.log("[CVR setup] " + msg)


# ------------------------------------------------------------------ DataTables

def make_datatable(name, struct_path, json_file):
    asset_path = "/Game/Data/" + name
    struct = unreal.load_object(None, struct_path)
    if struct is None:
        raise RuntimeError("No se encuentra el struct %s: ¿está compilado el módulo C++?" % struct_path)

    if eal.does_asset_exist(asset_path):
        table = eal.load_asset(asset_path)
    else:
        factory = unreal.DataTableFactory()
        factory.set_editor_property("struct", struct)
        table = asset_tools.create_asset(name, "/Game/Data", unreal.DataTable, factory)

    if not unreal.DataTableFunctionLibrary.fill_data_table_from_json_file(table, os.path.join(DATA_DIR, json_file)):
        raise RuntimeError("Error importando %s (revisa el Output Log)" % json_file)
    eal.save_loaded_asset(table)
    log("%s: %d filas" % (name, len(unreal.DataTableFunctionLibrary.get_data_table_row_names(table))))
    return table


# ------------------------------------------------------------------ Mapa

def spawn(cls, loc, yaw=0.0, label=None):
    actor = actors.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
    if label:
        actor.set_actor_label(label)
    return actor


def blockout(label, loc, scale, mesh="/Engine/BasicShapes/Cube.Cube"):
    a = spawn(unreal.StaticMeshActor, loc, label=label)
    a.static_mesh_component.set_static_mesh(unreal.load_asset(mesh))
    a.set_actor_scale3d(unreal.Vector(*scale))
    a.set_folder_path("Blockout")
    return a


def build_map(heists_table):
    if eal.does_asset_exist(MAP_PATH):
        log("El mapa ya existe; no se sobrescribe. Bórralo para regenerarlo.")
        return
    levels.new_level(MAP_PATH)

    # Iluminación dinámica (Lumen): sol con atmósfera, cielo, nubes, niebla.
    sun = spawn(unreal.DirectionalLight, (0, 0, 2000), label="Sun")
    sun.set_actor_rotation(unreal.Rotator(roll=0.0, pitch=-40.0, yaw=35.0), False)
    sun.light_component.set_editor_property("atmosphere_sun_light", True)
    spawn(unreal.SkyAtmosphere, (0, 0, 0), label="SkyAtmosphere")
    sky = spawn(unreal.SkyLight, (0, 0, 500), label="SkyLight")
    sky.light_component.set_editor_property("real_time_capture", True)
    spawn(unreal.VolumetricCloud, (0, 0, 0), label="Clouds")
    spawn(unreal.ExponentialHeightFog, (0, 0, 0), label="Fog")
    ppv = spawn(unreal.PostProcessVolume, (0, 0, 0), label="PostProcess")
    ppv.set_editor_property("unbound", True)

    # Suelo 400 × 400 m y bloques que marcan los edificios.
    blockout("Ground", (0, 0, 0), (400, 400, 1), "/Engine/BasicShapes/Plane.Plane")
    blockout("Store_24h", (3000, 0, 250), (12, 10, 5))
    blockout("Safehouse", (-4000, 3000, 250), (8, 8, 5))
    blockout("PoliceStation", (-3000, -4000, 400), (20, 14, 8))
    blockout("Ramp", (0, 2500, 100), (6, 10, 2))

    nav = spawn(unreal.NavMeshBoundsVolume, (0, 0, 0), label="NavMeshBounds")
    nav.set_actor_scale3d(unreal.Vector(200, 200, 20))

    # Puntos de aparición por equipo (las etiquetas las usa ACVRGameMode).
    for tag, loc in (("Robbers", (-3500, 2000, 120)), ("Robbers", (-3300, 2200, 120)),
                     ("Police", (-3000, -2800, 120)), ("Police", (-2800, -2800, 120)),
                     ("Jail", (-3200, -4600, 120)), ("Hospital", (4000, -3000, 120))):
        ps = spawn(unreal.PlayerStart, loc, label="PlayerStart_" + tag)
        ps.set_editor_property("player_start_tag", tag)

    # Tienda 24h atracable (fase 1: mantener E; fase 2: saquear dentro de la zona).
    heist = spawn(unreal.CVRHeistTarget, (3000, -550, 100), label="Heist_Store24h")
    row = unreal.DataTableRowHandle()
    row.set_editor_property("data_table", heists_table)
    row.set_editor_property("row_name", "ConvenienceStore")
    heist.set_editor_property("heist_row", row)
    heist.set_editor_property("stage_locations", [unreal.Vector(0, 0, 0), unreal.Vector(0, 0, 0)])

    # Piso franco (tecla F): blanquear el botín con 0 estrellas.
    spawn(unreal.CVRSafehouse, (-4000, 2550, 100), label="Safehouse_Desk")

    levels.save_current_level()
    log("Mapa creado: " + MAP_PATH)


def main():
    heists = make_datatable("DT_Heists", "/Script/CopsVsRobbers.CVRHeistDefinition", "DT_Heists.json")
    make_datatable("DT_Shop", "/Script/CopsVsRobbers.CVRShopItem", "DT_Shop.json")
    build_map(heists)
    if not eal.does_asset_exist("/Game/Characters/Mannequins/Meshes/SKM_Manny"):
        unreal.log_warning("[CVR setup] Falta el maniquí: Content Browser → Add → Add Feature or Content Pack → "
                           "Third Person. Sin él el personaje no tendrá malla.")
    log("Listo.")


main()
