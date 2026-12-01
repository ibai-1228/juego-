# Interfaz (Fase 9)

Toda la interfaz está construida en C++ (`Source/CopsVsRobbers/UI`), sin assets de UMG.
Así cada botón está conectado a una función real del servidor y no se puede quedar "decorativo".

| Pantalla | Clase | Qué hace |
|---|---|---|
| Menú principal | `UCVRMenuWidget` (mapa `L_MainMenu`) | JUGAR (un jugador / crear partida / unirse por IP), SELECCIONAR EQUIPO, GARAJE, TIENDA, PERSONALIZACIÓN, ESTADÍSTICAS, CONFIGURACIÓN, SALIR |
| Pausa (Esc o P) | `UCVRMenuWidget` | Continuar, cambiar de equipo, garaje, tienda, personalización, estadísticas, configuración, volver al menú, salir |
| Selección de bando | `UCVRTeamSelectWidget` | Información, funciones/actividades, vehículos y equipamiento de cada bando (leídos del catálogo), jugadores por bando |
| Tienda | `UCVRShopWidget` | Categorías, lista, vista previa 3D giratoria, descripción, estadísticas, requisitos, precio, dinero disponible, comprar (con el motivo si no se puede) |
| Personalización | `UCVRShopWidget` (modo personaje) | Ropa, uniformes, máscaras, accesorios, mochilas, apariencia y chalecos: comprar y equipar (una pieza por categoría) |
| Garaje | `UCVRGarageWidget` | Vehículos propios, vista previa con su pintura, valoraciones, 7 mejoras con precio y requisito, pinturas/llantas/accesorios, elegir vehículo |
| Estadísticas | `UCVRStatsWidget` | Nivel, XP, y estadísticas de policía y de ladrón |
| Configuración | `UCVRSettingsWidget` | Controles (clic y pulsar tecla; intercambio si hay conflicto), sensibilidad, invertir Y; calidad, resolución, modo de pantalla, VSync, límite de FPS, escala de resolución, detección automática |
| HUD | `UCVRHUDWidget` | Bando, nivel y XP, banco, botín encima, estrellas, hora, aviso de interacción con barra, arma y munición o velocidad, vida, notificaciones; policía: persecuciones activas y radio |
| Hackeo | `UCVRHackWidget` | Minijuego de las fases "Hack" de electrónica, museo y banco |

## Notas

* **Tienda y garaje en el menú principal**: el mapa de menú usa `ACVRMenuGameMode`, que reutiliza la economía y las
  validaciones del servidor, así que comprar en el menú es exactamente igual que dentro del juego.
* **Multijugador**: cada servidor guarda los perfiles de sus jugadores. Lo comprado en el menú de tu PC vale en
  tus partidas y en las que alojes; en el servidor de otra persona se usa el perfil guardado allí. Un perfil único
  para todos los servidores requiere el backend online de la Fase 11 (`ICVRProfileStore`).
* **Ultrawide**: FOV horizontal ampliado (`AspectRatio_MaintainYFOV`) y escala de interfaz por la altura de la pantalla.
* **Ropa**: el catálogo incluye piezas de ejemplo que apuntan a `/Game/Characters/Outfits/…`. Las prendas deben ser
  mallas esqueléticas con el esqueleto del maniquí (siguen su animación); máscaras, gorras y mochilas pueden ser
  mallas estáticas en los sockets `head_mask`, `head_hat`, `head_glasses`, `spine_back`. Sin esas mallas la compra y
  el equipamiento funcionan pero no se ve nada sobre el personaje.
* **Símbolos**: el HUD usa ★ ☆ ■ □ ✔. Si la fuente por defecto no los muestra, cambia la fuente del proyecto o
  sustitúyelos en `UI/CVRHUDWidget.cpp` y `UI/CVRGarageWidget.cpp`.
