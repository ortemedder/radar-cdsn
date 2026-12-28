// visitas.h - pagina VISITAS (pilotos por sistema y posibles ataques), pagina RESUMEN y pase automatico
#pragma once

// ---------- VISITAS ----------
// Orden: posible ataque, actividad inusual y despues por pilotos de hoy (y de ayer).
// Solo salen los sistemas con alguna visita en los ultimos DIAS_LISTA dias, y siempre los que tienen pico.
static int rangoPico(uint8_t a) { return a == 2 ? 3 : a == 1 ? 2 : a == 3 ? 1 : 0; }   // ataque, inusual, a favor
static bool antesVis(const Sis &a, const Sis &b) {
  if (a.ataque != b.ataque) return rangoPico(a.ataque) > rangoPico(b.ataque);
  if (a.traf[0] != b.traf[0]) return a.traf[0] > b.traf[0];
  return a.traf[1] > b.traf[1];
}

void pantallaVisitas() {
  modo = VISITAS; tPagina = millis();
  nVis = 0;
  for (int i = 0; i < datos.n; i++) {
    const Sis &s = datos.s[i]; bool alguna = s.ataque > 0;
    for (int k = 0; k < DIAS_LISTA && !alguna; k++) alguna = s.traf[k] > 0;
    if (alguna) ordenVis[nVis++] = i;
  }
  for (int a = 1; a < nVis; a++)
    for (int b = a; b > 0 && antesVis(datos.s[ordenVis[b]], datos.s[ordenVis[b - 1]]); b--) {
      int t = ordenVis[b]; ordenVis[b] = ordenVis[b - 1]; ordenVis[b - 1] = t; }
  int pags = max(1, (nVis + VFILAS - 1) / VFILAS);
  if (pagVis >= pags) pagVis = 0;

  tft.fillScreen(TFT_BLACK);
  char t[64], u[64];
  snprintf(t, sizeof t, "pilotos por sistema   %d/%d", pagVis + 1, pags); titulo("VISITAS", t);
  // resumen de arriba
  tft.setTextDatum(TL_DATUM);
  if (!datos.ataques && !datos.inusuales && !datos.favor) { tft.setTextColor(VERDE); tft.drawString("Sin picos de visitas", 6, 32, 2); }
  else {
    int x = 6;
    if (datos.ataques) { snprintf(t, sizeof t, "POSIBLE ATAQUE: %d", datos.ataques); tft.setTextColor(ROJO); tft.drawString(t, x, 32, 2); x += tft.textWidth(t, 2) + 16; }
    if (datos.inusuales) { snprintf(t, sizeof t, "INUSUAL: %d", datos.inusuales); tft.setTextColor(NAR_AV); tft.drawString(t, x, 32, 2); x += tft.textWidth(t, 2) + 16; }
    if (datos.favor) { snprintf(t, sizeof t, "A FAVOR: %d", datos.favor); tft.setTextColor(VERDE); tft.drawString(t, x, 32, 2); }
  }
  snprintf(t, sizeof t, "%d hoy", datos.trafHoy);
  tft.setTextDatum(TR_DATUM); tft.setTextColor(AZUL); tft.drawString(t, 476, 32, 2);
  // cabecera de la tabla
  tft.setTextColor(NAR_OSC); tft.setTextDatum(TL_DATUM);
  tft.drawString("SISTEMA", 6, 54, 1); tft.drawString("AVISO", 214, 54, 1);
  tft.setTextDatum(TR_DATUM);
  tft.drawString("HOY", 350, 54, 1); tft.drawString("AYER", 405, 54, 1); tft.drawString("MEDIA 7D", 476, 54, 1);
  if (!nVis) { tft.setTextDatum(MC_DATUM); tft.setTextColor(NAR_MED); tft.drawString("sin visitas en los ultimos dias", ANCHO / 2, 150, 2); }
  for (int k = 0; k < VFILAS; k++) {
    int j = pagVis * VFILAS + k; if (j >= nVis) break;
    const Sis &s = datos.s[ordenVis[j]]; int y = VLIS_Y + k * LISTA_PASO;
    uint16_t c = s.ataque == 2 ? ROJO : s.ataque == 1 ? NAR_AV : s.ataque == 3 ? VERDE : s.ctrl ? BLANCO : NAR_MED;
    tft.setTextDatum(TL_DATUM); tft.setTextColor(c); corta(u, s.nom, 200, 2); tft.drawString(u, 6, y, 2);
    if (s.ataque) tft.drawString(s.ataque == 2 ? "ATAQUE?" : s.ataque == 1 ? "INUSUAL" : !strcmp(s.alerta, "ACTIVIDAD NUESTRA") ? "NUESTRA" : "A FAVOR", 214, y + 4, 1);
    tft.setTextDatum(TR_DATUM);
    snprintf(t, sizeof t, "%d", s.traf[0]);
    tft.setTextColor(s.ataque && !s.picoAyer ? c : AZUL); tft.drawString(t, 350, y, 2);
    snprintf(t, sizeof t, "%d", s.traf[1]);
    tft.setTextColor(s.ataque && s.picoAyer ? c : NAR_MED); tft.drawString(t, 405, y, 2);
    coma(t, sizeof t, s.media7);
    tft.setTextColor(NAR_MED); tft.drawString(t, 476, y, 2);
    tft.drawFastHLine(4, y + 17, 472, LINEA);
  }
}

