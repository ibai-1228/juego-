# Policías vs Ladrones (UE 5.5, C++)

Base de código de un juego multijugador en tercera persona de policías contra ladrones con mundo abierto.
Este repositorio contiene **la lógica de juego en C++ con sistemas conectados entre sí**. El arte (ciudad,
personajes, animaciones, vehículos, efectos) y la interfaz se crean en el editor sobre estas clases.

> **Estado:** el núcleo de reglas (economía, arrestos, asistencias, progresión, compras) está
> **compilado y probado** (`Tests/run_tests.sh`, 17 pruebas). El código que depende de Unreal está escrito
> para UE 5.5 pero **todavía no se ha compilado en el motor**: el primer paso es abrir el proyecto,
> compilar y corregir lo que señale el compilador. Arquitectura completa y estado por fase en
> [ARCHITECTURE.md](ARCHITECTURE.md).

## Pruebas

```bash
./Tests/run_tests.sh
```

No necesitan Unreal; se ejecutan también en GitHub Actions (`.github/workflows/rules-tests.yml`).

## Bucle de juego

```
Elegir bando ─┬─ LADRÓN ─ atraco (fases) ─ alarma ─ ★ nivel de búsqueda ─ huida en coche ─┐
              │                                  │                                       │
              │                          aviso por radio                         perder a la policía (0 ★)
              │                                  ▼                                       ▼
              └─ POLICÍA ─ responder ─ táser / derribar ─ esposar ─► recompensa   piso franco: blanquear
                                                          │                         ▼
                                          ladrón ─► cárcel (tiempo × ★)       banco ─► tienda / garaje
                                          pierde el botín encima              (armas, herramientas, coches,
                                                                              pintura, motor, blindaje)
```

## Sistemas implementados

| Sistema | Clases | Qué hace |
|---|---|---|
| Reglas / partida | `ACVRGameMode` | Selección y equilibrado de bandos, spawn por equipo (tags `Police`, `Robbers`, `Jail`, `Hospital`), arrestos, cárcel, hospital, bajada de estrellas si la policía no te ve, ciclo día/noche, tienda, guardado |
| Economía | `Rules/CVREconomyLedger`, `UCVREconomySubsystem` | Libro de cuentas del servidor: botín encima / banco, blanqueo, confiscación (mover, nunca copiar), multas, compras, claves anti-duplicación, historial |
| Arrestos | `Rules/CVRArrestRules` | El arrestador recibe el 100 % del botín + recompensa por estrella; los asistentes reparten un fondo adicional según su contribución (táser, daño, persecución con sirena) |
| Progresión y perfil | `Rules/CVRProgressionRules`, `ACVRPlayerState`, `UCVRProfileSubsystem` | XP por actividad de cada bando, niveles 1-100, requisitos de compra, estadísticas, guardado con almacén intercambiable |
| Alertas policiales | `ACVRGameState` | Avisos (atracos, disparos, coches robados) enviados solo a los policías |
| Personaje | `ACVRCharacter` | Cámara al hombro, apuntado con zoom, sprint, desenfundar y enfundar, inventario de armas, interacción mantenida (servidor), estados *Normal/Aturdido/Caído/Esposado*, desangrado, reanimar, arrestar, sin fuego amigo |
| Armas | `ACVRWeapon` | Disparo predicho en el cliente y validado en el servidor, semilla compartida para la dispersión, retroceso, cargador y reserva, recarga, caída del daño con la distancia, disparo a la cabeza, perdigones, táser, montajes de animación, efectos Niagara, ruido que asusta a los peatones |
| Atracos | `ACVRHeistTarget` + `DT_Heists` | Fases definidas en datos: **mantener**, **hackeo** (minijuego), **taladro** (se atasca y hay que defenderlo), **saqueo por zona**. Alarma con retardo o inmediata, estrellas, mínimo de policías, nivel requerido, reparto del botín, abandono y enfriamiento |
| Vehículos | `ACVRVehicle` | Chaos Vehicles, conductor y pasajeros, sirena, robar coches (forzar o atracar al conductor genera estrellas), daño por choques y disparos, coche destrozado, atropellos, pintura y mejoras de motor y blindaje |
| Tráfico | `ACVRTrafficLane`, `ACVRVehicle` (IA) | Carriles con *spline* y cruces, IA que sigue el carril, frena ante obstáculos y se detiene si hay pánico |
| Peatones | `ACVRPedestrian` | Pasean por la NavMesh, huyen de disparos y atracos, muerte con *ragdoll* replicada |
| Población | `ACVRPopulationManager` | Genera y retira peatones y tráfico en un anillo alrededor de los jugadores |
| Mundo | `ACVRSafehouse`, `ACVRSupplyStation`, `ACVRGarage` | Blanqueo (exige 0 estrellas), armería y tienda, garaje con el coche personalizado del jugador |
| Render | `Config/DefaultEngine.ini` | Lumen (GI y reflejos, RT por hardware), Nanite, Virtual Shadow Maps, DX12, Steam (AppID de pruebas 480) |

