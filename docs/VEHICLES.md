# Vehículos (Fase 3)

## Los 9 modelos

Definidos en `Content/Data/DT_Shop.json` (categoría `Vehicle`). Cada fila indica bando, precio, nivel
y los valores de fábrica (`Stats`): `TorqueNm`, `TopSpeedKmh`, `MassKg`, `BrakeTorque`, `TireGrip`,
`DragCoefficient`, `Durability`, `Stability`, `Seats`, `HasSiren`. Los gratuitos (Brisa, Patrulla Vigía) se
regalan al entrar.

| Bando | Id | Nombre | Tipo |
|---|---|---|---|
| Ladrones | Veh_Rob_Compact | Brisa | Compacto (gratis) |
| Ladrones | Veh_Rob_Van | Mula | Furgoneta |
| Ladrones | Veh_Rob_Offroad | Coloso 4x4 | Todoterreno |
| Ladrones | Veh_Rob_Luxury | Aurum | Lujo |
| Ladrones | Veh_Rob_Sports | Furia GT | Deportivo |
| Policía | Veh_Pol_Patrol | Patrulla Vigía | Patrulla (gratis) |
| Policía | Veh_Pol_SUV | Centinela | SUV policial |
| Policía | Veh_Pol_Sports | Rayo | Deportivo policial |
| Policía | Veh_Pol_Intervention | Ariete | Intervención blindado |

Equilibrio actual (`./Tests/vehicle_balance.sh`, valoraciones 0-100 de serie / con todo al máximo):

```
                 Precio | Vel Acel Man Fren Res | máx: Vel Acel Man Fren Res | coste mejoras
Brisa                 0 |  26   27  18   33   9 |       49   47  63   73  36 | 42000
Mula              18000 |  17    9   5    7  19 |       37   20  40   32  68 | 97400
Coloso 4x4        30000 |  33   22  18   17  21 |       58   40  65   48  73 | 162000
Aurum             38000 |  62   28  22   23  14 |       94   48  71   58  52 | 205400
Furia GT          45000 |  79   55  31   50  10 |      100   88  88  100  39 | 243100
Patrulla Vigía       0 |  45   28  21   33  14 |       73   48  68   73  52 | 42000
Centinela         32000 |  48   26  22   22  21 |       76   45  71   56  73 | 172850
Rayo              45000 |  81   55  31   52  11 |      100   88  88  100  44 | 243100
Ariete            55000 |  24   15  11    8  56 |       46   29  52   33 100 | 297100
```

Los policías tienen la misma velocidad o algo más que su equivalente ladrón, para que puedan alcanzarlo;
los ladrones compensan con más variedad y precio.

## Mejoras (7 ranuras, niveles 1-3, por vehículo)

| Ranura | Efecto físico real (por nivel) | Cómo se aplica en Chaos |
|---|---|---|
| Motor | +12 % par, +3 % velocidad punta | `SetMaxEngineTorque` |
| Aceleración | −5 % de masa (aligerado) | `SetMassOverrideInKg` |
| Velocidad punta | +6 % velocidad punta, −6 % resistencia aerodinámica | limitador + `SetDragCoefficient` |
| Frenos | +15 % par de frenado | `SetWheelMaxBrakeTorque` |
| Neumáticos | +8 % agarre | `SetWheelFrictionMultiplier` |
| Suspensión | +35 % estabilidad (anti-vuelco) | par corrector en `TickDrivingAssists` |
| Blindaje | +30 % vida, −12 % daño por choque, +3 % masa | componente de vida |

Precio: 10 %, 22 % y 40 % del precio del coche por nivel (motor y blindaje ×1,25; mínimo 1.000 €/nivel).
Requisitos de nivel de jugador: 2, 5 y 9. Fórmulas y pruebas: `Source/CopsVsRobbers/Rules/CVRVehicleTuning`.

Estética (se compra en la tienda y se equipa por vehículo): pintura (`BodyColor`), llantas (`RimColor`),
accesorios (malla en el socket indicado en `AttachSocket`).

## Conducción

* Derrape: freno de mano a más de 40 km/h → las ruedas traseras bajan al 70 % de agarre.
* Marcha atrás: mantener **S** con el coche parado (`bReverseAsBrake` de Chaos, activo por defecto).
* Limitador de velocidad punta según modelo y mejoras.
* Ayuda de estabilidad proporcional a la suspensión; un coche volcado del todo no se endereza solo.
* Bajarse solo por debajo de 30 km/h; cambiar de asiento por debajo de 10 km/h.

## Qué hay que preparar en el editor para cada `BP_Veh_*`

1. Malla esquelética con Chaos Vehicle configurado (ruedas `ChaosVehicleWheel` con `AxleType` Front/Rear).
2. Sockets opcionales: `seat_driver`, `seat_fp`, `seat_rl`, `seat_rr` (sin ellos los ocupantes se ocultan),
   `cam_hood`, `cam_interior`, `light_fl`, `light_fr`, `siren_l`, `siren_r`, `spoiler`, `bullbar`.
3. Material de carrocería con parámetros vectoriales `BodyColor` y `RimColor`.
4. Audio: `EngineAudio` → MetaSound de motor con parámetros float `RPM` (0-1), `Throttle`, `SpeedKmh`;
   `SirenAudio` → sirena en bucle (solo policía); `HornSound` y `DoorSound`.
5. Si el BP sale de la plantilla *Vehicle* de Epic, borra su *Event Graph* de input (el juego usa el suyo)
   y sus componentes de cámara (de todos modos se desactivan al empezar).

**Arte definitivo recomendado:** *City Sample Vehicles* de Epic (gratis en Fab, ya preparados para Chaos)
u otros vehículos de Fab con licencia comercial. Los modelos de la plantilla *Vehicle* son solo provisionales.