// ---------- RESUMEN ----------
// Hora grande, proximo tick, cifras y sistemas en peligro. Se mueve unos pixeles cada vez que se abre.
void cajaResumen(int x, int y, const char *tit, const char *val, uint16_t c) {
  tft.drawRoundRect(x, y, 148, 58, 6, NAR_OSC);
  tft.setTextDatum(TC_DATUM); tft.setTextColor(VERDE); tft.drawString(tit, x + 74, y + 4, 2);
  tft.setTextColor(c); tft.drawString(val, x + 74, y + 24, 4);
}

void pantallaResumen(bool mover) {
  static int ox = 0, oy = 0;
  if (mover) { ox = (int)(esp_random() % 25) - 12; oy = (int)(esp_random() % 13) - 6; }
  modo = RESUMEN; tPagina = millis();
  tft.fillScreen(TFT_BLACK);
  titulo("RESUMEN");
  char t[96], u[64], h[8];
  // hora grande
  horaLocal(h, sizeof h, ahora());
  tft.setTextDatum(MC_DATUM); tft.setTextColor(NAR); tft.setTextSize(2);
  tft.drawString(h, ANCHO / 2 + ox, 88 + oy, 7); tft.setTextSize(1);
  // proximo tick
  long pm; int mejor; bool global;
  calculaTick(pm, mejor, global);
  if (pm) {
    horaLocal(h, sizeof h, pm);
    snprintf(t, sizeof t, "PROX. TICK ~%s", h);
    tft.setTextColor(ROSA); tft.drawString(t, ANCHO / 2 + ox, 148 + oy, 4);
    barraTick(90 + ox, 164 + oy, 300, 20, pm, 2); tft.setTextDatum(MC_DATUM);
  } else { tft.setTextColor(NAR_MED); tft.drawString("PROX. TICK: aprendiendo...", ANCHO / 2 + ox, 152 + oy, 4); }
  // cifras
  int graves = 0; for (int i = 0; i < datos.n; i++) graves += datos.s[i].tono == TN_GRAVE;
  snprintf(t, sizeof t, "%d de %d", datos.controlados + datos.ctrlFuera, datos.n + datos.sinSitio);   // v2.9: totales reales
  cajaResumen(14 + ox, 196 + oy, "CONTROLADOS", t, BLANCO);
  snprintf(t, sizeof t, "%d", datos.alertas);
  cajaResumen(166 + ox, 196 + oy, graves ? "ALERTAS (graves)" : "ALERTAS", t, graves ? ROJO : datos.alertas ? AMAR : VERDE);
  snprintf(t, sizeof t, "%d", datos.trafHoy);
  cajaResumen(318 + ox, 196 + oy, "PILOTOS HOY", t, AZUL);
  // en peligro por visitas
  t[0] = 0;
  for (int nv = 2; nv >= 1; nv--) for (int i = 0; i < datos.n; i++) if (datos.s[i].ataque == nv) {
    if (t[0]) strncat(t, ", ", sizeof t - strlen(t) - 1);
    strncat(t, datos.s[i].nom, sizeof t - strlen(t) - 1);
  }
  tft.setTextDatum(MC_DATUM);
  if (t[0]) {
    snprintf(u, sizeof u, "%s:", datos.ataques ? "POSIBLE ATAQUE" : "ACTIVIDAD INUSUAL");
    tft.setTextColor(datos.ataques ? ROJO : NAR_AV); tft.drawString(u, ANCHO / 2 + ox, 270 + oy, 2);
    corta(u, t, 460, 2); tft.setTextColor(BLANCO); tft.drawString(u, ANCHO / 2 + ox, 288 + oy, 2);
  } else { tft.setTextColor(VERDE); tft.drawString("Sin picos de visitas", ANCHO / 2 + ox, 278 + oy, 2); }
  if (datos.sinSitio) {                            // la faccion ya no cabe en la tabla
    snprintf(t, sizeof t, "En el radar %d de %d sistemas (los mas importantes)", datos.n, datos.n + datos.sinSitio);
    tft.setTextColor(NAR_MED); tft.drawString(t, ANCHO / 2, 310, 1);
  }
}

