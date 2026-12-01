#!/usr/bin/env bash
# Tabla de equilibrio de vehículos (valoraciones 0-100 de serie y al máximo, coste total de mejoras)
# a partir de Content/Data/DT_Shop.json, usando el mismo código de reglas que el juego.
set -euo pipefail
cd "$(dirname "$0")/.."
OUT="${TMPDIR:-/tmp}/cvr_vehicle_balance"
python3 - "$OUT.cpp" <<'PY'
import json, sys
d = [i for i in json.load(open('Content/Data/DT_Shop.json')) if i['Category'] == 'Vehicle']
keys = ['TorqueNm','TopSpeedKmh','MassKg','BrakeTorque','TireGrip','DragCoefficient','Durability','Stability']
rows = "\n".join('{"%s",%d,{%s}},' % (i['DisplayName'], i['Price'], ",".join(str(i['Stats'][k]) for k in keys)) for i in d)
open(sys.argv[1], 'w').write('''#include "Source/CopsVsRobbers/Rules/CVRVehicleTuning.h"
#include <cstdio>
using namespace CVR;
struct R { const char* N; long P; FVehicleBaseStats B; };
int main() {
  R rows[] = {%s};
  FVehicleUpgrades Max; for (int i = 0; i < NumVehicleSlots; ++i) Max.Set((EVehicleSlot)i, 3);
  printf("%%-16s %%6s | Vel Acel Man Fren Res | máx: Vel Acel Man Fren Res | coste mejoras\\n", "", "Precio");
  for (auto& r : rows) {
    auto a = ComputeRatings(ComputeTuning(r.B, {})); auto b = ComputeRatings(ComputeTuning(r.B, Max)); long c = 0;
    for (int s = 0; s < NumVehicleSlots; ++s) for (int l = 1; l <= 3; ++l) c += UpgradePrice(r.P, (EVehicleSlot)s, l);
    printf("%%-16s %%6ld | %%3d %%4d %%3d %%4d %%3d |      %%3d %%4d %%3d %%4d %%3d | %%ld\\n", r.N, r.P,
      a.Speed, a.Acceleration, a.Handling, a.Braking, a.Durability, b.Speed, b.Acceleration, b.Handling, b.Braking, b.Durability, c);
  }
}''' % rows)
PY
${CXX:-g++} -std=c++20 -I. "$OUT.cpp" Source/CopsVsRobbers/Rules/CVRVehicleTuning.cpp -o "$OUT"
"$OUT"
