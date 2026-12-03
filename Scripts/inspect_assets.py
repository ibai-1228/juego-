"""
Analiza el contenido importado (p. ej. City Sample Buildings) y escribe un informe en
Saved/CVR_AssetReport.txt para preparar el generador de ciudad.

Uso: Herramientas → Ejecutar script de Python… → Scripts/inspect_assets.py
No modifica nada del proyecto: solo lee el registro de assets.
"""
import os
from collections import Counter, defaultdict

import unreal

registry = unreal.AssetRegistryHelpers.get_asset_registry()
PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
REPORT = os.path.join(PROJECT_DIR, "Saved", "CVR_AssetReport.txt")

# Carpetas propias del juego / plantillas de Epic que no interesan para la ciudad.
IGNORED_ROOTS = {"Data", "Maps", "Vehicles", "Characters", "VehicleTemplate", "ThirdPerson",
                 "StarterContent", "Input", "LevelPrototyping", "Collections", "Developers", "__ExternalActors__",
                 "__ExternalObjects__"}

lines = []


def out(text=""):
    lines.append(text)


def class_name(data):
    return str(data.asset_class_path.asset_name)


all_assets = registry.get_assets_by_path("/Game", recursive=True)
by_root = defaultdict(list)
for a in all_assets:
    parts = str(a.package_path).split("/")
    root = parts[2] if len(parts) > 2 else ""
    if root and root not in IGNORED_ROOTS:
        by_root[root].append(a)

out("=== CARPETAS DE CONTENIDO IMPORTADO ===")
for root, assets in sorted(by_root.items(), key=lambda kv: -len(kv[1])):
    counts = Counter(class_name(a) for a in assets)
    out(f"/Game/{root}: {len(assets)} assets  ->  " + ", ".join(f"{k} {v}" for k, v in counts.most_common(8)))

out("")
out("=== SUBCARPETAS (2 niveles, con número de assets) ===")
sub = Counter()
for root, assets in by_root.items():
    for a in assets:
        parts = str(a.package_path).split("/")
        sub["/".join(parts[:5])] += 1
for path, n in sorted(sub.items()):
    out(f"{path}  ({n})")

# Posibles edificios completos: Blueprints, Level Instances y Packed Level Actors.
out("")
out("=== BLUEPRINTS / LEVEL INSTANCES / MAPAS (posibles edificios completos) ===")
for root, assets in by_root.items():
    for a in assets:
        c = class_name(a)
        if c in ("Blueprint", "World", "LevelInstance", "PackedLevelActor") or "Level" in c:
            out(f"{c:20s} {a.package_name}")

# Mallas estáticas: tamaño para distinguir módulos de fachada de edificios enteros.
out("")
out("=== MALLAS ESTÁTICAS MÁS GRANDES (ancho x fondo x alto en metros) ===")
meshes = []
for root, assets in by_root.items():
    for a in assets:
        if class_name(a) != "StaticMesh":
            continue
        mesh = unreal.EditorAssetLibrary.load_asset(str(a.package_name))
        if not mesh:
            continue
        box = mesh.get_bounding_box()
        size = box.max - box.min
        meshes.append((size.z, size.x, size.y, str(a.package_name)))
meshes.sort(reverse=True)
for z, x, y, name in meshes[:150]:
    out(f"{x / 100:7.1f} x {y / 100:7.1f} x {z / 100:7.1f}   {name}")
out("")
out(f"Total mallas estáticas analizadas: {len(meshes)}")

# Ejemplos de nombres de módulos (para detectar el sistema de piezas: muros, esquinas, tejados...)
out("")
out("=== EJEMPLOS DE NOMBRES DE MALLAS (300 primeros por orden alfabético) ===")
for _, _, _, name in sorted(meshes, key=lambda m: m[3])[:300]:
    out(name)

os.makedirs(os.path.dirname(REPORT), exist_ok=True)
with open(REPORT, "w", encoding="utf-8") as f:
    f.write("\n".join(lines))
unreal.log(f"[CVR] Informe escrito en {REPORT}")