// ---------- CAMBIOS: lo que ha cambiado desde el ultimo tick ----------
const int CAM_Y = 52, CAM_PASO = 18, CAM_FILAS = 14;

void pantallaCambios() {
  modo = CAMBIOS; tPagina = millis();
  int filas = CAM_FILAS - (datos.nNue ? datos.nNue + 1 : 0), pags = max(1, (datos.nCam + filas - 1) / filas);
  if (pagCam >= pags) pagCam = 0;
  tft.fillScreen(TFT_BLACK);
  char t[64], u[64], h[8]; int suben = 0;
  for (int i = 0; i < datos.nCam; i++) suben += datos.cam[i].dif > 0;
  horaLocal(h, sizeof h, datos.tickGlobal);
  snprintf(t, sizeof t, "desde el tick de las %s", h); if (pags > 1) snprintf(t + strlen(t), sizeof t - strlen(t), "   %d/%d", pagCam + 1, pags);
  titulo("CAMBIOS", t);
  tft.setTextDatum(TL_DATUM);
  if (!datos.nCam && !datos.nNue) { tft.setTextDatum(MC_DATUM); tft.setTextColor(NAR_MED); tft.drawString("Aun no hay cambios desde el tick", ANCHO / 2, 160, 4); return; }
  snprintf(t, sizeof t, "SUBEN: %d", suben); tft.setTextColor(VERDE); tft.drawString(t, 6, 32, 2);
  snprintf(t, sizeof t, "BAJAN: %d", datos.nCam - suben); tft.setTextColor(ROJO); tft.drawString(t, 110, 32, 2);
  if (datos.nNue) { snprintf(t, sizeof t, "CONFLICTOS NUEVOS: %d", datos.nNue); tft.setTextColor(MORADO); tft.drawString(t, 214, 32, 2); }
  int y = CAM_Y;
  for (int i = 0; i < datos.nNue; i++, y += CAM_PASO) {
    espadas(6, y + 1, MORADO);
    tft.setTextColor(BLANCO); corta(u, datos.nue[i].nom, 180, 2); tft.drawString(u, 26, y, 2);
    tft.setTextColor(MORADO); corta(u, datos.nue[i].txt, 262, 2); tft.drawString(u, 214, y, 2);
  }
  if (datos.nNue) y += CAM_PASO / 2;
  for (int k = 0; k < filas && pagCam * filas + k < datos.nCam; k++, y += CAM_PASO) {
    const Cambio &c = datos.cam[pagCam * filas + k]; uint16_t col = c.dif > 0 ? VERDE : ROJO;
    if (c.dif > 0) tft.fillTriangle(6, y + 12, 16, y + 12, 11, y + 4, col); else tft.fillTriangle(6, y + 4, 16, y + 4, 11, y + 12, col);
    tft.setTextDatum(TL_DATUM); tft.setTextColor(BLANCO); corta(u, c.nom, 180, 2); tft.drawString(u, 26, y, 2);
    int w = constrain((int)(fabsf(c.dif) * 12), 2, 120); tft.fillRect(214, y + 3, w, 10, col);   // 10 puntos = barra entera
    tft.setTextDatum(TR_DATUM); coma(t, sizeof t, c.dif, "%+.1f"); tft.setTextColor(col); tft.drawString(t, 390, y, 2);
    coma(t, sizeof t, c.inf); strcat(t, " %"); tft.setTextColor(NAR_MED); tft.drawString(t, 476, y, 2);
  }
}

// ---------- ALERTA: pantalla completa de POSIBLE ATAQUE, DIA DECISIVO o SISTEMA EN DERROTA ----------
void marcoAlerta(bool fuerte) {                    // marco rojo que late
  uint16_t c = fuerte ? ROJO : tft.color565(110, 20, 15);
  for (int k = 0; k < 4; k++) tft.drawRect(k, k, ANCHO - 2 * k, ALTO - 2 * k, c);
}

