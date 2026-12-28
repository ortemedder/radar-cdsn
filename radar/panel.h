// panel.h - titulo, icono WiFi, alertas (nuevas y orden) y panel derecho del mapa
#pragma once

// 0 = apagado (gris con raya roja), 1 = conectando (amarillo), 2 = conectado (verde)
void iconoWifi(int e) {
  estadoWifi = e;
  if (modo != MAPA) return;
  tft.fillRect(WIFI_X - 2, WIFI_Y - 2, 26, 22, TFT_BLACK);
  uint16_t c = e == 2 ? VERDE : e == 1 ? AMAR : NAR_OSC;
  for (int i = 0; i < 4; i++) { int h = 5 + i * 4; tft.fillRect(WIFI_X + i * 6, WIFI_Y + 17 - h, 4, h, c); }
  if (e == 0) { tft.drawLine(WIFI_X - 1, WIFI_Y + 17, WIFI_X + 22, WIFI_Y, ROJO); tft.drawLine(WIFI_X, WIFI_Y + 17, WIFI_X + 23, WIFI_Y, ROJO); }
}

bool escuchaParado() { return ahora() && datos.t && ahora() - datos.t > 3600; }

// ---------- senal de RAXXLA: el simbolo verde parpadea las 48 h siguientes a cada transmision de la sonda ----------
bool haySenal() { return ahora() && datos.sondaT && ahora() >= datos.sondaT && ahora() - datos.sondaT < SONDA_S; }

void raxxla(bool on) {                             // 22 x 22 puntos, seis piezas alrededor de un hexagono
  if (modo != MAPA) return;
  static bool pintado = false;
  if (!haySenal()) { if (pintado) tft.fillRect(RAX_X - 11, RAX_Y - 11, 23, 23, TFT_BLACK); pintado = false; return; }
  pintado = true;
  tft.fillRect(RAX_X - 11, RAX_Y - 11, 23, 23, TFT_BLACK);
  uint16_t c = on ? VERDE : mezcla(VERDE, TFT_BLACK, 0.7f);
  static const int8_t A[6][2] = {{-5, -9}, {-1, -9}, {-1, -5}, {-3, -5}, {-4, -4}, {-7, -5}}, B[6][2] = {{-8, -3}, {-5, -2}, {-6, 0}, {-5, 2}, {-8, 3}, {-10, 0}};
  for (int q = 0; q < 6; q++) {                    // 4 piezas de arriba y abajo y 2 de los lados
    const int8_t (*P)[2] = q < 4 ? A : B; int sx = q & 1 ? -1 : 1, sy = q < 4 && (q & 2) ? -1 : 1;
    for (int k = 1; k < 5; k++)
      tft.fillTriangle(RAX_X + sx * P[0][0], RAX_Y + sy * P[0][1], RAX_X + sx * P[k][0], RAX_Y + sy * P[k][1], RAX_X + sx * P[k + 1][0], RAX_Y + sy * P[k + 1][1], c);
  }
  tft.drawCircle(RAX_X, RAX_Y, 3, c); tft.drawPixel(RAX_X, RAX_Y, c);
  if (!on) for (int k = 0; k < 3; k++) { int y = RAX_Y - 10 + (int)(esp_random() % 21); tft.drawFastHLine(RAX_X - 10, y, 21, VERDE); }   // ruido
}

void titulo(const char *izq, const char *extra) {
  bool esMapa = !strcmp(izq, "RADAR CDSN");
  tft.fillRect(0, 0, ANCHO, TIT_H, TFT_BLACK);
  tft.setTextColor(esMapa ? AZUL : NAR); tft.setTextDatum(TL_DATUM);
  tft.drawString(izq, 6, 1, 4);
  char t[48], h[8], hace[24];
  horaLocal(h, sizeof h, ahora());
  haceTexto(hace, sizeof hace, datos.t);
  bool viejo = !extra && escuchaParado();          // v3.3: el escucha no actualiza desde hace mas de 1 h
  if (extra) snprintf(t, sizeof t, "%s", extra);
  else if (viejo) snprintf(t, sizeof t, "ESCUCHA PARADO  %s", hace);
  else snprintf(t, sizeof t, "%s  act. %s", h, hace);
  tft.setTextColor(viejo ? ROJO : ROSA); tft.setTextDatum(TR_DATUM);
  tft.drawString(t, ANCHO - 4, 6, 2);
  tft.drawFastHLine(0, TIT_H, ANCHO, NAR_OSC);
  if (esMapa) { iconoWifi(estadoWifi); raxxla(true); }
  if (esMapa && hayNueva()) { tft.setTextColor(VERDE); tft.setTextDatum(TL_DATUM); tft.drawString(verGit, WIFI_X + 58, 6, 2); }   // version nueva: ver ESTADO
}

