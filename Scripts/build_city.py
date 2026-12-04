"""
Generador de ciudad para Policías vs Ladrones (UE 5.8 + pack "City Sample Buildings").

Crea el mapa /Game/Maps/L_City:
  * Cuadrícula de manzanas con calles, aceras y marcas viales.
  * Edificios reales del pack (Packed Level Actors "BPP_*") repartidos por distritos:
      centro financiero (torres) · comercial (altura media) · residencial e industrial (bajos).
  * Lugares jugables: atracos (banco, joyería, museo, electrónica, tiendas 24h, gasolineras),
    comisaría, hospital, cárcel, piso franco, garajes, armerías y puntos de aparición.
  * Carriles de tráfico en los dos sentidos, conectados en cada cruce, y gestor de población.

Uso: Herramientas → Ejecutar script de Python… → Scripts/build_city.py
Requisitos: pack City Sample Buildings en /Game/CitySampleBuildings y haber ejecutado antes
Scripts/setup_sandbox.py (DataTables y BP_Veh_*). Para regenerar, borra /Game/Maps/L_City.
"""
import math
import random
import re

import unreal

# ------------------------------------------------------------------ Ajustes
MAP_PATH = "/Game/Maps/L_City"
PACK_ROOT = "/Game/CitySampleBuildings/Building/Library"
GRID = 5                 # manzanas por lado (súbelo si tu PC va sobrado; bájalo si falta memoria de vídeo)
STYLES = ("SF", "NY")    # estilos del pack: SF (San Francisco), NY (Nueva York), CH (Chicago, el que más memoria usa)
ROAD = 2400.0            # ancho de calle de bordillo a bordillo (cm)
SIDEWALK = 400.0         # ancho de acera (cm)
CURB = 15.0              # altura de la acera (cm)
SEED = 2026              # misma semilla = misma ciudad

eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
mel = unreal.MaterialEditingLibrary
rng = random.Random(SEED)
CUBE = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")  # 100 x 100 x 100 cm


def log(msg):
    unreal.log("[CVR ciudad] " + msg)


def vec(x, y, z=0.0):
    return unreal.Vector(float(x), float(y), float(z))


# ------------------------------------------------------------------ Materiales sencillos (calle)
def make_material(name, color, roughness, emissive=0.0):
    path = "/Game/City/Materials/" + name
    if eal.does_asset_exist(path):
        return eal.load_asset(path)
    mat = asset_tools.create_asset(name, "/Game/City/Materials", unreal.Material, unreal.MaterialFactoryNew())
    col = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -400, 0)
    col.set_editor_property("constant", unreal.LinearColor(*color, 1.0))
    mel.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -400, 200)
    rough.set_editor_property("r", roughness)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    if emissive > 0.0:
        em = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -400, 400)
        em.set_editor_property("constant", unreal.LinearColor(color[0] * emissive, color[1] * emissive, color[2] * emissive, 1.0))
        mel.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


