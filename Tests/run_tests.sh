#!/usr/bin/env bash
# Compila y ejecuta las pruebas del núcleo de reglas sin Unreal Engine.
set -euo pipefail
cd "$(dirname "$0")"
SRC=../Source/CopsVsRobbers/Rules
OUT="${TMPDIR:-/tmp}/cvr_rules_tests"
${CXX:-g++} -std=c++20 -O1 -Wall -Wextra -Werror -fsanitize=address,undefined \
  RulesTests.cpp "$SRC/CVREconomyLedger.cpp" "$SRC/CVRArrestRules.cpp" "$SRC/CVRProgressionRules.cpp" "$SRC/CVRKeyBindings.cpp" "$SRC/CVRVehicleTuning.cpp" "$SRC/CVRTrafficRules.cpp" -o "$OUT"
"$OUT"
