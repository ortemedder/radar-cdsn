// estado.h - (v2.8) WiFi guardado en la placa, datos guardados (cache), actualizacion sin cable (OTA) y pantalla ESTADO
#pragma once




// ---------- WiFi y giro guardados en la placa ----------
// Al grabar con cable con tu mi_wifi.h, el WiFi se guarda en la placa. Las versiones que llegan sin cable (OTA)
// se compilan sin tu WiFi (para no subir la clave a GitHub) y usan el guardado.
void cargaWifi() {
  Preferences p; p.begin("radar", false);
  if (strcmp(WIFI_NOMBRE, "TU_WIFI")) {            // mi_wifi.h con WiFi de verdad: se guarda
    p.putString("nom", WIFI_NOMBRE); p.putString("clave", WIFI_CLAVE); p.putBool("girar", GIRAR_180);
  }
  p.getString("nom", wifiNom, sizeof wifiNom); p.getString("clave", wifiClave, sizeof wifiClave);
  girar = p.getBool("girar", GIRAR_180);
  p.end();
  if (!wifiNom[0]) { strncpy(wifiNom, WIFI_NOMBRE, sizeof wifiNom - 1); strncpy(wifiClave, WIFI_CLAVE, sizeof wifiClave - 1); }
}

// ---------- datos guardados: al encender sale el mapa al momento ----------
const uint32_t MAGIA = 0xCD5A0028;
struct CabCache {
  uint32_t magia; uint16_t tamSis; char ver[12];
  int n, sinSitio; long t, tickGlobal;
  int controlados, alertas, trafHoy, ataques, inusuales, favor, alarmas;
  int ctrlFuera;
};
bool fsOk = false;

void iniciaFS() { fsOk = LittleFS.begin(true); Serial.printf("Memoria de datos: %s\n", fsOk ? "OK" : "FALLO"); }

void guardaCache() {
  if (!fsOk) return;
  CabCache c; memset(&c, 0, sizeof c);
  c.magia = MAGIA; c.tamSis = sizeof(Sis); strncpy(c.ver, VERSION, sizeof c.ver - 1);
  c.n = datos.n; c.sinSitio = datos.sinSitio; c.t = datos.t; c.tickGlobal = datos.tickGlobal;
  c.controlados = datos.controlados; c.alertas = datos.alertas; c.trafHoy = datos.trafHoy; c.ataques = datos.ataques;
  c.inusuales = datos.inusuales; c.favor = datos.favor; c.alarmas = datos.alarmas; c.ctrlFuera = datos.ctrlFuera;
  fs::File f = LittleFS.open("/datos.tmp", "w"); if (!f) return;
  bool ok = f.write((uint8_t *)&c, sizeof c) == sizeof c && f.write((uint8_t *)datos.s, datos.n * sizeof(Sis)) == datos.n * sizeof(Sis);
  f.close();
  if (!ok) { LittleFS.remove("/datos.tmp"); return; }
  LittleFS.remove("/datos.bin"); LittleFS.rename("/datos.tmp", "/datos.bin");   // se cambia de golpe: nunca queda a medias
  cacheT = datos.t;
}

bool leeCache() {
  if (!fsOk) return false;
  fs::File f = LittleFS.open("/datos.bin", "r"); if (!f) return false;
  CabCache c;
  bool ok = f.read((uint8_t *)&c, sizeof c) == sizeof c && c.magia == MAGIA && c.tamSis == sizeof(Sis)
            && !strcmp(c.ver, VERSION) && c.n > 0 && c.n <= datos.cap
            && f.read((uint8_t *)datos.s, c.n * sizeof(Sis)) == c.n * sizeof(Sis);
  f.close();
  if (!ok) return false;                           // de otra version o roto: se espera a la descarga
  datos.n = c.n; datos.sinSitio = c.sinSitio; datos.t = c.t; datos.tickGlobal = c.tickGlobal;
  datos.controlados = c.controlados; datos.alertas = c.alertas; datos.trafHoy = c.trafHoy; datos.ataques = c.ataques;
  datos.inusuales = c.inusuales; datos.favor = c.favor; datos.alarmas = c.alarmas; datos.ctrlFuera = c.ctrlFuera;
  for (int i = 0; i < datos.n; i++) datos.s[i].nueva = false;
  cacheT = c.t; desdeCache = true;
  return true;
}

// ---------- version nueva en GitHub y actualizacion sin cable ----------
const char *URL_VER = "https://raw.githubusercontent.com/ortemedder/radar-cdsn/main/firmware/version.txt";
const char *URL_BIN = "https://raw.githubusercontent.com/ortemedder/radar-cdsn/main/firmware/radar.bin";
const uint32_t CADA_VER_MS = 6UL * 3600 * 1000;    // mira si hay version nueva cada 6 h