int buscaHash(uint32_t h) { for (int i = 0; i < datos.n; i++) if (hashNombre(datos.s[i].nom) == h) return i; return -1; }
int sigAtaque(uint32_t h) {                        // siguiente alarma despues de h (da la vuelta); -1 si no hay
  int i0 = buscaHash(h);
  for (int k = 1; k <= datos.n; k++) { int i = (i0 + k + datos.n) % datos.n; if (datos.s[i].alarma) return i; }
  return -1;
}

void pantallaAlerta() {
  int i = buscaHash(alertaHash);
  if (i < 0 || !datos.s[i].alarma) i = sigAtaque(alertaHash);      // ya no esta: el siguiente que haya
  if (i < 0) { alertaFija = false; pantallaMapa(); return; }        // no queda ninguno
  alertaHash = hashNombre(datos.s[i].nom);
  modo = ALERTA; tPagina = millis();
  const Sis &s = datos.s[i]; leeDetalle(s, det);
  char t[96], u[64], h[16], d[16];
  tft.fillScreen(TFT_BLACK);
  marcoAlerta(true);
  tft.fillRect(10, 10, ANCHO - 20, 36, tft.color565(150, 25, 20));
  tft.setTextDatum(MC_DATUM); tft.setTextColor(BLANCO); tft.drawString(s.alerta, ANCHO / 2, 29, 4);
  if (s.icono) { int w = tft.textWidth(s.alerta, 4); (s.icono == IC_SOBRE ? sobre : espadas)(ANCHO / 2 - w / 2 - 24, 21, BLANCO); }
  // sistema
  char n[40]; copia(n, s.nom, sizeof n);
  for (char *p = n; *p; p++) *p = toupper(*p);
  corta(u, n, 456, 4); tft.drawString(u, ANCHO / 2, 70, 4);
  if (s.ctrl && det.nf > 1) { coma(h, sizeof h, s.margen, "%+.1f"); snprintf(t, sizeof t, "controlado - ventaja %s sobre %s", h, det.f[1].n); }
  else if (s.ctrl) snprintf(t, sizeof t, "controlado");
  else snprintf(t, sizeof t, "no controlado - manda %s", det.nf ? det.f[0].n : "?");
  tft.setTextColor(s.ctrl ? VERDE : NAR_MED); corta(u, t, 456, 2); tft.drawString(u, ANCHO / 2, 94, 2);
  // explicacion (la de la web) y datos
  tft.setTextDatum(TL_DATUM); tft.setTextColor(BLANCO);
  int y = 114 + 18 * parrafo(det.aviso, 24, 114, 432, 2, 3, 18) + 4;
  if (s.confActivo) {                              // marcador y que hay en juego
    int x = 24;
    for (int k = 0; k < s.ganados; k++, x += 15) tft.fillRect(x, y + 2, 12, 12, VERDE);
    for (int k = 0; k < s.perdidos; k++, x += 15) tft.fillRect(x, y + 2, 12, 12, ROJO);
    if (x > 24) y += 20;
    if (det.enJuego[0]) { snprintf(t, sizeof t, "EN JUEGO: %s", det.enJuego); tft.setTextColor(NAR); tft.drawString(t, 24, y, 2); y += 20; }
  }
  coma(h, sizeof h, s.inf); snprintf(t, sizeof t, "INFLUENCIA  %s %%", h);
  if (!isnan(s.prev)) { coma(d, sizeof d, s.inf - s.prev, "%+.1f"); snprintf(t + strlen(t), sizeof t - strlen(t), "  (%s desde ayer)", d); }
  tft.setTextColor(!isnan(s.prev) && s.inf < s.prev ? ROJO : NAR); tft.drawString(t, 24, y, 2); y += 20;
  snprintf(t, sizeof t, "PILOTOS  hoy %d, ayer %d", s.traf[0], s.traf[1]); tft.setTextColor(AZUL); tft.drawString(t, 24, y, 2); y += 20;
  long p = proxTick(s); bool global = false;
  if (!p) { int mejor; calculaTick(p, mejor, global); global = true; }
  if (p) {
    horaLocal(h, sizeof h, p); duracion(d, sizeof d, max(0L, p - ahora()));
    snprintf(t, sizeof t, "PROX. TICK  ~%s  en %s%s", h, d, global ? " (galaxia)" : "");
  } else snprintf(t, sizeof t, "PROX. TICK  aprendiendo...");
  tft.setTextColor(ROSA); tft.drawString(t, 24, y, 2);
  // abajo: de cuando es el dato y como quitarla
  haceTexto(h, sizeof h, s.t);
  int cual = 0; for (int j = 0; j <= i; j++) cual += datos.s[j].alarma;
  snprintf(t, sizeof t, "dato %s  -  alarma %d de %d", h, cual, datos.alarmas);
  tft.setTextColor(NAR_MED); tft.drawString(t, 24, 286, 2);
  if (alertaFija) { tft.setTextDatum(TR_DATUM); tft.setTextColor(BLANCO); tft.drawString("BOOT = VISTO", ANCHO - 24, 286, 2); }
}

