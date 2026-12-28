// datos.h - lectura de radar.txt (lo prepara tools/radar.py en cdsn-datos con las alertas de la web). Sirve en ESP32 y en PC.
// En la memoria rapida solo queda lo del mapa y las listas (menos de 150 bytes por sistema). El detalle de la ficha
// (facciones, grafica, textos) se queda en radar.txt, guardado en la placa, y se lee al enseñar ese sistema.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>

#define MAX_SIS 300       // limite de sistemas (se reserva lo que quepa, hasta este numero)
#define DIAS_TRAF 9       // dias de trafico guardados: hoy, ayer y 7 mas para la media
#define MAX_FAC 7
#define MAX_HIST 10       // puntos de la grafica de influencia

struct Fac { char n[24]; float inf; };

// Color de cada aviso (la pantalla decide el color real)
// (los conflictos en marcha ademas parpadean: campo "parpadea")
enum Tono : uint8_t {
  TN_NADA,       // sin aviso
  TN_AVISO,      // naranja: actividad inusual, bajada (y expansion pendiente, que no es alerta: ver "exp")
  TN_DISPUTA,    // amarillo (texto negro): conflicto empatado ("EMPATE - COLABORA!", v3.0)
  TN_FAVOR,      // verde: defensa en curso, a un dia de ganar, victoria segura, actividad a favor
  TN_GRAVE,      // rojo: posible ataque, retirada, ventaja baja, dia decisivo, sistema en derrota
  TN_PEND        // morado: guerra o elecciones pendientes (empiezan en el proximo tick)
};
enum Icono : uint8_t { IC_NADA, IC_ESPADAS, IC_SOBRE };   // guerra / elecciones

struct Sis {               // lo que esta siempre en memoria
  char nom[34];
  float x, z;            // posicion galactica (x = este, z = norte)
  float inf, prev;       // influencia y la de ayer (NAN si no hay)
  float margen;          // ventaja del primero sobre el segundo
  long t;                // hora del dato
  long tickProx;         // proximo tick previsto (0 = sin dato)
  uint32_t pos;          // donde empieza su linea en radar.txt
  float media7;          // media de pilotos de los 7 dias anteriores al pico (o a hoy si no hay pico)
  float ang;             // angulo en el radar (lo calcula la pantalla)
  int16_t tickDisp;      // variacion diaria del tick, en minutos (-1 = sin dato)
  uint16_t traf[DIAS_TRAF]; // pilotos por dia: [0] hoy, [1] ayer...
  int16_t puesto;        // orden de la alerta: 0 = la mas grave
  int16_t sx, sy;        // posicion en pantalla
  int16_t dist;          // distancia al centro del radar en pixeles
  uint8_t anchoLab;      // ancho del nombre en pixeles (fuente 1)
  uint8_t ataque;        // 0 nada, 1 ACTIVIDAD INUSUAL (pico), 2 POSIBLE ATAQUE (pico y baja la influencia), 3 A FAVOR (pico y sube)
  uint8_t nivel;         // 0 nada, 1 aviso, 2 grave
  uint8_t tono;          // color del aviso (Tono)
  uint8_t icono;         // Icono: espadas (guerra) o sobre (elecciones)
  int8_t dia, ganados, perdidos; // conflicto: dia (1..7, 0 = no se sabe) y marcador
  bool ctrl, exp;        // controlado; con expansion pendiente
  bool confActivo, confPend;
  bool parpadea;         // conflicto en marcha: el aviso parpadea
  bool alarma;           // sale la pantalla grande de alerta
  bool picoAyer;         // el pico fue ayer (si no, hoy)
  bool lab, nueva;       // se pinta su nombre; alerta que no estaba en la descarga anterior
  char alerta[24];       // titulo corto (MAYUSCULAS, sin tildes)
};