// ---------- alertas nuevas ----------
// Tras cada descarga: marca las alertas que no estaban antes. Devuelve cuantas nuevas hay.
int marcaNuevas() {
  int recientes = 0;
  uint32_t quedan[MAX_SIS]; int nq = 0;
  for (int i = 0; i < datos.n; i++) {
    Sis &s = datos.s[i];
    if (!s.nivel) continue;
    uint32_t h = hashNombre(s.nom);
    bool nueva = nAntes >= 0 && !estaEn(h, alertasAntes, nAntes);   // la primera descarga no avisa
    if (nueva) recientes++;
    if (nueva || estaEn(h, nuevas, nNuevas)) { s.nueva = true; quedan[nq++] = h; }
  }
  memcpy(nuevas, quedan, nq * sizeof(uint32_t)); nNuevas = nq;    // las que dejaron de ser alerta se olvidan
  nAntes = 0;
  for (int i = 0; i < datos.n; i++) if (datos.s[i].nivel) alertasAntes[nAntes++] = hashNombre(datos.s[i].nom);
  return recientes;
}

void ordenaAlertas() {            // nuevas primero y luego por gravedad (el orden viene en radar.txt)
  int k = 0;
  for (int i = 0; i < datos.n; i++) {
    if (!datos.s[i].nivel) continue;
    int j = k++;
    auto antes = [&](const Sis &a, const Sis &b) { return a.nueva != b.nueva ? a.nueva : a.puesto < b.puesto; };
    for (; j > 0 && antes(datos.s[i], datos.s[orden[j - 1]]); j--) orden[j] = orden[j - 1];
    orden[j] = i;
  }
  for (; k < MAX_SIS; k++) orden[k] = -1;
  if (pagAlerta * AL_N >= datos.alertas) pagAlerta = 0;
}

void vista(int i) {               // al abrir su ficha deja de ser "nueva"
  if (!datos.s[i].nueva) return;
  datos.s[i].nueva = false;
  uint32_t h = hashNombre(datos.s[i].nom);
  for (int k = 0; k < nNuevas; k++) if (nuevas[k] == h) { nuevas[k] = nuevas[--nNuevas]; break; }
  ordenaAlertas();
}

void destello() { for (int i = 0; i < 3; i++) { tft.invertDisplay(true); delay(150); tft.invertDisplay(false); delay(150); } }

// ---------- panel derecho ----------
// proximo tick: el del sistema mas cercano si es fiable; si no, el de la galaxia (pm = 0 si no se sabe)
void calculaTick(long &pm, int &mejor, bool &global) {
  const int FIABLE = 180;        // +- minutos maximos para fiarse de la prevision de un sistema
  mejor = -1; pm = 0; global = false;
  for (int i = 0; i < datos.n; i++) {
    const Sis &s = datos.s[i];
    if (s.tickDisp < 0 || s.tickDisp > FIABLE) continue;
    long p = proxTick(s);
    if (p && (!pm || p < pm)) { pm = p; mejor = i; }
  }
  if (mejor < 0 && (datos.tickProx || datos.tickGlobal) && ahora()) {   // respaldo: el de la galaxia
    pm = datos.tickProx ? datos.tickProx : datos.tickGlobal + 86400;
    while (pm < ahora() - 1800) pm += 86400;
    global = true;
  }
}

// Lineas de arriba: nombre a la izquierda y valor a la derecha
void filaPanel(int y, const char *a, const char *b, uint16_t c) {
  tft.fillRect(PX, y, ANCHO - PX, 15, TFT_BLACK);
  tft.setTextDatum(TL_DATUM); tft.setTextColor(VERDE); tft.drawString(a, PX + 2, y, 2);
  tft.setTextDatum(TR_DATUM); tft.setTextColor(c); tft.drawString(b, ANCHO - 4, y, 2);
}

// Cuenta atras: la barra se llena de tick a tick (24 h) y se pone roja en la ultima hora
void barraTick(int x, int y, int w, int h, long pm, int fuente) {
  tft.fillRect(x, y, w, h, TFT_BLACK); tft.drawRect(x, y, w, h, NAR_OSC);
  if (!pm) return;
  long falta = pm - ahora(); char t[24], d[16];
  uint16_t c = falta < 3600 ? ROJO : falta < 3 * 3600 ? AMAR : NAR_MED;
  tft.fillRect(x + 1, y + 1, (long)(w - 2) * constrain(86400 - falta, 0, 86400) / 86400, h - 2, falta < 3600 ? ROJO : mezcla(c, TFT_BLACK, 0.35f));
  if (falta > 0) { duracion(d, sizeof d, falta); snprintf(t, sizeof t, "en %s", d); } else strcpy(t, "ya deberia");
  tft.setTextColor(BLANCO); tft.setTextDatum(MC_DATUM); tft.drawString(t, x + w / 2, y + h / 2 + 1, fuente);
}

