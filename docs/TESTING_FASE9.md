# Lista de pruebas — Fase 9 (interfaz)

Requisitos: compilado y `Scripts/setup_sandbox.py` ejecutado de nuevo (crea `L_MainMenu`). Abrir `L_MainMenu` → Play.

| # | Acción | Resultado esperado |
|---|---|---|
| 1 | Play en `L_MainMenu` | Menú principal con dinero, nivel y bando |
| 2 | SELECCIONAR EQUIPO → UNIRSE A LA POLICÍA | Vuelve al menú con "Bando: POLICÍA"; la tienda muestra artículos de policía |
| 3 | TIENDA → Vehículos → Patrulla Vigía | Vista previa 3D girando, valoraciones, "Ya lo tienes" |
| 4 | `CVR_DevDinero 100000 3000` en consola y comprar el Centinela | Se descuenta del banco; aparece ✔ en la lista |
| 5 | GARAJE → Centinela → MEJORAR Motor | Se cobra, sube el nivel (■), suben las barras |
| 6 | TIENDA → Estética → comprar Carmesí → GARAJE → equiparla | La vista previa cambia de color (si el material tiene `BodyColor`) |
| 7 | CONFIGURACIÓN → Controles → clic en "Saltar" → pulsar C | "Cambiar cámara" pasa a Espacio (intercambio); persiste al reiniciar |
| 8 | CONFIGURACIÓN → Gráficos → calidad, resolución, ventana | Se aplican al momento y se guardan |
| 9 | ESTADÍSTICAS | Muestra nivel, XP y contadores |
| 10 | JUGAR → UN JUGADOR | Carga `L_Sandbox` como policía, con HUD |
| 11 | Esc o P | Menú de pausa; CONTINUAR vuelve al juego |
| 12 | Como ladrón, atracar la tienda 24h | Aviso de interacción con barra, botín en el HUD, estrellas al saltar la alarma |
| 13 | Atracar un banco/electrónica hasta la fase de hackeo | Minijuego: teclear 6 dígitos; al acertar avanza el atraco |
| 14 | Policía con un ladrón buscado | Panel "Persecuciones activas" con estrellas, distancia y botín; avisos de radio |
| 15 | Pausa → VOLVER AL MENÚ PRINCIPAL | Vuelve al menú; la XP ganada se conserva |