void tickAlerta(uint32_t m) {                      // latido del marco
  static uint32_t t = 0; static bool fuerte = true;
  if (m - t < 500) return;
  t = m; fuerte = !fuerte; marcoAlerta(fuerte);
}

// ---------- modo noche ----------
bool deNoche() {                                   // sin hora puesta, nunca es de noche
  int ini = datos.nocheIni == -2 ? NOCHE_INI : datos.nocheIni, fin = datos.nocheIni == -2 ? NOCHE_FIN : datos.nocheFin;
  time_t a = ahora(); if (!a || ini < 0 || fin < 0 || ini == fin) return false;
  struct tm l; localtime_r(&a, &l); int m = l.tm_hour * 60 + l.tm_min;
  return ini < fin ? m >= ini && m < fin : m >= ini || m < fin;
}
bool conLuz() { return luzHasta && (int32_t)(luzHasta - millis()) > 0; }   // BOOT o una alarma la han encendido un rato
void enciende(uint32_t ms) { luzHasta = millis() + ms; if (!luzHasta) luzHasta = 1; }
void apagar() { modo = APAGADA; alertaFija = false; tft.fillScreen(TFT_BLACK); }
void tickNoche() {
  bool negro = hayDatos && deNoche() && !conLuz();
  if (negro && modo != APAGADA && modo != ESTADO) apagar();
  else if (!negro && modo == APAGADA) { carrusel = true; pasoPase = 0; tPase = millis(); pantallaMapa(); }
}

// Tras cada descarga: si hay una alarma que no estaba antes (o ha cambiado, p. ej. de DERROTA a DIA DECISIVO), sale la
// pantalla de alerta. De noche solo la encienden las graves de verdad: un DIA DECISIVO puede esperar a la manana.
void revisaAtaques() {   // la primera vez (datos guardados o primera descarga) solo se apuntan: el radar arranca en el mapa
  static bool listos = false; bool primera = !listos; listos = true;
  static uint32_t ahoraH[MAX_SIS]; int na = 0, nuevo = -1; bool noche = deNoche() && !conLuz();
  for (int i = 0; i < datos.n; i++) if (datos.s[i].alarma) {
    uint32_t h = hashNombre(datos.s[i].nom) ^ (hashNombre(datos.s[i].alerta) * 31u); ahoraH[na++] = h;
    if (noche && !strcmp(datos.s[i].alerta, "DIA DECISIVO")) continue;
    if (nuevo < 0 && !estaEn(h, ataqAntes, nAtaqAntes)) nuevo = i;
  }
  memcpy(ataqAntes, ahoraH, na * sizeof(uint32_t)); nAtaqAntes = na;
  if (nuevo < 0 || primera || modo == ESTADO) return;
  if (noche) enciende(LUZ_ALARMA_MS);
  if (modo == APAGADA) destello();
  alertaHash = hashNombre(datos.s[nuevo].nom); alertaFija = true; tAlerta = millis();
  modo = ALERTA;                                   // la pinta actualiza()
}

// ---------- pase automatico: mapa, alarmas, fichas, cambios, visitas, conflictos, resumen y controlados ----------
void repinta() {
  if (modo == MAPA) pantallaMapa(); else if (modo == FICHA) pantallaFicha(fichaSis); else if (modo == LISTA) pantallaLista();
  else if (modo == VISITAS) pantallaVisitas(); else if (modo == RESUMEN) pantallaResumen(false); else if (modo == CONFLICTOS) pantallaConflictos();
  else if (modo == CAMBIOS) pantallaCambios(); else if (modo == ALERTA) pantallaAlerta(); else if (modo == ESTADO) pantallaEstado();
}
void pasaPagina() {                                // siguiente pagina de una lista larga (al pasar de la ultima, la primera)
  if (modo == LISTA) pagLista++; else if (modo == VISITAS) pagVis++; else if (modo == CONFLICTOS) pagConf++; else if (modo == CAMBIOS) pagCam++; else return;
  repinta();
}