void panelTick() {
  long pm; int mejor; bool global; char t[24], h[8];
  calculaTick(pm, mejor, global);
  if (pm) { horaLocal(h, sizeof h, pm); snprintf(t, sizeof t, "~%s", h); } else strcpy(t, "aprendiendo...");
  filaPanel(FILA_Y + 2 * FILA_PASO, "PROX. TICK", t, pm ? ROSA : NAR_MED);
  barraTick(PX, BARRA_Y, PW, BARRA_H, pm, 1);
}

// banda de titulo de la caja k del panel (deja sitio a la etiqueta NUEVA)
void bandaPanel(int k, const Sis &s, bool on) {
  int y = AL_Y + k * AL_PASO;
  bandaAviso(PX + 2, y + 2, s.nueva ? ANCHO - 60 - (PX + 2) : PW - 4, 17, s, 2, on);
}

// Parpadeo (cajas del panel, ficha y senal de RAXXLA): cada medio segundo se repinta solo lo que cambia
void tickParpadeo() {
  static bool antes = true;
  bool on = parpOn(); if (on == antes) return;
  antes = on;
  if (modo == MAPA) {
    if (haySenal()) raxxla(on);
    for (int k = 0; k < AL_N; k++) {
      int i = orden[pagAlerta * AL_N + k]; if (i < 0) break;
      const Sis &s = datos.s[i];
      if (!s.parpadea) continue;
      tft.drawRoundRect(PX, AL_Y + k * AL_PASO, PW, AL_H, 5, colorTono(s.tono, on));
      bandaPanel(k, s, on);
    }
  } else if (modo == FICHA && fichaSis >= 0 && fichaSis < datos.n) {
    const Sis &s = datos.s[fichaSis];
    if (s.nivel && s.parpadea) bandaFicha(s, on);
  }
}

void panelAlertas() {
  tft.fillRect(PX, AL_TIT_Y, ANCHO - PX, VIS_TIT_Y - 1 - AL_TIT_Y, TFT_BLACK);
  char t[64], d[16] = "";
  int pags = (datos.alertas + AL_N - 1) / AL_N;
  if (pags > 1) snprintf(d, sizeof d, "%d/%d", pagAlerta + 1, pags);
  snprintf(t, sizeof t, "ALERTAS (%d)", datos.alertas); filaPanel(AL_TIT_Y, t, d, NAR_MED);
  for (int k = 0; k < AL_N; k++) {
    int i = orden[pagAlerta * AL_N + k]; if (i < 0) break;
    const Sis &s = datos.s[i]; int y = AL_Y + k * AL_PASO;
    uint16_t cc = colorTono(s.tono);
    tft.drawRoundRect(PX, y, PW, AL_H, 5, cc);
    bandaPanel(k, s, true);
    if (s.nueva) {                                 // etiqueta NUEVA
      tft.fillRoundRect(ANCHO - 56, y + 3, 50, 14, 3, cc);
      tft.setTextColor(TFT_BLACK); tft.setTextDatum(MC_DATUM); tft.drawString("NUEVA", ANCHO - 31, y + 10, 1);
    }
    int ancho = PW - 10;
    if (datoViejo(s)) {                            // cuantos dias tiene el dato
      snprintf(d, sizeof d, "%ldd", (ahora() - s.t) / 86400); ancho -= tft.textWidth(d, 2) + 6;
      tft.setTextColor(NAR_MED); tft.setTextDatum(TR_DATUM); tft.drawString(d, ANCHO - 8, y + 18, 2);
    }
    tft.setTextDatum(TL_DATUM); tft.setTextColor(BLANCO); cortaNombre(t, s.nom, ancho, 2); tft.drawString(t, PX + 6, y + 18, 2);
  }
}

