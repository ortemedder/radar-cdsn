// RADAR CDSN - Caballeros de Sion en una pantalla Kuman 3,5" con ESP32 WROOM-32U
// Lee faccion.json de GitHub (ortemedder/cdsn-datos) cada 10 minutos.
// Librerias: TFT_eSPI (Bodmer, con nuestro User_Setup.h) y ArduinoJson 7 (Benoit Blanchon).
// Placa: ESP32 Dev Module · paquete esp32 2.0.17.
//
// Archivos (pestanas del Arduino IDE):
//   radar.ino  arranque, bucle y toques        config.h  version, posiciones, colores, estado
//   datos.h    lectura de faccion.json         utiles.h  ayudas (textos, horas, colores)
//   botones.h  tabla de botones                mapa.h    radar, nombres y aros
//   panel.h    titulo, panel y alertas         ficha.h   ficha de sistema y lista
//   red.h      WiFi y descarga                 mi_wifi.h TU WiFi (no se toca al actualizar)
//   visitas.h  paginas VISITAS y RESUMEN, salvapantallas (carrusel)
//   conflictos.h pagina CONFLICTOS (guerras y elecciones)
//   estado.h   WiFi guardado, datos guardados, actualizacion sin cable (OTA) y pantalla ESTADO

#include <new>
#include "config.h"
#include "utiles.h"
#include "botones.h"
#include "mapa.h"
#include "panel.h"
#include "ficha.h"
#include "conflictos.h"
#include "red.h"
#include "visitas.h"
#include "estado.h"

void toque(int x, int y) {
  if (pulsaBoton(x, y)) return;                    // botones de la tabla (todas las pantallas)
  if (modo == LISTA) { tocaLista(x, y); return; }
  if (modo == VISITAS) { tocaVisitas(x, y); return; }
  if (modo == CONFLICTOS) { tocaConflictos(x, y); return; }
  if (modo == RESUMEN) { pantallaMapa(); return; }  // cualquier toque: al mapa
  if (modo == ALERTA || modo == ESTADO) return;   // solo los botones
  if (modo != MAPA) return;
  fichaVuelve = MAPA;
  for (int k = 0; k < AL_N; k++) {                 // cajas de alerta
    int i = orden[pagAlerta * AL_N + k];
    if (i >= 0 && dentro(x, y, PX, AL_Y + k * AL_PASO, PW, AL_H + 2)) { pantallaFicha(i); return; }
  }
  if (nExp && dentro(x, y, MX + EXP_X - 4, MY + EXP_Y - 4, EXP_W + 8, EXP_H + 8)) {   // franja de expansion: ver / ocultar sus aros
    verExp = !verExp; calculaPantalla(); dibujaMapaEntero(); return;
  }
  if (dentro(x, y, MX, MY, MW, MH)) {              // mapa: sistema o centrar ahi
    int i = sistemaEn(x, y);
    if (i >= 0) { pantallaFicha(i); return; }
    float k = ZOOMS[zoom];
    centroX += (x - CX) / k; centroZ -= (y - CY) / k;
    pantallaMapa();
  }
}

void apagar() { modo = APAGADA; alertaFija = false; tft.fillScreen(TFT_BLACK); }

void colores() {
  NAR = tft.color565(255, 140, 0);    NAR_MED = tft.color565(170, 95, 10);  NAR_OSC = tft.color565(80, 45, 0);
  FONDO = tft.color565(18, 11, 2);    REJILLA = tft.color565(55, 32, 5);    LINEA = tft.color565(30, 18, 3);
  VERDE = tft.color565(90, 220, 120); AMAR = tft.color565(255, 210, 40);    AZUL = tft.color565(90, 170, 255);
  ROJO = tft.color565(255, 70, 50);   ROSA = tft.color565(255, 110, 200);   BLANCO = TFT_WHITE;
  ILUM = tft.color565(255, 235, 180);
  NAR_AV = tft.color565(255, 100, 0); ROJO_OSC = tft.color565(90, 18, 12); AMAR_AV = tft.color565(255, 235, 0);
  MORADO = tft.color565(175, 95, 255);
  for (int i = 0; i < N_ESTELA; i++) {
    float t = (float)i / N_ESTELA;
    estela[i] = i == 0 ? tft.color565(255, 200, 90) : mezcla(tft.color565(200, 110, 0), FONDO, t * t * 0.4f + t * 0.6f);
  }
}