int turnoFicha = 0;                                // por que alerta van las fichas
const Modo PASE[] = {MAPA, ALERTA, FICHA, CAMBIOS, MAPA, VISITAS, CONFLICTOS, RESUMEN, LISTA};
const int N_PASE = sizeof(PASE) / sizeof(PASE[0]);

bool ponPase(Modo q) {                             // false si esa pantalla no tiene nada que enseñar
  if (q == ALERTA) { int i = sigAtaque(alertaHash); if (i < 0) return false; alertaHash = hashNombre(datos.s[i].nom); pantallaAlerta(); return true; }
  if (q == FICHA) {
    if (!datos.alertas) return false;
    if (turnoFicha >= datos.alertas) turnoFicha = 0;
    int i = datos.s[orden[0]].nueva ? orden[0] : orden[turnoFicha++];   // las NUEVAS, primero
    if (i < 0) return false;
    pantallaFicha(i); return true;
  }
  if (q == CAMBIOS && !datos.nCam && !datos.nNue) return false;
  if (q == CONFLICTOS) { buscaConflictos(); if (!nConf) return false; }
  modo = q;
  if (q == RESUMEN) pantallaResumen(true); else if (q == MAPA) pantallaMapa(); else pasaPagina();   // cada vuelta, la pagina siguiente
  return true;
}

void tickPase() {
  if (!carrusel || alertaFija || modo == APAGADA || modo == ESTADO) return;
  static int fichas = 0; static bool girada = false;
  uint32_t dura = 1000UL * (modo == MAPA ? PASE_MAPA_S : modo == ALERTA ? PASE_ALERTA_S : modo == FICHA ? PASE_FICHA_S : PASE_PAGINA_S);
  if (modo == FICHA && !girada && pasado(tPase) > dura / 2 && fichaSis < datos.n) { girada = true; cambiaFicha(datos.s[fichaSis]); }
  if (pasado(tPase) < dura) return;
  if (modo == FICHA && fichaSis >= 0 && fichaSis < datos.n) vista(fichaSis);   // enseñada: deja de ser NUEVA
  tPase = millis(); girada = false;
  if (modo == FICHA && ++fichas < min(PASE_FICHAS, datos.alertas)) { ponPase(FICHA); return; }
  fichas = 0;
  for (int k = 0; k < N_PASE; k++) { pasoPase = (pasoPase + 1) % N_PASE; if (ponPase(PASE[pasoPase])) return; }
}

// ---------- boton BOOT ----------
// 1 pulsacion: pagina siguiente (o quita la alarma). 2: zoom en el mapa, o pagina siguiente de una lista. 2 segundos: ESTADO.
void bootCorto() {
  uint32_t m = millis();
  if (deNoche()) enciende(LUZ_BOOT_MS);
  if (modo == APAGADA) { tickNoche(); return; }    // en negro: solo enciende
  if (!hayDatos && modo != ESTADO) return;
  if (modo == ALERTA) { alertaFija = false; carrusel = true; pasoPase = 0; tPase = m; pantallaMapa(); return; }
  if (modo == ESTADO) { carrusel = true; pasoPase = 0; tPase = m; if (hayDatos) pantallaMapa(); else tft.fillScreen(TFT_BLACK); modo = MAPA; return; }
  carrusel = false;
  pagCam = pagVis = pagConf = pagLista = 0;
  if (modo == MAPA) pantallaCambios(); else if (modo == CAMBIOS) pantallaVisitas(); else if (modo == VISITAS) pantallaConflictos();
  else if (modo == CONFLICTOS) pantallaResumen(true); else if (modo == RESUMEN) pantallaLista(); else pantallaMapa();
}
void bootDoble() {
  if (modo == APAGADA || modo == ALERTA || modo == ESTADO || !hayDatos) { bootCorto(); return; }
  if (deNoche()) enciende(LUZ_BOOT_MS);
  carrusel = false;
  if (modo == MAPA) cambiaZoom(); else pasaPagina();
}
void bootLargo() {
  if (deNoche()) enciende(LUZ_BOOT_MS);
  if (modo == ESTADO) { if (hayNueva()) actualizaFirmware(); return; }
  alertaFija = false; pantallaEstado();
}
