// estado.h - (v2.8) WiFi guardado en la placa, datos guardados (cache), actualizacion sin cable (OTA) y pantalla ESTADO
#pragma once




// ---------- WiFi y giro guardados en la placa ----------
// Al grabar con cable con tu mi_wifi.h, el WiFi se guarda en la placa. Las versiones que llegan sin cable (OTA)
// se compilan sin tu WiFi (para no subir la clave a GitHub) y usan el guardado.
bool fsOk = false;
void iniciaFS() { fsOk = LittleFS.begin(true); Serial.printf("Memoria de datos: %s\n", fsOk ? "OK" : "FALLO"); }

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

// ---------- datos guardados: al encender sale el mapa al momento con el ultimo radar.txt ----------
bool leeCache() {
  if (!fsOk) return false;
  LittleFS.remove("/datos.bin");                   // de la v3.8 y anteriores
  if (!enteroTxt(RUTA_TXT) || !cargaTxt(datos)) return false;
  cacheT = datos.t; desdeCache = true;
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

// ---------- pantalla ESTADO (BOOT 2 segundos) ----------
void filaEstado(int k, const char *nom, const char *val, uint16_t c) {
  int y = 32 + k * 19;
  tft.setTextDatum(TL_DATUM); tft.setTextColor(NAR_MED); tft.drawString(nom, 8, y, 2);
  tft.setTextColor(c); tft.drawString(val, 150, y, 2);
}

void pantallaEstado() {
  modo = ESTADO; tPagina = millis();
  tft.fillScreen(TFT_BLACK); titulo("ESTADO");
  char t[96], h[8], d[24];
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
  filaEstado(5, "Datos", t, escuchaParado() ? ROJO : BLANCO);
  filaEstado(6, "Avisos", !datos.t ? "sin datos" : datos.version ? "los de la web (radar.txt)" : "RESERVA: no hay radar.txt en GitHub", datos.version || !datos.t ? BLANCO : AMAR);
  if (cacheT) { haceTexto(d, sizeof d, cacheT); snprintf(t, sizeof t, "guardados (%s)%s", d, desdeCache ? ", arranco con ellos" : ""); }
  else strcpy(t, fsOk ? "aun no guardados" : "memoria con fallo");
  filaEstado(7, "Datos guardados", t, fsOk ? BLANCO : ROJO);
  snprintf(t, sizeof t, "%u KB libres (bloque mayor %u KB)", ESP.getFreeHeap() / 1024, ESP.getMaxAllocHeap() / 1024);
  filaEstado(8, "RAM", t, ESP.getMaxAllocHeap() < 40000 ? AMAR : BLANCO);
  duracion(d, sizeof d, millis() / 1000);
  filaEstado(9, "Encendido", d, BLANCO);
  int ini = datos.nocheIni == -2 ? NOCHE_INI : datos.nocheIni, fin = datos.nocheIni == -2 ? NOCHE_FIN : datos.nocheFin;
  if (ini < 0) strcpy(t, "no se apaga"); else snprintf(t, sizeof t, "en negro de %02d:%02d a %02d:%02d", ini / 60, ini % 60, fin / 60, fin % 60);
  filaEstado(10, "Noche", t, BLANCO);
  // que hace el boton
  tft.drawFastHLine(0, 246, ANCHO, NAR_OSC); tft.setTextDatum(TL_DATUM);
  tft.setTextColor(NAR); tft.drawString("BOOT 1 vez: pagina siguiente    2 veces: zoom    2 segundos: ESTADO", 8, 252, 2);
  if (hayNueva()) { snprintf(t, sizeof t, "BOOT 2 segundos: INSTALAR %s", verGit); tft.setTextColor(VERDE); tft.drawString(t, 8, 280, 4); }
  else { tft.setTextColor(NAR_MED); tft.drawString("Aqui: 1 vez vuelve al mapa. No hay version nueva.", 8, 274, 2); }
}