## Equilibrio inicial

* La **policía no puede arrestar a quien no tenga estrellas** y recibe una multa si le dispara.
* Para esposar, el ladrón debe estar **aturdido (táser)** o **caído**. El táser es la herramienta principal de la policía.
* Disparar a un policía da como mínimo 2★. Al desconectarse con estrellas se pierde el botín.
* El ladrón **no puede blanquear con estrellas**, así que cada atraco termina en una persecución.
* Bajarse del coche solo es posible por debajo de 30 km/h.
* Para atracar bancos, museos y joyerías hace falta un mínimo de policías conectados.

| Atraco | Dif. | Fases | Botín | ★ | Policías mín. | Nivel |
|---|---|---|---|---|---|---|
| Tienda 24h | 1 | Mantener → Saqueo | 1.500 | 1 | 0 | 1 |
| Gasolinera | 1 | Ganzúa → Caja fuerte | 2.500 | 1 | 0 | 1 |
| Electrónica | 2 | Hackeo → Saqueo | 6.000 | 2 | 1 | 3 |
| Joyería | 3 | Romper vitrinas (alarma inmediata) → Saqueo | 9.000 | 2 | 2 | 5 |
| Museo | 4 | Hackeo → Termita → Saqueo | 20.000 | 3 | 2 | 8 |
| Banco | 5 | Hackeo → Taladro 90 s (alarma) → Saqueo | 30.000 | 4 | 3 | 10 |

## Puesta en marcha en el editor

1. Clic derecho en `CopsVsRobbers.uproject` → *Generate Visual Studio project files* → compilar `Development Editor`.
2. **Datos:** importar `Content/Data/DT_Heists.json` (estructura `CVRHeistDefinition`) y `DT_Shop.json` (`CVRShopItem`) como DataTables.
3. **Input (Enhanced Input):** crear `IMC_OnFoot` / `IMC_Vehicle` y las acciones (`IA_Move`, `IA_Look`, `IA_Jump`, `IA_Sprint`, `IA_Interact`, `IA_Aim`, `IA_Fire`, `IA_Reload`, `IA_ToggleWeapon`, `IA_NextWeapon`, `IA_Throttle`, `IA_Brake`, `IA_Steer`, `IA_Handbrake`, `IA_Exit`, `IA_Siren`), y asignarlas en los Blueprints.
4. **Blueprints hijos:**
   * `BP_Police` y `BP_Robber` (de `CVRCharacter`): malla, AnimBP, sockets `hand_r_weapon` y `holster`, `DefaultWeapons` (policía: táser + pistola y `StartingArmor = 50`; ladrón: pistola y `DefaultTools = [Lockpick]`).
   * `BP_Weapon_*` (de `CVRWeapon`): malla con socket `Muzzle`, estadísticas, montajes y efectos.
   * `BP_Car_*` (de `CVRVehicle`): Chaos Vehicle con sockets de asiento `seat_driver`, `seat_fp`, `seat_rl` y `seat_rr`, y un material con el parámetro `BodyColor`.
   * `BP_GameMode` (de `CVRGameMode`): asignar las clases de personaje y `ShopTable`. Las recompensas de arresto se ajustan en *Rules / Arrest*.
   * `BP_PlayerController`: implementar `ShowTeamSelectionUI`, `OnPoliceAlert`, `OnNotify` y `ShowShopUI` con widgets UMG.
5. **Mapa:** `PlayerStart` con tag `Police`, `Robbers`, `Jail` y `Hospital`; colocar `CVRHeistTarget` (fila de la DataTable y puntos de cada fase), `CVRSafehouse`, `CVRSupplyStation` y `CVRGarage`, carriles `CVRTrafficLane` conectados, un `CVRPopulationManager` y un `NavMeshBoundsVolume`.
6. Iniciar el juego en el editor con 2–4 jugadores en modo *Listen Server*.

## Pendiente (hoja de ruta)

| Área | Trabajo |
|---|---|
| Ciudad | World Partition con distritos (financiero, residencial, comercial, industrial), autopistas e interiores; kits modulares Nanite (Megascans, City Sample) |
| Clima y día/noche | `BP_Sky` (SkyAtmosphere, Volumetric Clouds, lluvia con Niagara, calzada mojada) leyendo `ACVRGameState::TimeOfDayMinutes` |
| Animación | AnimBP con locomoción por *blendspace*, apuntado por *aim offset* por tipo de arma, Motion Matching y montajes de esposas, táser y reanimación |
| Daño de vehículos | Chaos Destruction o deformación por *morph* y vértices en `OnVehicleDamaged` |
| IA policial | Patrullas IA cuando faltan policías humanos (Behavior Tree y EQS) |
| UI | HUD (estrellas, dinero, munición, minimapa, radio), menús, tienda y personalización de ropa |
| Online | Sesiones Steam, servidor dedicado, anti-trampas, AppID propio |
| Audio | MetaSounds para motores, sirenas, disparos y ambiente urbano |
