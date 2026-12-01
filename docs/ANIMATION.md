# Animación de personajes (Fase 2)

El C++ ya calcula todas las variables que necesita un Animation Blueprint (`UCVRAnimInstance`).
En el editor solo hay que construir el grafo con animaciones de calidad.

## Fuente de animaciones recomendada

* **Game Animation Sample** de Epic (gratis en Fab): más de 500 animaciones de locomoción con
  *Motion Matching*, compatibles con el esqueleto del maniquí de UE5.
* Para armas: packs de animación de pistola, rifle y subfusil compatibles con el maniquí de UE5 (Fab),
  o captura de movimiento propia.

Mientras tanto, el personaje usa automáticamente `SKM_Manny` + `ABP_Manny` (pack *Third Person*) si su
Blueprint no tiene malla asignada (`FallbackMesh` / `FallbackAnimClass` en `ACVRCharacter`).

## Crear el AnimBP

1. Duplicar `ABP_Manny` → `ABP_CVRCharacter`, y en *File → Reparent Blueprint* elegir `CVRAnimInstance`.
2. Variables disponibles (solo lectura, ya calculadas en C++):

| Variable | Uso |
|---|---|
| `Speed`, `Direction` | Blendspace 2D de locomoción con estrafeo (arma desenfundada) |
| `bIsInAir`, `bIsAccelerating`, `bIsSprinting`, `Lean` | Saltos, arranque y parada, carrera, inclinación al girar |
| `bWeaponDrawn`, `bAiming`, `WeaponType`, `bReloading` | Capa superior del cuerpo por tipo de arma (*Layered blend per bone* desde `spine_01`) |
| `AimPitch`, `AimYaw` | *Aim Offset* por tipo de arma |
| `CharacterState` | Aturdido (táser), caído, esposado |
| `bInVehicle`, `bIsDriver` | Pose sentada (conducir / pasajero) |

3. Máquina de estados de locomoción: `Idle/Move` (blendspace) → `JumpStart` → `Fall` → `Land`.
   Con `bInVehicle` se pasa a la pose `Sit_Drive` o `Sit_Passenger`.
4. Montajes (slot `DefaultSlot` y `UpperBody`): los asigna cada `BP_Weapon_*`
   (`EquipMontage`, `HolsterMontage`, `ReloadMontage`, `FireMontage`) y el personaje
   (`StunnedMontage`, `CuffedMontage`). El C++ ya los reproduce y replica.
5. En `BP_Police` / `BP_Robber`: *Mesh → Anim Class = ABP_CVRCharacter*.
