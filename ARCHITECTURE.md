# Arquitectura — Policías vs Ladrones

Documento de referencia del proyecto: módulos, clases, flujo de datos, dónde va cada archivo,
qué hay que crear en el editor y el estado **real** de cada fase.

## 1. Principios

1. **El servidor manda.** Dinero, daño, arrestos, compras, atracos y estrellas solo se deciden en la
   máquina con autoridad. El cliente envía *intenciones* (RPC `Server_*`) y recibe estado replicado.
   El modo de un solo jugador es esa misma máquina sin clientes remotos (`NM_Standalone`),
   así que **no hay dos versiones del código**: la individual y la multijugador son la misma.
2. **Reglas críticas en C++ puro y probadas** (`Source/CopsVsRobbers/Rules`). No dependen de Unreal
   (incluida la tabla de controles) y se prueban con `Tests/run_tests.sh` (también en CI). Unreal solo las envuelve.
3. **Datos fuera del código.** Atracos, catálogo de la tienda y equilibrio en DataTables y propiedades
   `EditDefaultsOnly`. Diseño ajusta sin recompilar.
4. **Una única fuente de verdad por dato.** El dinero vive en `UCVREconomySubsystem`; `ACVRPlayerState`
   solo lo refleja para replicarlo y no tiene funciones para cambiarlo.
5. **Interacción genérica.** Todo lo que se usa con E/F implementa `ICVRInteractable`; el personaje
   gestiona en el servidor el "mantener pulsado", la distancia y las cancelaciones.

## 2. Mapa de módulos y carpetas

```
CopsVsRobbers/
├─ CopsVsRobbers.uproject          Plugins: EnhancedInput, ChaosVehicles, OnlineSubsystemSteam
├─ Config/                         Render (Lumen/Nanite/VSM), red, Steam, input
├─ Content/                        (assets .uasset, se crean en el editor — ver §6)
│  └─ Data/DT_Heists.json, DT_Shop.json   → importar como DataTables
├─ Source/
│  ├─ CopsVsRobbers.Target.cs / Editor / Server   (Server = servidor dedicado)
│  └─ CopsVsRobbers/
│     ├─ Rules/        C++ puro, probado: libro de cuentas, arrestos/asistencias, XP, compras
│     ├─ Input/        UCVRInputSubsystem (controles en tiempo de ejecución, reasignables)
│     ├─ UI/           Interfaz en C++: kit de controles, pantallas, HUD, hackeo, vista previa 3D
│     ├─ Online/       UCVRSessionSubsystem (un jugador / crear partida / unirse por IP)
│     ├─ Catalog/      UCVRCatalogSubsystem (DT_Shop accesible desde servidor y clientes)
│     ├─ Economy/      UCVREconomySubsystem (envuelve Rules; único que mueve dinero)
│     ├─ Profile/      UCVRProfileSubsystem + ICVRProfileStore (SaveGame hoy, backend online mañana)
│     ├─ Core/         GameMode, GameState, PlayerState, PlayerController, tipos y DataTables
│     ├─ Characters/   ACVRCharacter, UCVRHealthComponent, UCVRAnimInstance
│     ├─ Weapons/      ACVRWeapon
│     ├─ Heists/       ACVRHeistTarget
│     ├─ Vehicles/     ACVRVehicle (jugador + tráfico IA), ACVRTrafficLane
│     ├─ World/        Piso franco, armería/tienda, garaje, peatones, gestor de población
│     └─ Interaction/  ICVRInteractable
├─ Scripts/            setup_sandbox.py (DataTables, mapa de pruebas y vehículos desde el editor)
├─ docs/               ANIMATION.md, VEHICLES.md, UI.md, TESTING_FASE2.md, TESTING_FASE3.md, TESTING_FASE9.md
└─ Tests/              RulesTests.cpp, run_tests.sh, vehicle_balance.sh (sin Unreal)
```

Previstas en fases siguientes (no existen aún): `UI/` (C++ base de widgets), `AI/` (policía NPC,
semáforos), `Audio/`, `Settings/` (ajustes gráficos), `Online/` (sesiones Steam).

## 3. Servicios y responsabilidades