void presentacion() {
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(NAR_MED); tft.drawString("Cmdr", ANCHO / 2, 95, 4);
  tft.setTextColor(NAR); tft.setTextSize(2); tft.drawString("ORTEM ED DER", ANCHO / 2, 150, 4); tft.setTextSize(1);
  tft.drawFastHLine(90, 190, 300, NAR_OSC);
  tft.setTextColor(NAR_MED); tft.drawString("Caballeros de Sion  -  RADAR CDSN", ANCHO / 2, 212, 2);
  tft.setTextColor(NAR_OSC); tft.drawString(VERSION, ANCHO / 2, 300, 2);
  delay(3000);
}

void setup() {
  Serial.begin(115200);
  Serial.println("RADAR CDSN " VERSION);
  Serial.printf("RAM libre %u (bloque mayor %u), cada sistema %u bytes\n", ESP.getFreeHeap(), ESP.getMaxAllocHeap(), (unsigned)sizeof(Sis));
  pDatos = new (std::nothrow) Datos();
  for (int cap = MAX_SIS; pDatos && cap >= 60 && !pDatos->s; cap -= 10) {   // tabla de sistemas: hasta MAX_SIS, o lo que quepa
    pDatos->s = (Sis *)calloc(cap, sizeof(Sis));
    if (pDatos->s) pDatos->cap = cap;
  }
  if (pDatos && !pDatos->s) { delete pDatos; pDatos = nullptr; }
  if (pDatos) Serial.printf("Tabla para %d sistemas (%u bytes), RAM libre %u (bloque mayor %u)\n", pDatos->cap,
                            (unsigned)(pDatos->cap * sizeof(Sis)), ESP.getFreeHeap(), ESP.getMaxAllocHeap());
  pinMode(BOTON_BOOT, INPUT_PULLUP); pinMode(PIN_IRQ_TACTIL, INPUT_PULLUP);
  cargaWifi();                                     // WiFi y giro: de mi_wifi.h o los guardados en la placa
  tft.init(); tft.setRotation(girar ? 3 : 1); tft.setTouch(CAL);
  colores();
  if (!pDatos) {                                   // sin memoria para la tabla: se dice y se para
    tft.fillScreen(TFT_BLACK); tft.setTextColor(ROJO); tft.setTextDatum(MC_DATUM);
    tft.drawString("Sin memoria para los datos", ANCHO / 2, ALTO / 2, 4);
    Serial.println("ERROR: sin memoria para la tabla de sistemas");
    while (true) delay(1000);
  }
  preparaTablas();
  preparaSprite();
  presentacion();
  iniciaFS();
  if (leeCache()) {                                // datos guardados: el mapa sale ya, y se actualiza al descargar
    hayDatos = true; vistaPorDefecto(); marcaNuevas(); ordenaAlertas(); revisaAtaques();
    pantallaMapa(); titulo("RADAR CDSN", "conectando WiFi...");
  } else {
    tft.fillScreen(TFT_BLACK);
    titulo("RADAR CDSN", "conectando WiFi...");
    tft.setTextColor(NAR_MED); tft.setTextDatum(MC_DATUM);
    tft.drawString(wifiNom, ANCHO / 2, 160, 4);
  }
  if (conectaWifi()) {
    configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.google.com");
    for (int i = 0; i < 20 && !ahora(); i++) delay(250);
  }
  actualiza(true);
}