struct Detalle {           // lo que se lee de radar.txt al enseñar un sistema
  char aviso[132], juego[92], enJuego[28];
  char act[80], pend[60], rec[60];
  Fac f[MAX_FAC]; uint8_t nf;
  long tickUlt; int16_t tickMarg;
  uint8_t nh; uint32_t ht[MAX_HIST]; int16_t hv[MAX_HIST];   // historico: hora e influencia x100
};

struct Cambio { char nom[34]; float inf, dif; };
struct Nuevo { char nom[34]; char txt[61]; };
struct Visita { char nom[34]; int16_t dias; bool bastion; };
#define MAX_CAMBIOS 24
#define MAX_NUEVOS 6
#define MAX_VISITAR 50

struct Datos {
  Sis *s = nullptr; int cap = 0;   // tabla de sistemas (se reserva aparte) y cuantos caben
  int n, sinSitio, ctrlFuera;      // leidos, los que no cupieron y los controlados entre ellos
  int version;                     // de radar.txt; 0 = reserva (faccion.json)
  long t, tickGlobal, tickProx;    // hora del archivo, ultimo tick de la galaxia y el siguiente
  int controlados, alertas, trafHoy, ataques, inusuales, favor, alarmas;
  long titularT; char titularEd[10]; char titular[232];
  long sondaT;                     // hora de la ultima transmision de la sonda (0 = no hay)
  int nocheIni, nocheFin;          // pantalla en negro, en minutos del dia (-2 = no viene, -1 = nunca)
  Cambio cam[MAX_CAMBIOS]; int nCam;
  Nuevo nue[MAX_NUEVOS]; int nNue;
  Visita vis[MAX_VISITAR]; int nVisitar;
};

// ---------- radar.txt: abrir, leer lineas y saltar a un sitio ----------
#define MAX_LINEA 1100
static char lineaTxt[MAX_LINEA];                    // una linea (se comparte: no llamar a dos lecturas a la vez)
#ifdef ARDUINO
#include <LittleFS.h>
#define RUTA_TXT "/radar.txt"
struct Texto {
  fs::File f; char b[256]; int p = 0, l = 0; uint32_t aqui = 0;
  bool abre(const char *r) { f = LittleFS.open(r, "r"); return (bool)f; }
  int lee() { if (p >= l) { l = f.read((uint8_t *)b, sizeof b); p = 0; if (l <= 0) { l = 0; return -1; } } aqui++; return (uint8_t)b[p++]; }
  void salta(uint32_t x) { f.seek(x); aqui = x; p = l = 0; }
  void cierra() { f.close(); }
};
#else
static const char *RUTA_TXT = "radar.txt";
struct Texto {
  FILE *f = nullptr; uint32_t aqui = 0;
  bool abre(const char *r) { f = fopen(r, "rb"); return f; }
  int lee() { int c = fgetc(f); if (c >= 0) aqui++; return c; }
  void salta(uint32_t x) { fseek(f, x, SEEK_SET); aqui = x; }
  void cierra() { fclose(f); }
};
#endif

static bool leeLinea(Texto &f) {                    // false al acabar; si es demasiado larga, se corta
  int i = 0, c;
  while ((c = f.lee()) >= 0 && c != '\n') if (i < MAX_LINEA - 1) lineaTxt[i++] = (char)c;
  lineaTxt[i] = 0;
  return i > 0 || c >= 0;
}
static char *campo(char *&p, char sep = '\t') {     // siguiente campo (vacio si no quedan)
  static char vacio[1];
  if (!p) { vacio[0] = 0; return vacio; }
  char *a = p, *q = strchr(p, sep);
  if (q) { *q = 0; p = q + 1; } else p = nullptr;
  return a;
}
static void copia(char *d, const char *o, size_t n) { strncpy(d, o, n - 1); d[n - 1] = 0; }

