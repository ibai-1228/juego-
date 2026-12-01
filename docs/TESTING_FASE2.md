# Lista de pruebas — Fase 2

Requisitos: proyecto compilado (Development Editor), pack *Third Person* añadido y
`Scripts/setup_sandbox.py` ejecutado una vez. Abrir `L_Sandbox` y pulsar *Play*.

| # | Acción | Resultado esperado |
|---|---|---|
| 1 | Pulsar Play | Apareces como **ladrón** junto al piso franco (`AutoAssignTeam=Robbers`) |
| 2 | WASD / ratón | Movimiento relativo a la cámara; ratón arriba = mirar arriba |
| 3 | Mantener Shift | Corres; al soltar, caminas |
| 4 | Espacio | Saltas |
| 5 | C (varias veces) | Hombro derecho → hombro izquierdo → lejana → hombro derecho |
| 6 | Mirar a la caja de la tienda (bloque `Store_24h`) | Aviso "Mantén [E]  Atracar Tienda 24h (dificultad 1/5)" |
| 7 | Mantener E 6 s | Empieza el atraco; luego "[E]  Vaciar la caja registradora" |
| 8 | Pulsar E y quedarse en la zona | El botín sube (`CarriedCash`) |
| 9 | Esperar 25 s | Alarma → 1 estrella |
| 10 | Mirar a la mesa del piso franco con estrellas | Aviso "Te están buscando…" sin poder blanquear |
| 11 | Esperar 45 s sin policías | Mensaje "¡Has despistado a la policía!" y 0 estrellas |
| 12 | F en la mesa del piso franco | "Blanqueados N €" (90 % del botín) y XP |
| 13 | Consola: `CVR_Equipo Policia` | Reapareces como policía en la comisaría |
| 14 | Consola: `CVR_Equipo Ladrones` con botín encima | Rechazado: "No puedes cambiar de bando…" |
| 15 | Multijugador: *Play → Number of Players 2, Net Mode Play As Listen Server* y en el segundo `open 127.0.0.1?Team=Police` | Un ladrón y un policía; el policía recibe la alerta al saltar la alarma |
| 16 | Cerrar y volver a jugar | Se conservan dinero, XP y estadísticas (perfil guardado) |

Reasignación de controles (hasta que exista el menú en la Fase 9, desde un Blueprint de prueba):
`Get Local Player Subsystem (CVRInputSubsystem) → Rebind Action("OnFoot.Jump", C)` → Espacio deja
de saltar, C salta y "Cambiar cámara" pasa a Espacio (intercambio). Se conserva al reiniciar.

Anotar cualquier error de compilación o comportamiento distinto y enviarlo para corregirlo.
