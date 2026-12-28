// red.h - WiFi (solo encendido mientras descarga), descarga de radar.txt (o faccion.json si no existe) y refresco
#pragma once

bool conectaWifi() {
  if (WiFi.status() == WL_CONNECTED) { iconoWifi(2); return true; }
  iconoWifi(1);
  WiFi.mode(WIFI_STA);
  WiFi.begin(wifiNom, wifiClave);
  for (int i = 0; i < 40 && WiFi.status() != WL_CONNECTED; i++) delay(250);
  bool ok = WiFi.status() == WL_CONNECTED;
  iconoWifi(ok ? 2 : 0);
  if (ok) { delay(300); rssiUlt = WiFi.RSSI(); strncpy(ipUlt, WiFi.localIP().toString().c_str(), sizeof ipUlt - 1); }   // v3.2: IP para ESTADO   // un respiro para que la red (DNS) este lista
  if (ok && !ahora()) {                            // hora de internet: la primera vez que haya WiFi
    configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.google.com");
    for (int i = 0; i < 20 && !ahora(); i++) delay(250);
  }
  return ok;
}

void apagaWifi() { WiFi.disconnect(true); WiFi.mode(WIFI_OFF); iconoWifi(0); }   // ahorra consumo

void hoyUTC(char *d) {
  long a = ahora(); if (!a) { strcpy(d, "0000-00-00"); return; }
  time_t t = a; struct tm g; gmtime_r(&t, &g); strftime(d, 11, "%Y-%m-%d", &g);
}

const char *RUTA_TMP = "/radar.tmp";              // se baja aqui y solo si esta entero sustituye al bueno

// radar.txt -> placa. Devuelve el codigo HTTP (200 = bien)
int bajaTxt() {
  WiFiClientSecure cli; cli.setInsecure();
  HTTPClient http; http.useHTTP10(true); http.setTimeout(20000);
  if (!http.begin(cli, URL)) return -1;
  int cod = http.GET();
  if (cod == 200) {
    fs::File f = LittleFS.open(RUTA_TMP, "w");
    if (!f) cod = -20;
    else { int r = http.writeToStream(&f); f.close(); if (r <= 0) cod = r < 0 ? r : -21; }
  }
  http.end(); cli.stop();
  return cod;
}

// Plan B: radar.txt no existe en GitHub. Se lee faccion.json y se escribe con el mismo formato
bool bajaReserva() {
  WiFiClientSecure cli; cli.setInsecure();
  HTTPClient http; http.useHTTP10(true); http.setTimeout(20000);
  if (!http.begin(cli, URL_RESERVA)) { strcpy(ultimoError, "URL"); return false; }
  int cod = http.GET();
  if (cod != 200) { snprintf(ultimoError, sizeof ultimoError, "HTTP %d", cod); http.end(); return false; }
  char hoy[11]; hoyUTC(hoy);
  WiFiClient &flujo = http.getStream(); flujo.setTimeout(10000);   // 10 s sin datos = corte
  fs::File f = LittleFS.open(RUTA_TMP, "w");
  bool ok = f && convierte(flujo, f, hoy, ultimoError, sizeof ultimoError);
  if (f) f.close(); else strcpy(ultimoError, "memoria de datos");
  http.end(); cli.stop();
  return ok;
}

bool descarga() {
  liberaSprite();                                  // la conexion segura (TLS) necesita esa RAM; el mapa se recrea al repintar
  Serial.printf("RAM libre antes de descargar: %u (bloque mayor %u)\n", ESP.getFreeHeap(), ESP.getMaxAllocHeap());
  if (!fsOk) { strcpy(ultimoError, "memoria de datos"); return false; }
  if (!conectaWifi()) { strcpy(ultimoError, "sin WiFi"); apagaWifi(); return false; }
  miraVersion();                                   // v3.3: antes de la descarga grande (la RAM aun no esta troceada)
  int cod = bajaTxt(); bool ok = cod == 200;
  if (cod == 404) ok = bajaReserva();
  else if (!ok) snprintf(ultimoError, sizeof ultimoError, cod == -20 ? "memoria de datos" : "HTTP %d", cod);
  apagaWifi();                                     // descarga hecha: WiFi apagado hasta la proxima
  if (ok && !enteroTxt(RUTA_TMP)) { strcpy(ultimoError, "archivo cortado"); ok = false; }
  if (ok) {
    LittleFS.remove(RUTA_TXT); LittleFS.rename(RUTA_TMP, RUTA_TXT);
    ok = cargaTxt(datos); if (!ok) strcpy(ultimoError, "no se pudo leer");
  } else LittleFS.remove(RUTA_TMP);                // siguen los datos de antes
  if (ok) { ultimoError[0] = 0; cacheT = datos.t; desdeCache = false; }
  Serial.printf("Descarga %s: %d sistemas, %d alertas, RAM libre %u (bloque mayor %u)\n", ok ? "OK" : ultimoError, datos.n, datos.alertas, ESP.getFreeHeap(), ESP.getMaxAllocHeap());
  return ok;
}

void actualiza(bool primera) {
  if (modo == MAPA && !primera) titulo("RADAR CDSN", "actualizando...");
  bool ok = descarga();
  for (int r = 1; !ok && r <= 2; r++) {            // si falla, reintenta enseguida (2 veces, cada 3 s)
    if (modo == MAPA && hayDatos) titulo("RADAR CDSN", "reintentando...");
    else if (!hayDatos) { tft.fillRect(0, 140, ANCHO, 40, TFT_BLACK); tft.setTextColor(NAR_MED); tft.setTextDatum(MC_DATUM); tft.drawString("descargando...", ANCHO / 2, 160, 4); }
    delay(3000); ok = descarga();
  }
  if (ok) { descOk++; tUltOk = ahora(); } else descFallos++;
  tDescarga = ok ? millis() : millis() - CADA_MS + REINTENTO_MS;   // si falla, otra vez en 1 min
  if (ok && !hayDatos) { hayDatos = true; vistaPorDefecto(); }
  int recientes = ok ? marcaNuevas() : 0;
  if (ok) ordenaAlertas();
  if (fichaSis >= datos.n && modo == FICHA) modo = MAPA;
  if (recientes && modo != APAGADA) destello();
  if (recientes && carrusel && modo != APAGADA && modo != ESTADO) { tPase = millis(); pasoPase = 0; modo = MAPA; }   // alerta nueva: el pase vuelve al mapa
  if (ok) revisaAtaques();                         // posible ataque nuevo: pantalla de alerta (aunque estuviera en negro)
  if (!hayDatos) {
    tft.fillScreen(TFT_BLACK); titulo("RADAR CDSN");
    tft.setTextColor(ROJO); tft.setTextDatum(MC_DATUM);
    tft.drawString(ultimoError, ANCHO / 2, 150, 4);
    tft.setTextColor(NAR_MED); tft.drawString("reintento en 1 min", ANCHO / 2, 190, 2);
    return;
  }
  if (modo == FICHA) modo = MAPA;                  // la tabla ha cambiado: el pase sigue desde el mapa
  repinta();
  if (!ok && modo == MAPA) titulo("RADAR CDSN", ultimoError);
}
