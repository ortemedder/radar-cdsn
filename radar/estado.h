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

// ---------- lectura propia del tactil (PRUEBA v3.8.1) ----------
// No se usa getTouch(): tras un toque baja su umbral a 20 (con este panel no se soltaria nunca) y descarta el toque
// si X/Y bailan mas de 20 o caen fuera de la zona calibrada. Aqui solo decide la presion; la posicion se da por buena.
struct Crudo { int z1, z2, z; };
struct { int x, y, baila, px, py; bool hay; } ultToque;   // ultimo toque: X/Y crudas (mediana), cuanto bailan y punto de pantalla

Crudo leePresion() {                               // misma cuenta que getTouchRawZ(), con z1 y z2 por separado
  Crudo c; SPIClass &s = tft.getSPIinstance();
  s.beginTransaction(SPISettings(SPI_TOUCH_FREQUENCY, MSBFIRST, SPI_MODE0));
  digitalWrite(TOUCH_CS, LOW);
  s.transfer(0xb0); c.z1 = s.transfer16(0xc0) >> 3; c.z2 = s.transfer16(0) >> 3;
  digitalWrite(TOUCH_CS, HIGH);
  s.endTransaction();
  c.z = 4095 + c.z1 - c.z2;
  return c;
}

void ordena(int *v, int n) { for (int i = 1; i < n; i++) for (int j = i; j > 0 && v[j] < v[j - 1]; j--) { int t = v[j]; v[j] = v[j - 1]; v[j - 1] = t; } }

// X/Y crudas: mediana de 9 lecturas; "baila" = lo que se separan las 5 centrales
void leePosicion(int &x, int &y, int &baila) {
  int vx[9], vy[9];
  for (int i = 0; i < 9; i++) { uint16_t a, b; tft.getTouchRaw(&a, &b); vx[i] = a; vy[i] = b; }
  ordena(vx, 9); ordena(vy, 9);
  x = vx[4]; y = vy[4]; baila = max(vx[6] - vx[2], vy[6] - vy[2]);
}

// Como convertRawXY() de la libreria, pero lo que cae fuera se lleva al borde en vez de descartarlo
void aPantalla(int x, int y, int &px, int &py) {
  if (CAL[4] & 1) { int t = x; x = y; y = t; }
  px = (x - CAL[0]) * ANCHO / CAL[1]; py = (y - CAL[2]) * ALTO / CAL[3];
  if (CAL[4] & 2) px = ANCHO - px;
  if (CAL[4] & 4) py = ALTO - py;
  px = constrain(px, 0, ANCHO - 1); py = constrain(py, 0, ALTO - 1);
}

bool leeToque(uint16_t *x, uint16_t *y) {          // hay toque si 3 lecturas seguidas pasan de Z_MIN
  for (int i = 0; i < 3; i++) if (leePresion().z <= Z_MIN) return false;
  leePosicion(ultToque.x, ultToque.y, ultToque.baila);
  aPantalla(ultToque.x, ultToque.y, ultToque.px, ultToque.py);
  *x = ultToque.px; *y = ultToque.py;
  if (girar) { ultToque.px = ANCHO - 1 - ultToque.px; ultToque.py = ALTO - 1 - ultToque.py; }   // para pintarlo en ESTADO
  ultToque.hay = true;
  return true;
}

// ---------- diagnostico del tactil en ESTADO: presion, z1, z2, X e Y en vivo ----------
int zReposoMin, zMax; bool irqVisto;
void reiniciaTactil() { zReposoMin = 9999; zMax = 0; irqVisto = false; ultToque.hay = false; }

bool irqBajo() { for (int i = 0; i < 5; i++) { if (digitalRead(PIN_IRQ_TACTIL)) return false; delayMicroseconds(200); } return true; }

void lineaTactil(int k, const char *t, int ancho, uint16_t c) {   // con fondo y relleno: se repinta sin parpadear
  tft.setTextDatum(TL_DATUM); tft.setTextColor(c, TFT_BLACK); tft.setTextPadding(ancho);
  tft.drawString(t, 90, 36 + k * 22, 2);
  tft.setTextPadding(0);
}

void pintaTactil(bool toque) {
  char t[80];
  Crudo c = leePresion();
  zReposoMin = min(zReposoMin, c.z); zMax = max(zMax, c.z);
  bool irq = irqBajo(); irqVisto |= irq;
  snprintf(t, sizeof t, "presion %d (min %d, max %d)  %s", c.z, zReposoMin, zMax, toque ? "TOQUE" : "sin toque");
  lineaTactil(9, t, ANCHO - 90, toque ? VERDE : BLANCO);
  snprintf(t, sizeof t, "z1 %d   z2 %d   pin 11: %s", c.z1, c.z2, irq ? "DEDO" : irqVisto ? "suelto (antes si)" : "suelto");
  lineaTactil(10, t, ANCHO - 90, BLANCO);
  if (ultToque.hay) snprintf(t, sizeof t, "ultimo toque: X %d Y %d baila %d", ultToque.x, ultToque.y, ultToque.baila);
  else { int x, y, b; leePosicion(x, y, b); snprintf(t, sizeof t, "sin tocar: X %d Y %d baila %d", x, y, b); }
  lineaTactil(11, t, 275, ultToque.hay ? VERDE : BLANCO);
}

void tickEstado(uint32_t m, bool toque) {          // 5 veces por segundo
  static uint32_t t = 0;
  if (m - t < 200) return;
  t = m;
  if (toque) { tFicha = millis(); tft.fillCircle(ultToque.px, ultToque.py, 3, NAR); }   // punto donde el radar cree que tocas
  pintaTactil(toque);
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
  tft.setTextDatum(TL_DATUM); tft.setTextColor(NAR_MED); tft.drawString("Tactil", 8, 36 + 9 * 22, 2);
  pintaTactil(false);
  if (hayNueva()) { snprintf(t, sizeof t, "ACTUALIZAR %s", verGit); boton(LSIG_X, VOLVER_Y, 250, VOLVER_H, t, VERDE, 2); }
  dibujaBotones(ESTADO);
}