long numVersion(const char *v) {                   // "v2.10.1" -> 21001
  int a = 0, b = 0, c = 0; if (*v == 'v') v++;
  sscanf(v, "%d.%d.%d", &a, &b, &c); return a * 10000L + b * 100 + c;
}
bool hayNueva() { return verGit[0] && numVersion(verGit) > numVersion(VERSION); }

void miraVersion() {                               // con el WiFi ya encendido (lo llama la descarga)
  if (tVer && millis() - tVer < CADA_VER_MS) return;
  WiFiClientSecure cli; cli.setInsecure();
  HTTPClient http; http.setTimeout(10000);
  Serial.printf("Mirando version (bloque mayor %u)\n", ESP.getMaxAllocHeap());
  if (!http.begin(cli, URL_VER)) { Serial.println("Version en GitHub: ? (URL)"); return; }
  int cod = http.GET();
  if (cod == 200) {
    String v = http.getString(); v.trim();
    if (v.length() > 1 && v.length() < sizeof verGit && v[0] == 'v') { strcpy(verGit, v.c_str()); tVer = millis(); }
  }
  http.end(); cli.stop();
  if (tVer && cod == 200) Serial.printf("Version en GitHub: %s\n", verGit);
  else Serial.printf("Version en GitHub: ? (HTTP %d %s)\n", cod, cod < 0 ? http.errorToString(cod).c_str() : "");
}

void barraOta(int hecho, int total) {
  if (total <= 0) return;
  int w = (long)hecho * 400 / total;
  tft.fillRect(40, 190, w, 20, VERDE);
}

void actualizaFirmware() {
  modo = ESTADO;
  tft.fillScreen(TFT_BLACK); titulo("ACTUALIZANDO", verGit);
  tft.setTextDatum(MC_DATUM); tft.setTextColor(NAR);
  tft.drawString("Bajando la version nueva...", ANCHO / 2, 100, 4);
  tft.setTextColor(ROJO); tft.drawString("NO LO APAGUES", ANCHO / 2, 145, 4);
  tft.drawRect(38, 188, 404, 24, NAR_OSC);
  liberaSprite();
  if (!conectaWifi()) { strcpy(ultimoError, "sin WiFi"); apagaWifi(); pantallaEstado(); return; }
  WiFiClientSecure cli; cli.setInsecure();
  httpUpdate.rebootOnUpdate(true);                 // si sale bien, se reinicia solo con la version nueva
  httpUpdate.onProgress(barraOta);
  t_httpUpdate_return r = httpUpdate.update(cli, URL_BIN);
  apagaWifi();
  if (r != HTTP_UPDATE_OK) {                       // sigue con la version de antes
    snprintf(ultimoError, sizeof ultimoError, "OTA: %s", httpUpdate.getLastErrorString().c_str());
    tft.setTextColor(ROJO); tft.drawString(ultimoError, ANCHO / 2, 240, 2);
    delay(4000); pantallaEstado();
  }
}

// ---------- diagnostico del tactil (v3.8, lineas "Tactil" de ESTADO) ----------
// El chip tactil contesta por MISO (pin 21 de la pantalla) cuando se le elige con su CS (pin 26). Aparte, su
// pin 11 (IRQ) baja solo cuando el panel nota el dedo. Con las dos cosas se sabe por donde falla.
const uint16_t Z_TOQUE = 600;                      // presion minima que usa getTouch()
struct { bool contesta, dedo; uint16_t z, zMax; bool irqAlto, irqVisto, toque; } tac;

void reiniciaTactil() { memset(&tac, 0, sizeof tac); }

// Con la resistencia interna hacia arriba, si nadie contesta se leen todo unos (8191); el chip da como mucho 4095
bool chipContesta() {
  uint16_t x, y;
  gpio_set_pull_mode((gpio_num_t)TFT_MISO, GPIO_PULLUP_ONLY); delayMicroseconds(50);
  tft.getTouchRaw(&x, &y);
  gpio_set_pull_mode((gpio_num_t)TFT_MISO, GPIO_FLOATING);
  return x != 8191 || y != 8191;
}

bool irqBajo() { for (int i = 0; i < 5; i++) { if (digitalRead(PIN_IRQ_TACTIL)) return false; delayMicroseconds(200); } return true; }

void leeTactil() {
  tac.contesta = chipContesta();
  tac.z = tac.contesta ? tft.getTouchRawZ() : 0; if (tac.z < 20) tac.z = 0;   // sin temblores en reposo
  tac.zMax = max(tac.zMax, tac.z);
  tac.dedo = irqBajo();
  if (!tac.dedo) tac.irqAlto = true;
  else if (tac.irqAlto) tac.irqVisto = true;       // solo cuenta si antes estaba suelto (si no, seria un cable a masa)
}

const char *diagTactil(uint16_t &c) {
  c = VERDE; if (tac.toque) return "BIEN: el toque llega";
  c = ROJO;
  if (!tac.contesta) return tac.irqVisto ? "nota el dedo, NO contesta: cable 21 o 26" : "NO contesta: cable 21 o 26, o el chip";
  c = AMAR;
  if (tac.zMax > Z_TOQUE) return "nota el dedo, pero la lectura no es firme";
  if (tac.irqVisto || tac.zMax > 100) return "nota algo, pero muy flojo";
  return "contesta. Aprieta fuerte la pantalla";
}