def box(label, center, size, material, folder):
    """Caja de geometría (calles, aceras, marcas). size en cm."""
    a = actors.spawn_actor_from_class(unreal.StaticMeshActor, center)
    a.set_actor_label(label)
    comp = a.static_mesh_component
    comp.set_static_mesh(CUBE)
    comp.set_material(0, material)
    a.set_actor_scale3d(vec(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
    a.set_folder_path(folder)
    return a


# ------------------------------------------------------------------ Catálogo de edificios del pack
def geometry_bounds(actor):
    """Caja de la geometría visible del edificio, ignorando componentes vacíos o desproporcionados
    (la caja del actor completo a veces incluye cosas que no se ven y lo hacía flotar o hundirse)."""
    lo, hi = None, None
    for comp in actor.get_components_by_class(unreal.StaticMeshComponent):
        if not comp.is_visible():
            continue
        origin, extent, _ = unreal.SystemLibrary.get_component_bounds(comp)
        if extent.x <= 1 or extent.z <= 1 or extent.x > 15000 or extent.y > 15000 or extent.z > 40000:
            continue
        cmin = vec(origin.x - extent.x, origin.y - extent.y, origin.z - extent.z)
        cmax = vec(origin.x + extent.x, origin.y + extent.y, origin.z + extent.z)
        if lo is None:
            lo, hi = cmin, cmax
        else:
            lo = vec(min(lo.x, cmin.x), min(lo.y, cmin.y), min(lo.z, cmin.z))
            hi = vec(max(hi.x, cmax.x), max(hi.y, cmax.y), max(hi.z, cmax.z))
    return lo, hi


def measure_buildings():
    """Coloca cada edificio un momento para medirlo; devuelve lista de dicts con su tamaño."""
    found = []
    for path in eal.list_assets(PACK_ROOT, recursive=True, include_folder=False):
        name = path.split("/")[-1].split(".")[0]
        # BPP_* = edificio completo empaquetado. Las variantes "_Level01_" son solo la planta baja.
        if not name.startswith("BPP_") or "_Level01_" in name:
            continue
        # Piezas sueltas (entradas, cúpulas, tejados): no son edificios completos.
        if re.search(r"Entrance|Dome|Roof", name, re.IGNORECASE):
            continue
        # Solo los estilos elegidos: cada estilo carga sus texturas (memoria de vídeo).
        kits = set(re.findall(r"(CH|NY|SF)[A-J]", name))
        if not kits or not kits.issubset(set(STYLES)):
            continue
        cls = eal.load_blueprint_class(path.split(".")[0])
        if not cls:
            continue
        a = actors.spawn_actor_from_class(cls, vec(0, 0, -100000))
        if not a:
            continue
        pivot = a.get_actor_location()
        box_min, box_max = geometry_bounds(a)
        actors.destroy_actor(a)
        if box_min is None:
            continue
        w, d, h = box_max.x - box_min.x, box_max.y - box_min.y, box_max.z - box_min.z
        if w < 600 or h < 600:
            continue
        found.append({
            "name": name, "cls": cls, "w": w, "d": d, "h": h,
            # desplazamiento del centro de la base (geometría real) respecto al punto de colocación
            "off": vec((box_min.x + box_max.x) / 2 - pivot.x, (box_min.y + box_max.y) / 2 - pivot.y, box_min.z - pivot.z),
        })
    found.sort(key=lambda b: b["h"])
    for b in found:
        log("%-55s %5.0f x %5.0f x %5.0f m  (base %+.1f m)" % (b["name"], b["w"] / 100, b["d"] / 100, b["h"] / 100, b["off"].z / 100))
    return found


# ------------------------------------------------------------------ Distritos
def district(i, j):
    """Centro = financiero; anillo = comercial; esquina SO = industrial; resto = residencial."""
    c = (GRID - 1) / 2.0
    dist = max(abs(i - c), abs(j - c))
    if dist <= 0.5 or (GRID > 4 and dist <= 1.0 and (i + j) % 2 == 0):
        return "financiero"
    if i <= 1 and j <= 1:
        return "industrial"
    if dist <= 1.5:
        return "comercial"
    return "residencial"


def height_pool(buildings, kind):
    """Edificios preferidos por distrito (ordenados por altura)."""
    n = len(buildings)
    if kind == "financiero":
        return buildings[int(n * 0.6):]
    if kind == "comercial":
        return buildings[int(n * 0.25):int(n * 0.85)]
    if kind == "industrial":
        longs = [b for b in buildings if "Long" in b["name"]]
        return longs or buildings[:max(1, int(n * 0.5))]
    return buildings[:max(1, int(n * 0.6))]


def choose_fitting(buildings, kind, max_along, max_depth):
    """Elige un edificio que quepa (probando las dos orientaciones). Devuelve (edificio, girado 90°) o None."""
    def options(pool):
        out = []
        for b in pool:
            if b["w"] <= max_along and b["d"] <= max_depth:
                out.append((b, False))
            if b["d"] <= max_along and b["w"] <= max_depth:
                out.append((b, True))
        return out
    opts = options(height_pool(buildings, kind)) or options(buildings)
    return rng.choice(opts) if opts else None


def fill_block(buildings, kind, cx, cy, block, big=False):
    """Llena la manzana con dos hileras de edificios pegados, una mirando a cada calle (norte y sur).
    En el centro financiero y en los edificios especiales se prueba antes una torre que ocupe la manzana."""
    inner = block - 2 * SIDEWALK
    placed = 0
    if big or (kind == "financiero" and rng.random() < 0.5):
        pick = choose_fitting(buildings, kind, inner, inner)
        if pick and max(pick[0]["w"], pick[0]["d"]) > inner * 0.6:
            b, rot = pick
            place_building(b, cx, cy, (90.0 if rot else 0.0) + rng.choice([0.0, 180.0]))
            return 1

    depth_max = inner / 2 - 100
    for side in (-1, 1):                              # hilera sur (-Y) y norte (+Y)
        cursor = -inner / 2
        misses = 0
        while cursor < inner / 2 - 800 and misses < 3:
            remaining = inner / 2 - cursor
            pick = choose_fitting(buildings, kind, remaining, depth_max)
            if not pick:
                misses += 1
                cursor += 600                         # hueco pequeño: se salta (queda como callejón)
                continue
            b, rot = pick
            along = b["d"] if rot else b["w"]
            depth = b["w"] if rot else b["d"]
            x = cx + cursor + along / 2
            y = cy + side * (inner / 2 - depth / 2)   # pegado a la acera
            yaw = (90.0 if rot else 0.0) + (0.0 if side < 0 else 180.0)
            place_building(b, x, y, yaw)
            placed += 1
            cursor += along + 150                     # 1,5 m entre edificios
    return placed


def place_building(b, cx, cy, yaw):
    loc = vec(cx, cy, CURB)
    a = actors.spawn_actor_from_class(b["cls"], loc, unreal.Rotator(0, 0, yaw))
    # recolocar para que el centro de la base quede en el centro de la manzana
    off = unreal.MathLibrary.rotate_angle_axis(b["off"], yaw, vec(0, 0, 1))
    a.set_actor_location(vec(cx - off.x, cy - off.y, CURB - off.z), False, True)
    a.set_actor_label("Bldg_" + b["name"])
    a.set_folder_path("City/Buildings")
    return a


# ------------------------------------------------------------------ Lugares jugables
def heist(label, row, loc, yaw, table):
    h = actors.spawn_actor_from_class(unreal.CVRHeistTarget, loc, unreal.Rotator(0, 0, yaw))
    h.set_actor_label(label)
    handle = unreal.DataTableRowHandle()
    handle.set_editor_property("data_table", table)
    handle.set_editor_property("row_name", row)
    h.set_editor_property("heist_row", handle)
    h.set_folder_path("Gameplay/Heists")
    return h


def player_start(tag, loc, yaw=0.0):
    ps = actors.spawn_actor_from_class(unreal.PlayerStart, vec(loc.x, loc.y, loc.z + 120), unreal.Rotator(0, 0, yaw))
    ps.set_editor_property("player_start_tag", tag)
    ps.set_actor_label("Start_" + tag)
    ps.set_folder_path("Gameplay/Starts")
    return ps


# ------------------------------------------------------------------ Generación
def build():
    if eal.does_asset_exist(MAP_PATH):
        unreal.log_warning("[CVR ciudad] %s ya existe. Bórralo en el Almacén de contenido para regenerarlo." % MAP_PATH)
        return
    heists_table = eal.load_asset("/Game/Data/DT_Heists")
    if not heists_table:
        unreal.log_error("[CVR ciudad] Falta /Game/Data/DT_Heists: ejecuta antes Scripts/setup_sandbox.py.")
        return

    levels.new_level(MAP_PATH)
    buildings = measure_buildings()
    if not buildings:
        unreal.log_error("[CVR ciudad] No se encontraron edificios BPP_* en " + PACK_ROOT)
        levels.save_current_level()
        return

    # Tamaño de manzana según los edificios disponibles (cabe ~el 80 % de ellos)
    sizes = sorted(max(b["w"], b["d"]) for b in buildings)
    BLOCK = max(5000.0, min(9000.0, sizes[int(len(sizes) * 0.8)] + 2 * SIDEWALK + 400))
    CELL = BLOCK + ROAD
    HALF = GRID * CELL / 2.0
    log("Manzana %.0f m, calle %.0f m, ciudad %.0f x %.0f m" % (BLOCK / 100, ROAD / 100, GRID * CELL / 100, GRID * CELL / 100))

    def block_center(i, j):
        return (-HALF + ROAD / 2 + BLOCK / 2 + i * CELL, -HALF + ROAD / 2 + BLOCK / 2 + j * CELL)

    asphalt = make_material("M_CVR_Asphalt", (0.035, 0.036, 0.04), 0.55)
    sidewalk = make_material("M_CVR_SidewalkDark", (0.16, 0.155, 0.15), 0.85)
    paint = make_material("M_CVR_RoadPaint", (0.85, 0.82, 0.7), 0.6)

    # Iluminación (Lumen): sol, cielo físico, nubes, niebla
    sun = actors.spawn_actor_from_class(unreal.DirectionalLight, vec(0, 0, 50000), unreal.Rotator(0, -38, 50))
    sun.set_actor_label("Sun")
    sun.light_component.set_editor_property("atmosphere_sun_light", True)
    sun.light_component.set_editor_property("intensity", 8.0)
    actors.spawn_actor_from_class(unreal.SkyAtmosphere, vec(0, 0, 0)).set_actor_label("SkyAtmosphere")
    sky = actors.spawn_actor_from_class(unreal.SkyLight, vec(0, 0, 1000))
    sky.set_actor_label("SkyLight")
    sky.light_component.set_editor_property("real_time_capture", True)
    actors.spawn_actor_from_class(unreal.VolumetricCloud, vec(0, 0, 0)).set_actor_label("Clouds")
    fog = actors.spawn_actor_from_class(unreal.ExponentialHeightFog, vec(0, 0, 0))
    fog.set_actor_label("Fog")
    ppv = actors.spawn_actor_from_class(unreal.PostProcessVolume, vec(0, 0, 0))
    ppv.set_actor_label("PostProcess")
    ppv.set_editor_property("unbound", True)
    pp = ppv.get_editor_property("settings")
    pp.set_editor_property("override_auto_exposure_bias", True)
    pp.set_editor_property("auto_exposure_bias", -0.8)          # la imagen salía quemada
    ppv.set_editor_property("settings", pp)

    # Asfalto de toda la ciudad + aceras por manzana
    box("Asphalt", vec(0, 0, -50), (GRID * CELL + ROAD * 2, GRID * CELL + ROAD * 2, 100), asphalt, "City/Streets")
    for i in range(GRID):
        for j in range(GRID):
            cx, cy = block_center(i, j)
            box("Sidewalk_%d_%d" % (i, j), vec(cx, cy, CURB / 2), (BLOCK, BLOCK, CURB), sidewalk, "City/Streets")

    # Marcas viales: línea central de cada tramo (una caja por tramo, barato)
    for k in range(GRID + 1):
        line = -HALF + k * CELL                       # eje de calle
        for s in range(GRID):
            mid = -HALF + ROAD / 2 + BLOCK / 2 + s * CELL
            box("LineX_%d_%d" % (k, s), vec(mid, line, 1), (BLOCK - 600, 25, 2), paint, "City/Streets")
            box("LineY_%d_%d" % (k, s), vec(line, mid, 1), (25, BLOCK - 600, 2), paint, "City/Streets")

    # ------------------------------------------------ Edificios y lugares especiales
    c = GRID // 2
    special = {
        (c, c): "bank", (c - 1, c): "jewelry", (c, c - 1): "electronics", (c - 1, c - 1): "museum",
        (c + 1, c): "police", (c + 1, c - 1): "hospital", (0, 0): "safehouse",
        (GRID - 1, 0): "store", (0, GRID - 1): "store", (GRID - 1, GRID - 1): "gas", (1, GRID - 1): "gas",
    }
    dome = (next((b for b in buildings if "Hero_SFB" in b["name"]), None)
            or next((b for b in buildings if "SFB" in b["name"]), None))
    front_offset = BLOCK / 2 - SIDEWALK / 2         # punto en la acera, delante de la fachada

    total_buildings = 0
    for i in range(GRID):
        for j in range(GRID):
            cx, cy = block_center(i, j)
            role = special.get((i, j))
            kind = district(i, j)
            if role == "gas":
                pass                                  # gasolinera: solar con marquesina (más abajo)
            elif role == "museum" and dome:
                place_building(dome, cx, cy, 0.0)
                total_buildings += 1
            else:
                total_buildings += fill_block(buildings, kind, cx, cy, BLOCK, big=role in ("bank", "police", "hospital"))

            # Puerta en la acera del lado +X de la manzana (mirando a la calle)
            door = vec(cx + front_offset, cy, CURB + 100)
            if role == "bank":
                heist("Heist_Bank", "Bank", door, 180, heists_table)
            elif role == "jewelry":
                heist("Heist_Jewelry", "Jewelry", door, 180, heists_table)
            elif role == "electronics":
                heist("Heist_Electronics", "Electronics", door, 180, heists_table)
            elif role == "museum":
                heist("Heist_Museum", "Museum", door, 180, heists_table)
            elif role == "store":
                heist("Heist_Store_%d_%d" % (i, j), "ConvenienceStore", door, 180, heists_table)
            elif role == "gas":
                # Marquesina sencilla y surtidores
                box("GasCanopy_%d_%d" % (i, j), vec(cx, cy, 600), (1800, 1200, 60), sidewalk, "City/GasStations")
                for px in (-500, 500):
                    box("GasPump_%d_%d_%d" % (i, j, px), vec(cx + px, cy, 120), (100, 60, 200), paint, "City/GasStations")
                heist("Heist_Gas_%d_%d" % (i, j), "GasStation", vec(cx + 900, cy, CURB + 100), 180, heists_table)
            elif role == "police":
                for n in range(3):
                    player_start("Police", vec(cx + front_offset, cy - 400 + n * 400, CURB), 0)
                player_start("Jail", vec(cx - front_offset, cy, CURB), 0)
                arm = actors.spawn_actor_from_class(unreal.CVRSupplyStation, door)
                arm.set_editor_property("team", unreal.CVRTeam.POLICE)
                arm.set_actor_label("Armory_Police")
                g = actors.spawn_actor_from_class(unreal.CVRGarage, vec(cx + front_offset, cy + BLOCK / 3, CURB + 100), unreal.Rotator(0, 0, 0))
                g.set_editor_property("team", unreal.CVRTeam.POLICE)
                g.set_actor_label("Garage_Police")
                set_default_vehicle(g, "default_police_vehicle", "Veh_Pol_Patrol")
            elif role == "hospital":
                player_start("Hospital", door, 0)
            elif role == "safehouse":
                for n in range(3):
                    player_start("Robbers", vec(cx + front_offset, cy - 400 + n * 400, CURB), 0)
                sh = actors.spawn_actor_from_class(unreal.CVRSafehouse, door)
                sh.set_actor_label("Safehouse")
                arm = actors.spawn_actor_from_class(unreal.CVRSupplyStation, vec(cx + front_offset, cy - BLOCK / 3, CURB + 100))
                arm.set_editor_property("team", unreal.CVRTeam.ROBBERS)
                arm.set_actor_label("Armory_Robbers")
                g = actors.spawn_actor_from_class(unreal.CVRGarage, vec(cx + front_offset, cy + BLOCK / 3, CURB + 100), unreal.Rotator(0, 0, 0))
                g.set_editor_property("team", unreal.CVRTeam.ROBBERS)
                g.set_actor_label("Garage_Robbers")
                set_default_vehicle(g, "default_robber_vehicle", "Veh_Rob_Compact")

    # ------------------------------------------------ Tráfico: carriles en ambos sentidos
    build_traffic(HALF, CELL)

    # Navegación para peatones e IA
    nav = actors.spawn_actor_from_class(unreal.NavMeshBoundsVolume, vec(0, 0, 0))
    nav.set_actor_scale3d(vec(GRID * CELL / 200.0 + 10, GRID * CELL / 200.0 + 10, 50))
    nav.set_actor_label("NavMeshBounds")

    levels.save_current_level()
    log("Edificios colocados: %d (de %d modelos disponibles)" % (total_buildings, len(buildings)))
    log("Ciudad creada: " + MAP_PATH + "  (Construir → Construir rutas si la navegación no aparece)")


def set_default_vehicle(garage, prop, vehicle_id):
    path = "/Game/Vehicles/BP_%s.BP_%s_C" % (vehicle_id, vehicle_id)
    cls = unreal.load_class(None, path)
    if cls:
        garage.set_editor_property(prop, cls)


def build_traffic(HALF, CELL):
    LANE_OFFSET = ROAD / 4                    # centro de cada sentido
    STOP = ROAD / 2 + 200                     # los carriles empiezan/acaban antes del cruce
    lanes_from = {}                           # (ix, iy) -> carriles que salen de ese cruce
    lanes = []

    def node(ix, iy):
        return (-HALF + ix * CELL, -HALF + iy * CELL)

    # Semáforos en los cruces interiores (los del borde de la ciudad no tienen)
    lights = {}
    for ix in range(1, GRID):
        for iy in range(1, GRID):
            nx, ny = node(ix, iy)
            tl = actors.spawn_actor_from_class(unreal.CVRTrafficLight, vec(nx, ny, CURB))
            tl.set_actor_label("TrafficLight_%d_%d" % (ix, iy))
            tl.set_folder_path("City/Traffic")
            tl.set_editor_property("cycle_offset", float((ix * 7 + iy * 3) % 11))
            lights[(ix, iy)] = tl

    def make_lane(a, b, label):
        (ax, ay), (bx, by) = node(*a), node(*b)
        dx, dy = (bx - ax) / CELL, (by - ay) / CELL       # dirección unitaria
        ox, oy = -dy * LANE_OFFSET, dx * LANE_OFFSET       # circular por la derecha
        p0 = vec(ax + dx * STOP + ox, ay + dy * STOP + oy, 10)
        p1 = vec(bx - dx * STOP + ox, by - dy * STOP + oy, 10)
        lane = actors.spawn_actor_from_class(unreal.CVRTrafficLane, p0)
        lane.set_actor_label(label)
        lane.set_folder_path("City/Traffic")
        spline = lane.get_editor_property("spline")
        spline.set_spline_points([p0, p1], unreal.SplineCoordinateSpace.WORLD, True)
        lane.set_editor_property("along_x", abs(dx) > 0.5)
        if b in lights:
            lane.set_editor_property("end_light", lights[b])
        lanes.append((lane, a, b))
        lanes_from.setdefault(a, []).append((lane, b))

    for ix in range(GRID + 1):
        for iy in range(GRID + 1):
            if ix < GRID:
                make_lane((ix, iy), (ix + 1, iy), "Lane_X_%d_%d_f" % (ix, iy))
                make_lane((ix + 1, iy), (ix, iy), "Lane_X_%d_%d_b" % (ix, iy))
            if iy < GRID:
                make_lane((ix, iy), (ix, iy + 1), "Lane_Y_%d_%d_f" % (ix, iy))
                make_lane((ix, iy + 1), (ix, iy), "Lane_Y_%d_%d_b" % (ix, iy))

    # Conectar: al final de un carril se puede seguir por cualquiera que salga de ese cruce salvo dar la vuelta
    for lane, a, b in lanes:
        nxt = [l for l, dest in lanes_from.get(b, []) if dest != a]
        lane.set_editor_property("next_lanes", nxt)

    pop = actors.spawn_actor_from_class(unreal.CVRPopulationManager, vec(0, 0, 0))
    pop.set_actor_label("PopulationManager")
    traffic = []
    for vid in ("Veh_Rob_Compact", "Veh_Rob_Luxury", "Veh_Rob_Van", "Veh_Rob_Offroad"):
        cls = unreal.load_class(None, "/Game/Vehicles/BP_%s.BP_%s_C" % (vid, vid))
        if cls:
            traffic.append(cls)
    pop.set_editor_property("traffic_classes", traffic)
    pop.set_editor_property("max_traffic_vehicles", 25)
    police_cls = unreal.load_class(None, "/Game/Vehicles/BP_Veh_Pol_Patrol.BP_Veh_Pol_Patrol_C")
    if police_cls:
        pop.set_editor_property("police_npc_class", police_cls)
        pop.set_editor_property("max_npc_police", 4)
    log("Tráfico: %d carriles, %d semáforos, %d modelos de coche, patrullas IA: %s"
        % (len(lanes), len(lights), len(traffic), "sí" if police_cls else "no (falta BP_Veh_Pol_Patrol)"))


build()