// Pico de visitas (mismas reglas que la web): hoy o ayer al menos 5 pilotos y el triple de la media
// de los 7 dias anteriores. Si ademas la influencia baja 1 punto o mas desde ayer: posible ataque;
// si sube medio punto o mas: actividad a favor.
template <typename T> static void calculaPico(T &s) {
  s.ataque = 0; s.picoAyer = false;
  for (int k = 0; k <= 1; k++) {
    float m = 0; for (int i = k + 1; i <= k + 7; i++) m += s.traf[i];
    m /= 7;
    if (k == 0) s.media7 = m;
    if (s.traf[k] >= 5 && s.traf[k] >= 3 * (m > 1 ? m : 1)) {
      s.media7 = m; s.picoAyer = k == 1;
      s.ataque = isnan(s.prev) ? 1 : s.prev - s.inf >= 1.0f ? 2 : s.inf - s.prev >= 0.5f ? 3 : 1;
      return;
    }
  }
}

// Linea S (p, justo despues de "S\t"). Con "d" se rellena ademas el detalle.
static void leeSis(char *p, Sis *s, Detalle *d) {
  Sis tmp; if (!s) s = &tmp;
  memset(s, 0, sizeof *s);
  copia(s->nom, campo(p), sizeof s->nom);
  s->x = atof(campo(p)); s->z = atof(campo(p)); s->inf = atof(campo(p));
  char *c = campo(p); s->prev = *c ? atof(c) : NAN;
  for (c = campo(p); *c; c++) switch (*c) {
    case 'c': s->ctrl = true; break;       case 'e': s->exp = true; break;
    case 'a': s->confActivo = true; break; case 'p': s->confPend = true; break;
    case 't': s->parpadea = true; break;   case 'A': s->alarma = true; break;
  }
  s->t = atol(campo(p));
  long tu = atol(campo(p)); s->tickProx = atol(campo(p));
  int tm = atoi(campo(p)); s->tickDisp = atoi(campo(p));
  c = campo(p); for (int k = 0; k < DIAS_TRAF; k++) s->traf[k] = atoi(campo(c, ','));
  s->nivel = atoi(campo(p)); s->tono = atoi(campo(p)); s->icono = atoi(campo(p)); s->puesto = atoi(campo(p));
  copia(s->alerta, campo(p), sizeof s->alerta);
  char *aviso = campo(p);
  c = campo(p); s->ganados = atoi(campo(c, ',')); s->perdidos = atoi(campo(c, ',')); s->dia = atoi(campo(c, ','));
  char *juego = campo(p), *enJuego = campo(p), *est = campo(p), *facs = campo(p), *hist = campo(p);
  calculaPico(*s);                                   // y lo que diga la alerta manda sobre el pico
  if (s->confActivo || s->confPend) s->ataque = 0;
  else if (!strcmp(s->alerta, "ACTIVIDAD NUESTRA")) s->ataque = 3;
  else if (s->ataque == 2 && strcmp(s->alerta, "POSIBLE ATAQUE")) s->ataque = 1;
  float inf[2] = {0, 0}; int nf = 0;
  if (d) memset(d, 0, sizeof *d);
  while (facs && *facs && nf < MAX_FAC) {
    char *x = campo(facs, ';'), *n = campo(x, ':'); float v = atof(campo(x, ':'));
    if (nf < 2) inf[nf] = v;
    if (d) { copia(d->f[nf].n, n, sizeof d->f[0].n); d->f[nf].inf = v; d->nf = nf + 1; }
    nf++;
  }
  s->margen = inf[0] - inf[1];
  if (!d) return;
  copia(d->aviso, aviso, sizeof d->aviso); copia(d->juego, juego, sizeof d->juego); copia(d->enJuego, enJuego, sizeof d->enJuego);
  copia(d->act, campo(est, '|'), sizeof d->act); copia(d->pend, campo(est, '|'), sizeof d->pend); copia(d->rec, campo(est, '|'), sizeof d->rec);
  d->tickUlt = tu; d->tickMarg = tm;
  while (hist && *hist && d->nh < MAX_HIST) {
    char *x = campo(hist, ';'); d->ht[d->nh] = strtoul(campo(x, ':'), nullptr, 10); d->hv[d->nh++] = atoi(campo(x, ':'));
  }
}