void panelVisitar() {                              // sistemas con el dato mas viejo, en el orden de la web
  tft.fillRect(PX, VIS_TIT_Y - 1, ANCHO - PX, MY + MH - VIS_TIT_Y + 1, TFT_BLACK);
  tft.drawFastHLine(PX, VIS_TIT_Y - 2, PW, NAR_OSC);
  char t[64], d[16] = "";
  int pags = (datos.nVisitar + VIS_N - 1) / VIS_N;
  if (pagVisitar >= pags) pagVisitar = 0;
  if (pags > 1) snprintf(d, sizeof d, "%d/%d", pagVisitar + 1, pags);
  snprintf(t, sizeof t, "POR VISITAR (%d)", datos.nVisitar); filaPanel(VIS_TIT_Y, t, d, NAR_MED);
  if (!datos.nVisitar) { tft.setTextDatum(TL_DATUM); tft.setTextColor(NAR_MED); tft.drawString(datos.version ? "todo al dia" : "sin lista (reserva)", PX + 2, VIS_Y, 2); }
  for (int k = 0; k < VIS_N && pagVisitar * VIS_N + k < datos.nVisitar; k++) {
    const Visita &v = datos.vis[pagVisitar * VIS_N + k]; int y = VIS_Y + k * VIS_PASO;
    snprintf(d, sizeof d, "%dd", v.dias);
    tft.setTextDatum(TR_DATUM); tft.setTextColor(v.dias >= 30 ? ROJO : v.dias >= 7 ? NAR_AV : AMAR); tft.drawString(d, ANCHO - 4, y, 2);
    tft.setTextDatum(TL_DATUM); tft.setTextColor(v.bastion ? AMAR : BLANCO);
    cortaNombre(t, v.nom, PW - tft.textWidth(d, 2) - 8, 2); tft.drawString(t, PX + 2, y, 2);
  }
}

// Titular del ultimo SITREP: si no cabe en una linea, sale por trozos sin partir palabras
void pintaTitular() {
  tft.fillRect(0, TIT_ABAJO_Y, ANCHO, ALTO - TIT_ABAJO_Y, TFT_BLACK);
  char u[96], ed[24];
  tft.setTextDatum(TL_DATUM);
  if (!datos.titular[0]) { tft.setTextColor(NAR_OSC); tft.drawString("BOOT:  1 pulsacion = pagina    2 = zoom    2 segundos = estado", 6, TIT_ABAJO_Y, 2); return; }
  snprintf(ed, sizeof ed, "SITREP %s", datos.titularEd);
  tft.setTextColor(AZUL); tft.drawString(ed, 4, TIT_ABAJO_Y, 2);
  int x = 4 + tft.textWidth(ed, 2) + 8, ancho = ANCHO - 4 - x;
  const char *t = datos.titular;
  for (int trozo = 0; ; trozo++) {                 // salta hasta el trozo que toca
    int n = 0, corte = 0;
    while (t[n] && n < 95) {
      memcpy(u, t, n + 1); u[n + 1] = 0;
      if (tft.textWidth(u, 2) > ancho) break;
      n++; if (t[n] == ' ' || !t[n]) corte = n;
    }
    if (!corte) corte = n;
    if (trozo == trozoTit) { memcpy(u, t, corte); u[corte] = 0; break; }
    t += corte; while (*t == ' ') t++;
    if (!*t) { trozoTit = 0; pintaTitular(); return; }   // se acabo: vuelta a empezar
  }
  tft.setTextColor(BLANCO); tft.drawString(u, x, TIT_ABAJO_Y, 2);
}

void panel() {
  tft.fillRect(PX, TIT_H + 1, ANCHO - PX, MY + MH - TIT_H - 1, TFT_BLACK);
  char t[32];
  snprintf(t, sizeof t, "%d de %d", datos.controlados + datos.ctrlFuera, datos.n + datos.sinSitio);
  filaPanel(FILA_Y, "CONTROLADOS", t, BLANCO);
  snprintf(t, sizeof t, "%d", datos.trafHoy); filaPanel(FILA_Y + FILA_PASO, "TRAFICO HOY", t, AZUL);
  panelTick(); panelAlertas(); panelVisitar();
}

void tickPanel(uint32_t m) {                       // alertas, por visitar y titular pasan solos
  static uint32_t tP = 0, tT = 0;
  if (m - tP > PASA_MS) {
    tP = m;
    int pags = (datos.alertas + AL_N - 1) / AL_N;
    if (pags > 1) { pagAlerta = (pagAlerta + 1) % pags; panelAlertas(); }
    if (datos.nVisitar > VIS_N) { pagVisitar++; panelVisitar(); }
  }
  if (m - tT > TITULAR_MS) { tT = m; trozoTit++; if (datos.titular[0]) pintaTitular(); }
}

void pantallaMapa() {
  modo = MAPA;
  tft.fillScreen(TFT_BLACK);
  titulo("RADAR CDSN");
  calculaPantalla();
  dibujaMapaEntero();
  panel();
  pintaTitular();
}
