// RADAR CDSN - Caballeros de Sion en una pantalla Kuman 3,5" con ESP32 WROOM-32U
// Lee radar.txt de GitHub (ortemedder/cdsn-datos) cada 10 minutos: los sistemas con las mismas alertas que la web.
// Sin tactil desde la v3.9 (el panel esta averiado): se maneja con el boton BOOT y pasa solo de pantalla.
// Librerias: TFT_eSPI (Bodmer, con nuestro User_Setup.h) y ArduinoJson 7 (Benoit Blanchon).
// Placa: ESP32 Dev Module · paquete esp32 2.0.17.
//
// Archivos (pestanas del Arduino IDE):
//   radar.ino  arranque y bucle                config.h  version, posiciones, colores, tiempos
//   datos.h    lectura de radar.txt            reserva.h plan B: faccion.json si no hay radar.txt
//   utiles.h   ayudas (textos, horas, colores) mapa.h    radar, nombres y aros
//   panel.h    titulo, panel derecho, titular del SITREP y senal de RAXXLA
//   ficha.h    ficha de sistema y lista        conflictos.h pagina CONFLICTOS (guerras y elecciones)
//   visitas.h  VISITAS, RESUMEN, CAMBIOS, alerta, modo noche, pase automatico y boton BOOT
//   red.h      WiFi y descarga                 estado.h  WiFi guardado, actualizacion sin cable (OTA) y ESTADO
//   mi_wifi.h  TU WiFi (no se toca al actualizar)

#include <new>
#include "config.h"
#include "reserva.h"
#include "utiles.h"
#include "mapa.h"
#include "panel.h"
#include "ficha.h"
#include "conflictos.h"
#include "visitas.h"
#include "estado.h"
#include "red.h"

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
  pinMode(BOTON_BOOT, INPUT_PULLUP);
  cargaWifi();                                     // WiFi y giro: de mi_wifi.h o los guardados en la placa
  tft.init(); tft.setRotation(girar ? 3 : 1);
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
  actualiza(true);
  tPase = millis();
}

void tickBoot(uint32_t m) {                        // distingue 1 pulsacion, 2 seguidas y mantener 2 segundos
  static bool puls = false, largo = false; static uint32_t tBaja = 0, tSube = 0; static int veces = 0;
  bool b = digitalRead(BOTON_BOOT) == LOW;
  if (b) tUltBoot = m;
  if (b && !puls && m - tSube > 30) { puls = true; largo = false; tBaja = m; }
  if (b && puls && !largo && m - tBaja > BOOT_LARGO_MS) { largo = true; veces = 0; bootLargo(); }
  if (!b && puls && m - tBaja > 30) { puls = false; tSube = m; if (!largo) veces++; }
  if (veces >= 2) { veces = 0; bootDoble(); }
  else if (veces == 1 && !puls && m - tSube > BOOT_DOBLE_MS) { veces = 0; bootCorto(); }
}

void loop() {
  uint32_t m = millis();
  tickBoot(m);

  if (pasado(tDescarga) > CADA_MS && pasado(tUltBoot) > 3000) actualiza(false);   // cada 10 min

  // version nueva en GitHub -> se instala sola (un intento por version; sin una alarma a la vista ni nadie usando BOOT)
  static char autoVer[12] = "";
  if (hayNueva() && strcmp(autoVer, verGit) && !alertaFija && modo != ESTADO && pasado(tUltBoot) > 120000) {
    strncpy(autoVer, verGit, sizeof autoVer - 1); actualizaFirmware();
  }
  if (modo == ESTADO && pasado(tPagina) > VUELVE_ESTADO_MS) { modo = MAPA; carrusel = true; pasoPase = 0; tPase = millis(); if (hayDatos) pantallaMapa(); }
  if (!hayDatos) return;

  tickNoche();
  if (alertaFija && pasado(tAlerta) > ALERTA_FIJA_MS) { alertaFija = false; carrusel = true; tPase = millis(); }
  if (!carrusel && pasado(tUltBoot) > VUELVE_MS) { carrusel = true; tPase = millis(); pasoPase = 0; if (modo != MAPA && modo != ESTADO && modo != ALERTA) pantallaMapa(); }
  tickPase();
  if (!carrusel && pasado(tPagina) > PAGINA_MS && (modo == LISTA || modo == VISITAS || modo == CONFLICTOS || modo == CAMBIOS)) pasaPagina();
  m = millis();
  if (modo == MAPA) {
    if (m - tPaso >= MS_PASO) { tPaso = m; tickMapa(); }
    if (m - tReloj > 30000) { tReloj = m; titulo("RADAR CDSN"); panelTick(); }
    tickPanel(m); tickParpadeo();
  } else if (modo == ALERTA) tickAlerta(m);
  else if (modo == FICHA) tickParpadeo();
  else if (modo == RESUMEN && m - tReloj > 30000) { tReloj = m; pantallaResumen(false); }   // hora al dia
}