static bool leeDetalle(const Sis &s, Detalle &d) {  // false si no se puede leer (queda vacio)
  memset(&d, 0, sizeof d);
  Texto *f = new Texto(); bool ok = false;           // fuera de la pila
  if (f->abre(RUTA_TXT)) {
    f->salta(s.pos);
    if (leeLinea(*f) && lineaTxt[0] == 'S') { leeSis(lineaTxt + 2, nullptr, &d); ok = true; }
    f->cierra();
  }
  delete f; return ok;
}

// ¿Esta entero? La ultima linea es "F<tab>numero de sistemas" y coincide con las lineas S
static bool enteroTxt(const char *ruta) {
  Texto *f = new Texto(); int n = 0, fin = -1; bool v = false;
  if (f->abre(ruta)) {
    while (leeLinea(*f)) { n += lineaTxt[0] == 'S'; v |= lineaTxt[0] == 'V'; if (lineaTxt[0] == 'F') fin = atoi(lineaTxt + 2); }
    f->cierra();
  }
  delete f; return v && n > 0 && fin == n;
}

static bool cargaTxt(Datos &d) {                    // radar.txt -> memoria
  Texto *f = new Texto();
  if (!f->abre(RUTA_TXT)) { delete f; return false; }
  Sis *tabla = d.s; int cap = d.cap;
  memset((void *)&d, 0, sizeof d); d.s = tabla; d.cap = cap; d.nocheIni = d.nocheFin = -2;
  uint32_t pos = 0;
  for (; leeLinea(*f); pos = f->aqui) {
    if (lineaTxt[0] && lineaTxt[1] != '\t') continue;
    char *p = lineaTxt + 2;
    switch (lineaTxt[0]) {
      case 'V': d.version = atoi(campo(p)); d.t = atol(campo(p)); d.tickGlobal = atol(campo(p)); d.tickProx = atol(campo(p)); break;
      case 'N': d.titularT = atol(campo(p)); copia(d.titularEd, campo(p), sizeof d.titularEd); copia(d.titular, campo(p), sizeof d.titular); break;
      case 'X': d.sondaT = atol(campo(p)); break;
      case 'O': d.nocheIni = atoi(campo(p)); d.nocheFin = atoi(campo(p)); break;
      case 'C': if (d.nCam < MAX_CAMBIOS) { Cambio &c = d.cam[d.nCam++]; copia(c.nom, campo(p), sizeof c.nom); c.inf = atof(campo(p)); c.dif = atof(campo(p)); } break;
      case 'G': if (d.nNue < MAX_NUEVOS) { Nuevo &c = d.nue[d.nNue++]; copia(c.nom, campo(p), sizeof c.nom); copia(c.txt, campo(p), sizeof c.txt); } break;
      case 'P': if (d.nVisitar < MAX_VISITAR) { Visita &v = d.vis[d.nVisitar++]; copia(v.nom, campo(p), sizeof v.nom); v.dias = atoi(campo(p)); v.bastion = atoi(campo(p)); } break;
      case 'S': {
        static Sis x; leeSis(p, &x, nullptr); x.pos = pos;
        if (d.n >= d.cap) { d.sinSitio++; d.ctrlFuera += x.ctrl; break; }
        d.s[d.n++] = x;
        d.controlados += x.ctrl; d.alertas += x.nivel > 0; d.trafHoy += x.traf[0]; d.alarmas += x.alarma;
        d.ataques += x.ataque == 2; d.inusuales += x.ataque == 1; d.favor += x.ataque == 3;
      }
    }
  }
  f->cierra(); delete f;
  return d.n > 0;
}