void filaEstado(int k, const char *nom, const char *val, uint16_t c);
void pintaTactil() {
  char t[64]; uint16_t c; const char *d = diagTactil(c);
  tft.fillRect(150, 36 + 9 * 22, ANCHO - 150, 40, TFT_BLACK);
  filaEstado(9, "Tactil", d, c);
  snprintf(t, sizeof t, "presion %u (max %u)  pin 11: %s", tac.z, tac.zMax, tac.dedo ? "DEDO" : tac.irqVisto ? "suelto (antes si)" : "suelto");
  filaEstado(10, "", t, BLANCO);
}

void tickEstado(uint32_t m, bool toque) {          // 5 veces por segundo; repinta solo si cambia algo
  static uint32_t t = 0;
  if (toque) tac.toque = true;
  if (m - t < 200) return;
  t = m;
  auto antes = tac;
  leeTactil();
  if (tac.dedo && tac.irqAlto) tFicha = millis();  // mientras se prueba, no se va al mapa
  if (memcmp(&antes, &tac, sizeof tac) || toque) pintaTactil();
}

// ---------- pantalla ESTADO (toque largo en el titulo, o BOOT 2 segundos) ----------
void abreEstado() { reiniciaTactil(); pantallaEstado(); }

void filaEstado(int k, const char *nom, const char *val, uint16_t c) {
  int y = 36 + k * 22;
  tft.setTextDatum(TL_DATUM); tft.setTextColor(NAR_MED); tft.drawString(nom, 8, y, 2);
  tft.setTextColor(c); tft.drawString(val, 150, y, 2);
}

void pantallaEstado() {
  modo = ESTADO; tFicha = millis();
  tft.fillScreen(TFT_BLACK); titulo("ESTADO");
  char t[80], h[8], d[24];
  snprintf(t, sizeof t, "%s   (GitHub: %s)", VERSION, verGit[0] ? verGit : "sin mirar");
  filaEstado(0, "Version", t, hayNueva() ? VERDE : BLANCO);
  const char *cal = rssiUlt >= -60 ? "buena" : rssiUlt >= -72 ? "normal" : "flojita";
  if (rssiUlt) snprintf(t, sizeof t, "%s  IP %s  %d dBm (%s)", wifiNom, ipUlt, rssiUlt, cal); else snprintf(t, sizeof t, "%s  (sin conectar aun)", wifiNom);
  filaEstado(1, "WiFi", t, rssiUlt && rssiUlt < -72 ? AMAR : BLANCO);
  if (tUltOk) { horaLocal(h, sizeof h, tUltOk); duracion(d, sizeof d, ahora() - tUltOk); snprintf(t, sizeof t, "%s (hace %s)", h, d); }
  else strcpy(t, "ninguna aun");
  filaEstado(2, "Ultima descarga", t, BLANCO);
  snprintf(t, sizeof t, "%u buenas, %u fallos", descOk, descFallos);
  filaEstado(3, "Descargas", t, descFallos ? AMAR : BLANCO);
  filaEstado(4, "Ultimo error", ultimoError[0] ? ultimoError : "ninguno", ultimoError[0] ? ROJO : VERDE);
  if (datos.t) { haceTexto(d, sizeof d, datos.t); snprintf(t, sizeof t, "%d sistemas (caben %d), escucha %s", datos.n, datos.cap, d); }
  else strcpy(t, "sin datos");
  if (escuchaParado()) strncat(t, "  PARADO", sizeof t - strlen(t) - 1);
  filaEstado(5, "Datos", t, escuchaParado() ? ROJO : BLANCO);
  if (cacheT) { haceTexto(d, sizeof d, cacheT); snprintf(t, sizeof t, "guardados (%s)%s", d, desdeCache ? ", arranco con ellos" : ""); }
  else strcpy(t, fsOk ? "aun no guardados" : "memoria con fallo");
  filaEstado(6, "Datos guardados", t, fsOk ? BLANCO : ROJO);
  snprintf(t, sizeof t, "%u KB libres (bloque mayor %u KB)", ESP.getFreeHeap() / 1024, ESP.getMaxAllocHeap() / 1024);
  filaEstado(7, "RAM", t, ESP.getMaxAllocHeap() < 40000 ? AMAR : BLANCO);
  duracion(d, sizeof d, millis() / 1000);
  filaEstado(8, "Encendido", d, BLANCO);
  leeTactil(); pintaTactil();
  if (hayNueva()) { snprintf(t, sizeof t, "ACTUALIZAR %s", verGit); boton(LSIG_X, VOLVER_Y, 250, VOLVER_H, t, VERDE, 2); }
  dibujaBotones(ESTADO);
}