| Servicio | Vive en | Responsabilidad |
|---|---|---|
| `ACVRGameMode` | servidor | Orquesta: bandos, spawn, persecuciones, estrellas, arrestos, hospital, tienda |
| `UCVREconomySubsystem` | servidor (World) | Todo movimiento de dinero, asistencias, idempotencia |
| `UCVRProfileSubsystem` | servidor (GameInstance) | Cargar/guardar perfil (banco, XP, objetos, estadísticas, garaje) |
| `UCVRCatalogSubsystem` | todas las máquinas (GameInstance) | Catálogo DT_Shop, valores de fábrica de vehículos, precios de mejora, valoraciones |
| `ACVRGameState` | replicado a todos | Hora del día, totales, envío de alertas a policías |
| `ACVRPlayerState` | replicado | Equipo, reflejo de saldos, XP/nivel, estrellas, estadísticas, objetos |
| `ACVRPlayerController` | cliente propietario | RPCs de menú (equipo, compra) y eventos de UI |

## 4. Flujos clave

### 4.1 Economía (anti-duplicación)

```
Atraco ──GrantLoot──▶ [Carried del ladrón] ──Launder (0★, piso franco, −10 %)──▶ [Bank del ladrón]
                              │
                       Confiscate (arresto)  ← MOVER, no copiar; clave única por cuerpo arrestado
                              ▼
                     [Bank del policía que arresta]  + ArrestBounty (nuevo)  ;  AssistBounty (nuevo) a asistentes
Compras / multas / hospital ──Charge──▶ dinero destruido
Desconexión con estrellas / muerte ──ForfeitCarried──▶ botín destruido
```

* Cada operación lleva una **clave de idempotencia**: si un RPC llega dos veces o se intenta arrestar
  dos veces el mismo cuerpo, la segunda se rechaza (`Duplicate`) sin mover dinero.
* Saldos nunca negativos; historial completo de transacciones para auditoría.
* El cliente no puede pedir "dame dinero": no existe ningún RPC que lo haga.

### 4.2 Arresto y recompensas (sección 5 del documento de diseño)

1. Policías hacen daño/táser/persiguen → `FAssistTracker` acumula puntuación por policía
   (táser 30, 1 por segundo de persecución con visión, ×1,5 con sirena, daño = puntos; ventana 180 s).
2. El ladrón buscado queda aturdido o caído → un policía mantiene E 3 s.
3. `ComputeArrestPayouts`:
   * **Arrestador:** 100 % del botín que el ladrón lleva encima (ej.: 15.000 € → 15.000 €), movido con
     `Confiscate`, + 500 €/estrella de recompensa + 100 XP/estrella.
   * **Asistentes** (≥10 puntos): fondo **adicional** = 250 €/estrella + 10 % del botín, repartido en
     proporción a la contribución, con suma exacta (método del mayor resto). No se descuenta del
     arrestador ni se duplica el botín.
4. El ladrón va a la cárcel (20 s × estrellas) y pierde las estrellas.

Todo esto está cubierto por pruebas, incluido el ejemplo de 15.000 € y el doble procesamiento.

### 4.3 Persecución y estrellas

* Estrellas por: alarma de atraco, disparar (1★), disparar a policía (mín. 2★), robar coche (1★, patrulla 2★).
* Cada segundo el servidor comprueba qué policías **ven** a cada ladrón buscado (distancia + línea de visión).
* 45 s sin ser visto → −1★. Al llegar a 0★: XP de huida (80 × estrellas máximas) y estadística.
* Policías: XP por cada minuto de persecución activa.

### 4.4 Progresión

`XPForLevel(L) = 250·(L−1)^1.6`, nivel máx. 100. XP por actividad en `CVR::XPFor`:
arresto, asistencia, minuto de persecución, reanimar (policías); fase de atraco, atraco completado,
huida, blanqueo (ladrones). El nivel desbloquea artículos (`RequiredLevel`) y atracos (`RequiredLevel`).

### 4.5 Red

| Dato | Replicación |
|---|---|
| Equipo, estrellas, XP, estadísticas, botín encima | a todos (la policía ve cuánto lleva el sospechoso) |
| Banco, objetos comprados, munición | solo al propietario |
| Disparo | predicción en cliente (FX/retroceso) + validación en servidor con la misma semilla |
| Vehículos | replicación de Chaos Vehicles (entrada del conductor → servidor) |
| Interacción | solo servidor; el cliente recibe el progreso (`InteractProgress`, solo propietario) |
| Alertas policiales | RPC fiable solo a policías |

## 5. Estado por fase (honesto)

Leyenda: ✅ hecho y probado · 🟡 código escrito, **sin compilar en Unreal** · ⬜ no empezado.

