# Policías vs Ladrones (UE 5.8, C++)

Base de código de un juego multijugador en tercera persona de policías contra ladrones con mundo abierto.
Este repositorio contiene **la lógica de juego en C++ con sistemas conectados entre sí**. El arte (ciudad,
personajes, animaciones, vehículos, efectos) y la interfaz se crean en el editor sobre estas clases.

> **Estado:** el núcleo de reglas (economía, arrestos, asistencias, progresión, compras) está
> **compilado y probado** (`Tests/run_tests.sh`, 27 pruebas). El código que depende de Unreal está escrito
> para UE 5.8 pero **todavía no se ha compilado en el motor**: el primer paso es abrir el proyecto,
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
| Vehículos | `ACVRVehicle`, `Rules/CVRVehicleTuning`, `UCVRCatalogSubsystem` | 9 modelos (5 de ladrones, 4 policiales) definidos en datos; 7 mejoras por vehículo que cambian la física real (motor, aceleración, velocidad punta, frenos, neumáticos, suspensión, blindaje); pintura, llantas y accesorios; derrape, limitador, estabilidad; sonido de motor por RPM; sirena con luces; conductor y pasajeros; robar coches; daños. Detalle en `docs/VEHICLES.md` |
| Tráfico | `ACVRTrafficLane`, `ACVRVehicle` (IA) | Carriles con *spline* y cruces, IA que sigue el carril, frena ante obstáculos y se detiene si hay pánico |
| Peatones | `ACVRPedestrian` | Pasean por la NavMesh, huyen de disparos y atracos, muerte con *ragdoll* replicada |
| Población | `ACVRPopulationManager` | Genera y retira peatones y tráfico en un anillo alrededor de los jugadores |
| Interfaz | `UI/*`, `ACVRPlayerController`, `UCVRSessionSubsystem` | Menú principal, selección de bando, HUD (dinero, estrellas, munición, velocidad, avisos, radio y persecuciones para la policía), tienda y personalización con vista previa 3D, garaje con mejoras, estadísticas, ajustes de controles y gráficos, pausa, minijuego de hackeo. Todo en C++ |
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
2. **Datos:** el script `Scripts/setup_sandbox.py` (paso 3) importa `Content/Data/DT_Heists.json` y `DT_Shop.json` como DataTables.
3. **Controles:** no hace falta crear assets de input. `UCVRInputSubsystem` crea las acciones y los
   contextos en tiempo de ejecución con los controles por defecto, que son reasignables y se guardan:

   | A pie | | Vehículo | |
   |---|---|---|---|
   | WASD | Moverse | W / S | Acelerar / frenar y marcha atrás |
   | Ratón | Cámara | A / D | Girar |
   | Shift | Correr | Espacio | Freno de mano (derrapes) |
   | Espacio | Saltar | E | Salir |
   | E | Interactuar / entrar en vehículo | C | Cambiar cámara (lejana, cercana, capó, interior) |
   | F | Usar elemento (piso franco, tienda, garaje) | L | Luces |
   | Clic izq. / der. | Disparar / apuntar | Q | Sirena (policía) |
   | R | Recargar | H | Claxon |
   | C | Cambiar cámara (hombro dcho./izdo., lejana) | X | Cambiar de asiento |
   | Q | Desenfundar / enfundar | | |
   | Rueda | Siguiente arma | | |
   | X | Cambiar de asiento (pasajero) | | |

   **Mapa de pruebas automático:** *Tools → Execute Python Script → `Scripts/setup_sandbox.py`* crea las
   DataTables, `L_Sandbox` y los 9 vehículos. Añade antes los packs *Third Person* y *Vehicle*.
   Pruebas: `docs/TESTING_FASE2.md`, `docs/TESTING_FASE3.md`.
4. **Blueprints hijos:**
   * `BP_Police` y `BP_Robber` (de `CVRCharacter`): malla, AnimBP (ver `docs/ANIMATION.md`), sockets `hand_r_weapon` y `holster`, `DefaultWeapons` (policía: táser + pistola y `StartingArmor = 50`; ladrón: pistola y `DefaultTools = [Lockpick]`).
   * `BP_Weapon_*` (de `CVRWeapon`): malla con socket `Muzzle`, estadísticas, montajes y efectos.
   * `BP_Car_*` (de `CVRVehicle`): Chaos Vehicle con sockets de asiento `seat_driver`, `seat_fp`, `seat_rl` y `seat_rr`, de cámara `cam_hood` y `cam_interior`, de faros `light_fl` y `light_fr`, y un material con el parámetro `BodyColor`.
   * `BP_GameMode` (de `CVRGameMode`): asignar las clases de personaje y `ShopTable`. Las recompensas de arresto se ajustan en *Rules / Arrest*.
   * La interfaz (menús, HUD, tienda, garaje, ajustes, minijuego de hackeo) está hecha en C++: no hace falta crear widgets. Ver `docs/UI.md`.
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
