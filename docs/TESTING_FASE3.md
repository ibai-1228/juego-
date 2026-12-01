# Lista de pruebas — Fase 3 (vehículos)

Requisitos: proyecto compilado, packs *Third Person* y *Vehicle* añadidos, `Scripts/setup_sandbox.py`
ejecutado (crea los `BP_Veh_*`, garajes y coches aparcados). Abrir `L_Sandbox` → Play.

| # | Acción | Resultado esperado |
|---|---|---|
| 1 | Ir al garaje de ladrones y pulsar F | Aparece un Brisa delante del garaje |
| 2 | E junto al coche | Sonido de puerta; conduces (contexto de vehículo activo) |
| 3 | W / S / A / D | Acelera, frena; parado, S da marcha atrás; giro |
| 4 | Espacio a >40 km/h girando | La parte trasera derrapa |
| 5 | C repetidamente | Lejana → cercana → (capó, interior si hay sockets) |
| 6 | L / H | Faros encendidos/apagados; claxon (si hay sonido asignado) |
| 7 | Mantener W en recta larga | La velocidad se estabiliza en la punta del modelo (~175 km/h el Brisa) |
| 8 | E a >30 km/h / parado | No te deja bajar en marcha; parado sí |
| 9 | Subir al Furia GT aparcado como ladrón | Entra directamente (coche de ladrones) y corre mucho más que el Brisa |
| 10 | Como ladrón, mantener E en el Rayo (policía) | "Forzar el vehículo" 4 s → 2 estrellas y alerta "Patrulla robada" |
| 11 | Como policía, Q dentro de un coche policial | Sirena + luces roja/azul alternas; los ladrones no pueden activarla |
| 12 | Chocar fuerte varias veces | La vida del coche baja; al llegar a 0 queda destrozado y expulsa a los ocupantes |
| 13 | Dos jugadores: conductor + pasajero (E en coche ocupado del mismo bando) | El pasajero ve desde la cámara del coche; X para cambiar de asiento si el volante queda libre |
| 14 | Consola `CVR_DevDinero 50000 2000` (solo editor) y luego `CVR_Mejorar Veh_Rob_Compact Engine` | "Mejora instalada…", se cobra el precio y el Brisa acelera más (también si ya estaba en el mapa) |
| 15 | `CVR_Comprar Paint_Crimson` y luego `CVR_Equipar Veh_Rob_Compact Paint_Crimson` | El coche cambia de color (si su material tiene `BodyColor`) |
| 16 | Reiniciar el juego y sacar el coche del garaje | Mantiene mejoras y pintura |

Las pruebas de reglas (`./Tests/run_tests.sh`) cubren las fórmulas; esta lista comprueba la integración en Unreal.