| Fase | Contenido | Estado |
|---|---|---|
| 1 · Proyecto y arquitectura | `.uproject`, targets (juego/editor/servidor), config, módulos, servicios, núcleo de reglas, perfiles, CI | ✅ reglas · 🟡 integración Unreal |
| 2 · Personaje 3ª persona | Movimiento, 3 cámaras (C), apuntar, E/F, controles reasignables con guardado (✅ reglas, 5 pruebas), `UCVRAnimInstance`, maniquí por defecto, mapa de pruebas por script | 🟡 C++ · ⬜ AnimBP con animaciones definitivas (`docs/ANIMATION.md`) |
| 3 · Vehículos | 9 modelos en datos, 7 mejoras por vehículo aplicadas a la física de Chaos (✅ reglas, 5 pruebas + tabla de equilibrio), estética (pintura, llantas, accesorios), derrape, limitador, estabilidad, motor por RPM, sirena con luces, puertas, garaje con configuración guardada | 🟡 C++ · ⬜ arte definitivo de los 9 coches y sus MetaSounds (`docs/VEHICLES.md`) |
| 4 · Ciudad | Distritos, interiores, World Partition | ⬜ (trabajo de arte en el editor) |
| 5 · Atracos | 6 establecimientos, 4 mecánicas, alarma, enfriamiento | 🟡 C++ + datos |
| 6 · Policía y arrestos | Táser, esposar, recompensas, asistencias, alertas | ✅ reglas · 🟡 integración |
| 7 · Economía | Libro de cuentas, blanqueo, multas, idempotencia | ✅ reglas · 🟡 integración |
| 8 · Tienda y garaje | Catálogo con descripción/estadísticas/requisitos, compra validada, mejoras y estética por vehículo, selección de vehículo, ropa/uniformes/máscaras/accesorios/mochilas equipables | 🟡 C++ · ⬜ mallas de ropa, mejoras y aspectos de armas |
| 9 · Interfaz | Menú principal (mapa propio), pausa, selección de bando, HUD, tienda y personalización con vista previa 3D, garaje, estadísticas, ajustes (controles reasignables, gráficos, ultrawide), minijuego de hackeo; todo en C++ | 🟡 C++ · ⬜ pulido visual (iconos, fuentes, animaciones de UI), audio de UI |
| 10 · IA | Peatones; tráfico por carriles con semáforos en cada cruce (✅ reglas) y que se aparta ante sirenas; patrullas policiales IA que patrullan, persiguen (1 por estrella, máx. 3), pierden al sospechoso si no le ven 25 s y detienen a pie | 🟡 C++ · ⬜ policías IA a pie, peatones con animaciones definitivas |
| 11 · Multijugador | Arquitectura con servidor autoritativo desde el inicio | 🟡 · ⬜ sesiones Steam, servidor dedicado probado |
| 12 · Optimización / Steam | Ajustes gráficos, ultrawide, escalabilidad, empaquetado | ⬜ |

## 6. Qué crear dentro de Unreal (por fase)

**Fase 1–2**
* Ejecutar `Scripts/setup_sandbox.py` (DataTables + `L_Sandbox`) tras añadir el pack *Third Person*.
* `BP_GameMode` (hijo de `CVRGameMode`): clases de personaje, `ShopTable = DT_Shop`.
* `BP_Police`, `BP_Robber` (de `CVRCharacter`): malla esquelética, AnimBP, sockets `hand_r_weapon`, `holster`.
* `ABP_CVRCharacter` reparentado a `CVRAnimInstance` (ver `docs/ANIMATION.md`). Los assets de input ya no son necesarios.

**Fase 3**: añadir el pack *Vehicle* y volver a ejecutar `Scripts/setup_sandbox.py` (crea los 9 `BP_Veh_*`, garajes y coches aparcados). Requisitos de cada coche (sockets, material, MetaSound): `docs/VEHICLES.md`.

**Fase 5**: un `CVRHeistTarget` por establecimiento con su fila de `DT_Heists` y `StageLocations`.

**Fase 9**: nada obligatorio (la interfaz es C++). `setup_sandbox.py` crea `L_MainMenu`. Para la ropa del catálogo hacen falta sus mallas (`/Game/Characters/Outfits/`), ver `docs/UI.md`.

## 7. Decisiones pendientes del propietario del proyecto

1. **¿Qué dinero recibe el policía al arrestar?** Implementado: el botín que el ladrón lleva encima
   (robado en la partida y no blanqueado). El dinero ya blanqueado está a salvo, y eso da sentido al piso
   franco. Si se prefiere confiscar también lo blanqueado en la partida, se cambia en `FLedger::Confiscate`.
2. **Fuentes de arte AAA** (regla 3): City Sample y Megascans de Epic (gratuitos), Fab/Marketplace o
   encargo a artistas. Determina presupuesto y licencias.
3. **AppID de Steam** propio (ahora 480 de pruebas) y modelo de servidores (dedicados propios o alojados).
