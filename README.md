# Radar CDSN en ESP32 (proyecto aparte del Panel Elite)

> **IMPORTANTE:** paquete de placas **esp32 2.0.17** (NO la 3.x: con la 3.x la pantalla se cuelga y el radar se reinicia). Si el IDE ofrece actualizar el paquete esp32, decir que no.

Radar de la facción Caballeros de Sion en una pantalla propia, sin la Raspberry.
Lee `radar.txt` (lo prepara `tools/radar.py` en `ortemedder/cdsn-datos`, con las mismas alertas que la web) por WiFi cada 10 min.
Si ese archivo no existe, lee `faccion.json` y calcula las alertas él mismo (reserva).

**Sin táctil desde la v3.9** (el panel está averiado): se maneja con el botón **BOOT**.
- 1 pulsación: página siguiente (mapa, cambios, visitas, conflictos, resumen, controlados), o quitar una alarma.
- 2 seguidas: zoom en el mapa; en una lista, página siguiente.
- Mantener 2 segundos: ESTADO. Otros 2 segundos ahí: instalar la versión nueva, si la hay.
- Sin tocar nada 1 minuto, vuelve el pase automático de pantallas.

**De noche** (00:30 a 08:30) la pantalla queda en negro. Las horas se cambian en `radar_config.json` de `cdsn-datos`, sin instalar nada.