void loop() {
  uint32_t m = millis();

  // boton BOOT: corto = pausa del barrido (en ESTADO, volver al mapa); 2 segundos = ESTADO, aunque no vaya el tactil
  static bool bootPuls = false, bootLargo = false;
  static uint32_t tBoot = 0;
  bool b = digitalRead(BOTON_BOOT) == LOW;
  if (b && !bootPuls) { bootPuls = true; bootLargo = false; tBoot = m; }
  if (b && !bootLargo && m - tBoot > BOOT_LARGO_MS) {
    bootLargo = true; carrusel = false; tUltToque = m;   // como un toque: si no, el salvapantallas quitaria ESTADO
    if (modo != ESTADO) abreEstado();
  }
  if (!b && bootPuls && m - tBoot > 30) {
    bootPuls = false;
    if (bootLargo) {}
    else if (modo == MAPA) { pausa = !pausa; titulo("RADAR CDSN"); }
    else if (modo == ESTADO) { alertaFija = false; pantallaMapa(); }
  }

  // tactil: toque corto = accion; largo (1,5 s) en el titulo = ESTADO, en el resto = pantalla en negro
  static bool tocando = false, largo = false, despierta = false;   // despierta = este toque solo quita el salvapantallas o el negro
  static uint32_t tToque = 0, tSuelta = 0;
  static uint16_t ux, uy;                          // ultimo punto tocado
  uint16_t x, y;
  bool t = leeToque(&x, &y);                       // PRUEBA v3.8.1: toque = presion > Z_MIN
  if (t && girar) { x = ANCHO - 1 - x; y = ALTO - 1 - y; }   // el tactil se calibro sin girar
  if (t) { ux = x; uy = y; tSuelta = m; }
  if (t) tUltToque = m;
  if (t && !tocando) {
    tocando = true; tToque = m; largo = false; despierta = modo == APAGADA || carrusel;
    if (despierta) {
      if (modo != MAPA) pantallaMapa();
      titulo("RADAR CDSN", "toca otra vez"); tReloj = m - 28000;   // que se note; a los 2 s vuelve el titulo normal
    }
    carrusel = false;
  }
  if (t && !largo && m - tToque > LARGO_MS) {
    largo = true;
    if (modo == ESTADO) {}                         // ahi se aprieta para probar el tactil
    else if (uy < TIT_H + 6) abreEstado();         // tambien desde el salvapantallas
    else if (!despierta) apagar();
  }
  if (!t && tocando && m - tSuelta > 80) { tocando = false; if (!largo && !despierta && modo != APAGADA && modo != ESTADO) toque(ux, uy); }

  // descarga cada 10 min
  if (m - tDescarga > CADA_MS) actualiza(false);

  // v3.1: version nueva en GitHub -> se instala sola (sin alarmas y tras 2 min sin tocar la pantalla; un intento por version)
  static char autoVer[12] = "";
  if (hayNueva() && strcmp(autoVer, verGit) && datos.alarmas == 0 && m - tUltToque > 120000 && modo != ESTADO) {
    strncpy(autoVer, verGit, sizeof autoVer - 1); actualizaFirmware();
  }
  if (modo == ESTADO) tickEstado(m, t);
  if (!hayDatos) return;

  tickCarrusel(m);
  if (modo == MAPA) {
    if (m - tPaso >= MS_PASO) { tPaso = m; tickMapa(); }
    if (m - tReloj > 30000) { tReloj = m; titulo("RADAR CDSN"); panelTick(); }
    tickParpadeo();
  } else if (modo == ALERTA) tickAlerta(m);
  else if (modo == FICHA) tickParpadeo();
  else if (modo == RESUMEN && m - tReloj > 30000) { tReloj = m; pantallaResumen(false); }   // hora al dia
  if (!carrusel && !alertaFija && modo != MAPA && modo != APAGADA && millis() - tFicha > (modo == ESTADO ? VUELVE_ESTADO_MS : VUELVE_MS)) pantallaMapa();   // ficha, lista y paginas: vuelven solas al minuto
}
