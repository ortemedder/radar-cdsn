// conflictos.h - (v3.4) pagina CONFLICTOS: guerras y elecciones en marcha y pendientes, de mas a menos urgente
#pragma once

const int CF_Y = 56, CF_PASO = 38, CF_FILAS = 6;  // filas de dos lineas
int ordenConf[MAX_SIS], nConf = 0, pagConf = 0;

static int urgencia(const Sis &s) {               // mas alto = mas arriba
  if (s.alarma) return 5;                          // dia decisivo / sistema en derrota
  if (s.confActivo && s.tono == TN_GRAVE) return 4;
  if (s.confActivo && s.tono == TN_DISPUTA) return 3;   // EMPATE - COLABORA!
  if (s.confPend) return 2;                        // empieza en el proximo tick
  return 1;                                        // vamos ganando / victoria segura
}

void buscaConflictos() {
  nConf = 0;
  for (int i = 0; i < datos.n; i++) if (datos.s[i].confActivo || datos.s[i].confPend) ordenConf[nConf++] = i;
  for (int a = 1; a < nConf; a++)
    for (int b = a; b > 0; b--) {
      const Sis &x = datos.s[ordenConf[b]], &y = datos.s[ordenConf[b - 1]];
      int ux = urgencia(x), uy = urgencia(y);
      if (ux < uy || (ux == uy && x.inf >= y.inf)) break;   // a igual urgencia, menos influencia arriba
      int t = ordenConf[b]; ordenConf[b] = ordenConf[b - 1]; ordenConf[b - 1] = t;
    }
}

void pantallaConflictos() {
  modo = CONFLICTOS; tFicha = millis();
  buscaConflictos();
  int pags = max(1, (nConf + CF_FILAS - 1) / CF_FILAS);
  if (pagConf >= pags) pagConf = 0;
  tft.fillScreen(TFT_BLACK);
  char t[80], u[64];
  int act = 0, pend = 0, mal = 0;
  for (int k = 0; k < nConf; k++) { const Sis &s = datos.s[ordenConf[k]]; act += s.confActivo; pend += s.confPend; mal += s.alarma; }
  snprintf(t, sizeof t, "%d en marcha, %d pendientes", act, pend);
  titulo("CONFLICTOS", t);
  tft.setTextDatum(TL_DATUM);
  if (!nConf) { tft.setTextDatum(MC_DATUM); tft.setTextColor(VERDE); tft.drawString("Sin guerras ni elecciones", ANCHO / 2, 150, 4); }
  else if (mal) { snprintf(t, sizeof t, "EN PELIGRO: %d", mal); tft.setTextColor(ROJO); tft.drawString(t, 6, 34, 2); }
  else { tft.setTextColor(VERDE); tft.drawString("Ninguno en peligro", 6, 34, 2); }
  for (int k = 0; k < CF_FILAS; k++) {
    int j = pagConf * CF_FILAS + k; if (j >= nConf) break;
    const Sis &s = datos.s[ordenConf[j]]; int y = CF_Y + k * CF_PASO;
    // linea 1: icono + sistema (izquierda) y banda del aviso (derecha)
    uint16_t c = s.ctrl ? BLANCO : NAR_MED;
    if (s.icono) (s.icono == IC_SOBRE ? sobre : espadas)(6, y + 1, colorTono(s.tono));
    tft.setTextColor(c); corta(u, s.nom, 220, 2); tft.drawString(u, 26, y, 2);
    bandaAviso(256, y, 220, 17, s, 2);
    // linea 2: marcador, dia, contra quien (aviso) y que hay en juego
    if (s.enJuego[0]) snprintf(t, sizeof t, "%s  |  en juego: %s", s.aviso, s.enJuego);
    else snprintf(t, sizeof t, "%s", s.aviso);
    tft.setTextColor(NAR_MED); corta(u, t, 466, 1); tft.drawString(u, 26, y + 21, 1);
    tft.drawFastHLine(4, y + CF_PASO - 4, 472, LINEA);
  }
  if (pags > 1) {
    snprintf(t, sizeof t, "%d/%d  siguientes >", pagConf + 1, pags);
    boton(LSIG_X, VOLVER_Y, LSIG_W, VOLVER_H, "", NAR);
    tft.setTextColor(NAR); tft.setTextDatum(MC_DATUM); tft.drawString(t, LSIG_X + LSIG_W / 2, VOLVER_Y + VOLVER_H / 2, 2);
  }
  tft.setTextColor(NAR_OSC); tft.setTextDatum(TL_DATUM);
  tft.drawString("toca uno: ficha", LSIG_X + LSIG_W + 8, VOLVER_Y + 4, 1);
  tft.drawString("titulo: RESUMEN", LSIG_X + LSIG_W + 8, VOLVER_Y + 18, 1);
  dibujaBotones(CONFLICTOS);
}

bool tocaConflictos(int x, int y) {                // toque en una fila: abre su ficha
  int k = (y - CF_Y) / CF_PASO, j = pagConf * CF_FILAS + k;
  if (y < CF_Y || k >= CF_FILAS || j >= nConf) return false;
  fichaVuelve = CONFLICTOS; pantallaFicha(ordenConf[j]); return true;
}