## Hardware
- ESP32 DevKit 38 pines con **ESP32-WROOM-32U** (¡conectar la antena externa al u.FL!).
- Pantalla **Kuman 3,5" para Raspberry Pi** (480×320, ILI9486, táctil XPT2046), la que se quitó del panel.
- 10 cables dupont hembra-hembra (el 3,3 V NO se conecta: la pantalla lo saca de los 5 V). Alimentación por USB, 5 V ≥ 1 A.
- Alternativa: M5Stack StackChan (CoreS3, 2" 320×240, altavoz y servos).

## Conexión (pin de la pantalla → ESP32)
| Pantalla | Función | ESP32 |
|---|---|---|
| 2 | 5 V | 5V |
| 6 | GND | GND |
| 19 | MOSI | 23 |
| 21 | MISO | 19 |
| 23 | SCLK | 18 |
| 24 | CS pantalla | 5 |
| 26 | CS táctil | 21 |
| 18 | DC | 16 |
| 22 | RESET | 17 |
| 11 | IRQ táctil | 4 |

Señales a 3,3 V: compatibles directamente. Nunca 5 V a un pin de datos.

## Programa
- Arduino IDE + placa «ESP32 Dev Module» (paquete esp32 de Espressif; si TFT_eSPI da problemas, usar la versión 2.0.17 del paquete).
- Librería **TFT_eSPI de Bodmer** (NO la «TFT_eSPI_ES32Lab»): copiar `User_Setup.h` encima del de la librería.
- `prueba_pantalla/`: colores + calibración del táctil + puntos donde se toca.
- `diagnostico/`: muestra por el Monitor Serie qué pines usa TFT_eSPI (deben ser 23/19/18, 5/16/17, 21).
- Ruta de la librería: `C:\Users\OEDMSISHOW\Documents\Arduino\libraries\TFT_eSPI`.
- **Calibración táctil: `uint16_t cal[5] = {374, 3413, 468, 3160, 3};`** (11/11/2026)
- `radar/`: EL RADAR. Necesita además la librería **ArduinoJson** (de Benoit Blanchon, versión 7).
  Poner el nombre y la clave del WiFi (2,4 GHz) al principio de `radar.ino`.
- `radar/reserva.h`: lectura de `faccion.json` y reglas de alerta antiguas (solo si falta `radar.txt`).

## Diseño acordado
- Mapa con tus sistemas (cuadrado = controlado; verde >50 %, amarillo >20 %, naranja menos), aro que parpadea en los que tienen alerta.
- Barra de radar girando (una vuelta cada 4 s, sentido horario, estela que se apaga); el sistema se ilumina al pasar.
- Derecha: controlados, tráfico, cuenta atrás del tick, alertas y por visitar. Abajo, el titular del SITREP.
- Sin actividad EDDN en directo (demasiado para un ESP32).

Imágenes de prueba en `imagenes/`.

## Versiones del radar
- v1.0: primera versión (mapa, barrido, panel, ficha).
- v1.1: la ficha ya no se cierra sola; menos nombres en el mapa; toques sin rebote.
- v1.2: alertas de 3 en 3 con «siguientes >»; presentación «Cmdr ORTEM ED DER»; WiFi en `wifi.h`.
- v1.3: aros rojos que laten (graves) y amarillos fijos (avisos).
- v1.4: número de versión abajo a la izquierda del mapa y en la presentación.
- v1.5: tocar en cualquier parte del aro (rojo o amarillo) abre la ficha; los sistemas con aro tienen prioridad al tocar.
- v1.6: título RADAR CDSN en azul; hora y tiempo de actualización en rosa; CONTROLADOS, ALERTAS y TRAFICO HOY en verde.
- v1.7: WiFi apagado entre descargas; descarga cada 10 min (si falla, reintenta al minuto) y vuelve a apagar el WiFi. Icono de WiFi en el título: verde = conectado, amarillo = conectando, gris tachado en rojo = apagado.
- v1.8: alerta nueva = destello de pantalla + etiqueta NUEVA y sale la primera (hasta abrir su ficha);
  «act. hace…» en rojo si el escucha lleva más de 1 h sin subir datos; tocar «CONTROLADOS >» abre la lista
  de controlados de menor a mayor influencia (con ventaja sobre la 2.ª facción); en la ficha, conflicto con
  cuadritos verdes (días ganados) y rojos (perdidos). Cambia también `datos.h`.
- v1.9: pantalla girada 180° (GIRAR_180 1); el táctil se corrige solo. Para volver a la posición normal: #define GIRAR_180 0 en wifi.h.
- v2.0: código ordenado en pestañas (config.h, utiles.h, botones.h, mapa.h, panel.h, ficha.h, red.h);
  posiciones con nombre en config.h; una sola tabla de botones (dibujar y tocar); senos/cosenos y
  distancias precalculados (el barrido gasta menos CPU); nombres cortos («Hyades SU-N b7-5») desde la carga.
  TICK: en el panel «PROX. TICK ~15:30» con el sistema y cuánto falta; en la ficha último tick (± margen)
  y próximo previsto. Necesita el escucha con detección de tick (escucha_faccion.py con tick_track).
  La escala «anillo X ly» pasa a la esquina inferior derecha del mapa; TRAFICO HOY sin la palabra «naves».
- v2.1: hasta 120 sistemas (tabla en memoria dinámica y textos internos algo más cortos para que quepa) (la facción ya va por 78); PROX. TICK usa el tick del sistema solo si su
  previsión es fiable (± 3 h o menos) y si no, el tick global de la galaxia (+24 h).
  Escucha: cruza ventanas de hasta 20 h de varios días (las cortas pesan más) y lee el tick global
  de tick.edcd.io cada 30 min (campo tick_global).
- v2.2: el mapa se dibuja en memoria (sprite de 4 bits, 16 colores, 43 KB) y solo se manda a la pantalla
  lo que cambia: sin nombres cortados ni restos del barrido; estela en 7 tonos.
  Ficha: botón GRAFICA / FACCIONES con la gráfica de influencia (escalones, últimos 10 cambios).
  Escucha: guarda el histórico de influencia de cada sistema (campo hinf, últimos 14 cambios).
- v2.2b: el mapa en memoria se suelta durante la descarga y se vuelve a crear al repintar (arregla JSON NoMemory).
- v2.2c: el mapa en memoria va en dos mitades de 21,6 KB (caben en la RAM troceada tras la descarga); si no hay sitio, reintenta cada 5 s.
- v2.3: faccion.json se lee sistema a sistema (sin cargarlo entero): arregla JSON NoMemory al crecer la facción (ya 91 sistemas); se ignoran los sistemas donde CDSN ya no está.
- v2.3b: la tabla de sistemas se reserva en setup(); si no hay memoria lo dice en pantalla en vez de reiniciarse.
- v2.4: aviso POSIBLE ATAQUE / ACTIVIDAD INUSUAL por pico de visitas, con las mismas reglas que la web (hoy o ayer ≥ 5 pilotos y ≥ 3 veces la media de los 7 días anteriores; si además la influencia baja ≥ 1 punto desde ayer, POSIBLE ATAQUE).
  Página VISITAS (tocar el título del mapa o «TRAFICO HOY >»): sistemas por pilotos de hoy, ayer y media de 7 días, primero los que están en peligro; tocar una fila abre su ficha.
  Página RESUMEN (tocar el título de VISITAS): hora grande, próximo tick, controlados, alertas, pilotos de hoy y sistemas en peligro; cualquier toque vuelve al mapa.
  Salvapantallas: a los 5 min sin tocar, carrusel de 4 min (mapa 2 min, visitas 1 min, resumen 1 min); un toque lo quita y vuelve al mapa; una alerta nueva lo devuelve al mapa.
  Hasta 140 sistemas (si no hay memoria para 140, reserva lo que quepa de 10 en 10 y lo dice por el Monitor Serie; si la facción no cabe, RESUMEN avisa en rojo).
- v2.5: pantalla de alerta POSIBLE ATAQUE: sale sola cuando aparece un posible ataque nuevo (enciende la pantalla aunque esté en negro), con marco rojo que late, pilotos, influencia y próximo tick;
  se queda hasta pulsar VISTO o VER FICHA (SIGUIENTE si hay varios). Mientras haya algún posible ataque, el carrusel la incluye 30 s en cada vuelta.
  VISITAS solo muestra los sistemas con alguna visita en los últimos 5 días (y siempre los que tienen pico).

- v2.6: avisos de conflicto según el marcador y el día (1–7, lo cuenta el escucha v10): ⚔/✉ DEFENSA EN CURSO, A UN DÍA DE GANAR (verde parpadeando), VICTORIA SEGURA (verde), DISPUTADO (amarillo, parpadea si hay empate con días jugados), DÍA DECISIVO y SISTEMA EN DERROTA (rojo parpadeando y pantalla grande de alerta, con qué se juega hoy y qué hay en juego), GUERRA/ELECCIONES PEND. (morado). Espadas = guerra, sobre = elecciones. Con un conflicto, las visitas ya no dan POSIBLE ATAQUE. ACTIVIDAD A FAVOR (verde) si hay pico de visitas y sube la influencia ≥ 0,5; ACTIVIDAD INUSUAL y avisos en naranja. (La prueba de colores del arranque se quitó en la v2.8.)
- v2.6.1: el mapa se guarda en memoria en 4 trozos de 10,8 KB en vez de 2 de 21,6 KB: tras el WiFi la RAM queda troceada y no cabían ("Mapa en memoria: SIN MEMORIA")..
- v2.7: arranca en el mapa (sin saltar a la pantalla de alerta); franja EXPANSION PEND.; avisos leves con aro fino; el parpadeo se atenúa en vez de apagarse.
- v2.8: sin prueba de colores. **Datos guardados en la placa**: al encender sale el mapa al momento con los de la última descarga. Si la descarga falla, reintenta enseguida 2 veces (cada 3 s). **Pantalla ESTADO**: pulsación larga en el título (versión, WiFi, última descarga, errores, RAM, tiempo encendido). **Actualización sin cable (OTA)**: cada 6 h mira `firmware/version.txt`; si hay versión nueva sale en verde en el título y en ESTADO un botón ACTUALIZAR que baja `firmware/radar.bin` y se reinicia. El WiFi y el giro se guardan en la placa al grabar con cable (las versiones OTA van sin tu WiFi). Esquema de particiones: el normal («Default 4MB with spiffs»).
- v2.9: totales reales: en el resumen sale «N de TOTAL» con todos los sistemas de la facción aunque el radar solo cargue 140.
- v3.0: el empate en guerra o elecciones sale como **⚔/✉ EMPATE - COLABORA!** (amarillo; parpadea si hay días jugados), en vez de DISPUTADO.
- v3.1: **se actualiza sola**: cuando GitHub tiene versión nueva, el radar la instala él solo (si no hay alarmas y nadie ha tocado la pantalla en 2 min). GitHub compila `firmware/radar.bin` y sube `version.txt` solo al hacer Merge (Action «Compilar radar»).
- v3.2: la pantalla ESTADO enseña la IP del radar (la de la última conexión; el WiFi se apaga entre descargas).
- v3.3: mira la versión de GitHub **antes** de bajar los datos (con la RAM sin trocear; salía «?») y escribe el motivo si falla. Si el escucha lleva más de 1 h sin actualizar, el título pone **ESCUCHA PARADO** en rojo (y ESTADO también).
- v3.8: **ESTADO sin táctil**: mantener BOOT 2 segundos la abre (BOOT corto vuelve al mapa) y dura 3 minutos. Línea **Tactil** en vivo: si el chip contesta, la presión y si el pin 11 (IRQ, GPIO 4) nota el dedo, para saber si falla un cable o el táctil. Con el salvapantallas, mantener el dedo en el título abre ESTADO, y el primer toque pone «toca otra vez» en el título.
- v3.5: conflictos **terminados** (el juego los manda con estado vacío y el marcador final): VICTORIA (verde), DERROTA (rojo) o EMPATE con el marcador, igual que la web v2.11.
- v3.4: página **CONFLICTOS**: todas las guerras y elecciones (en marcha y pendientes) con aviso, marcador, día, contra quién y qué hay en juego, de más a menos urgente; tocar una abre su ficha. Se llega tocando el título en VISITAS (mapa → visitas → conflictos → resumen) y entra en el carrusel (45 s) solo si hay alguna.
- v3.9: **sin táctil, todo con el botón BOOT**, y pase automático de pantallas. Lee `radar.txt` de `cdsn-datos` (unos 70 KB) en vez de `faccion.json` (1,7 MB): **caben 300 sistemas** (antes 140) y las alertas son **las mismas que las de la web**.
  En la memoria rápida quedan unos 150 bytes por sistema (antes 716); las facciones, la gráfica y los textos se leen de `radar.txt`, guardado en la placa.
  Panel nuevo sin botones: lo más grave primero, **POR VISITAR** con los días sin datos, y cuenta atrás del tick (roja en la última hora). Los sistemas con más de 3 días y medio sin datos salen apagados en el mapa.
  **Fichas automáticas** de los sistemas en alerta (facciones y gráfica), página **CAMBIOS** (lo que sube, lo que baja y los conflictos nuevos desde el último tick), **titular del SITREP** abajo y símbolo de **RAXXLA** parpadeando las 48 h siguientes a cada transmisión de la sonda.
  **Modo noche**: solo la encienden BOOT (5 min) o una alarma grave nueva (10 min): posible ataque, sistema en derrota o retirada inminente. Un DÍA DECISIVO espera a la mañana.
  Una alarma ya no impide que se instale sola la versión nueva; solo espera mientras esté a la vista la pantalla de una alarma recién llegada.
