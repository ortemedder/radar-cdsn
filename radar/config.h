// config.h - version, constantes, posiciones de pantalla y variables globales
#pragma once
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <TFT_eSPI.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <HTTPUpdate.h>
#include "datos.h"

#define VERSION "v3.9"      // subir el numero en cada cambio
#if CONFIG_IDF_TARGET_ESP32S3
#error "Este radar es para el ESP32 normal: Herramientas -> Placa -> ESP32 Dev Module"
#endif
#include "mi_wifi.h"        // nombre y clave del WiFi (archivo aparte para no perderlos al actualizar)
#ifndef GIRAR_180
#define GIRAR_180 1         // 1 = pantalla girada 180 grados, 0 = normal (tambien se puede poner en mi_wifi.h)
#endif

// ---------- red ----------
const char *URL = "https://raw.githubusercontent.com/ortemedder/cdsn-datos/main/radar.txt";
const char *URL_RESERVA = "https://raw.githubusercontent.com/ortemedder/cdsn-datos/main/faccion.json";   // si radar.txt no existe
const uint32_t CADA_MS = 10UL * 60 * 1000;         // descarga cada 10 min (WiFi apagado entre medias)
const uint32_t REINTENTO_MS = 60UL * 1000;         // si falla, reintenta al minuto
const int BOTON_BOOT = 0;
const uint32_t BOOT_LARGO_MS = 2000, BOOT_DOBLE_MS = 350;   // pulsacion larga y espera a la segunda pulsacion
const uint32_t VUELVE_MS = 60000, VUELVE_ESTADO_MS = 180000;   // sin pulsar BOOT, vuelve el pase automatico (ESTADO: 3 min)

// ---------- modo noche: pantalla en negro ----------
// Mandan las horas de radar_config.json (cdsn-datos), que llegan en radar.txt; estas son por si no vienen. Hora de Madrid.
const int NOCHE_INI = 0 * 60 + 30, NOCHE_FIN = 8 * 60 + 30;    // 00:30 a 08:30
const uint32_t LUZ_BOOT_MS = 5UL * 60 * 1000;      // de noche, BOOT la enciende 5 min
const uint32_t LUZ_ALARMA_MS = 10UL * 60 * 1000;   // y una alarma grave nueva, 10 min

// ---------- pantalla ----------
const int ANCHO = 480, ALTO = 320;
const int TIT_H = 27;                              // barra de titulo
const int WIFI_X = 200, WIFI_Y = 5;                // icono WiFi

// mapa
const int MX = 2, MY = 30, MW = 300, MH = 272;
const int CX = MX + MW / 2, CY = MY + MH / 2, R = 131;
const float ZOOMS[] = {0.08, 0.12, 0.18, 0.27, 0.4, 0.6, 0.9, 1.35, 2, 3, 4.5, 7, 10};
const int NZ = sizeof(ZOOMS) / sizeof(ZOOMS[0]);
const int NIVELES_ZOOM = 5;                        // BOOT dos veces: del normal a 4 pasos mas cerca, y vuelta
const long VIEJO_S = 84 * 3600L;                   // dato viejo (3 dias y medio, como la web): apagado en el mapa

// panel derecho
const int PX = 310, PW = ANCHO - PX - 2;
const int FILA_Y = 29, FILA_PASO = 15;             // CONTROLADOS, TRAFICO HOY, PROX. TICK
const int BARRA_Y = 76, BARRA_H = 11;              // cuenta atras del tick
const int AL_TIT_Y = 89, AL_Y = 106, AL_PASO = 38, AL_H = 36, AL_N = 3;   // cajas de alerta
const int VIS_TIT_Y = 220, VIS_Y = 236, VIS_PASO = 16, VIS_N = 4;         // por visitar
const uint32_t PASA_MS = 8000;                     // cada cuanto pasan de pagina las alertas y los sistemas por visitar

// titular del SITREP (abajo, a todo el ancho)
const int TIT_ABAJO_Y = 303;
const uint32_t TITULAR_MS = 6000;                  // si no cabe entero, sale por trozos

// senal de RAXXLA (en el titulo del mapa): 48 h desde cada transmision de la sonda
const int RAX_X = 243, RAX_Y = 13;                 // centro
const long SONDA_S = 48 * 3600L;

// ficha y listas
const int LISTA_Y = 44, LISTA_PASO = 19, FILAS = 14;
const int REP_Y = 172, REP_PASO = 17;              // reparto de facciones
const int GRAF_X = 6, GRAF_Y = 172, GRAF_W = 470, GRAF_H = 100;   // zona de la grafica
const int VLIS_Y = 66, VFILAS = 13;                // visitas: primera fila y filas por pagina
const int DIAS_LISTA = 5;                          // salen los sistemas con alguna visita en estos dias (o con pico)
const uint32_t PAGINA_MS = 12000;                  // las listas largas pasan de pagina solas

// pase automatico: segundos de cada pantalla (se salta la que no tenga nada)
const uint32_t PASE_MAPA_S = 75, PASE_ALERTA_S = 20, PASE_FICHA_S = 16, PASE_PAGINA_S = 25;
const int PASE_FICHAS = 3;                         // fichas de sistemas en alerta seguidas (la vuelta siguiente, otras)
const uint32_t ALERTA_FIJA_MS = 10UL * 60 * 1000;  // una alarma nueva se queda 10 min, o hasta pulsar BOOT

// barrido
const int N_ESTELA = 14, PASO = 4;                 // grados por paso; 90 pasos = 1 vuelta
const uint32_t MS_PASO = 4000 / (360 / PASO);      // una vuelta cada 4 s

// ---------- objetos y colores ----------
TFT_eSPI tft;
Datos *pDatos = nullptr;                           // se reserva en setup() (memoria dinamica)
#define datos (*pDatos)
uint16_t ROSA, NAR, NAR_OSC, NAR_MED, FONDO, REJILLA, VERDE, AMAR, AZUL, ROJO, BLANCO, ILUM, LINEA;
uint16_t NAR_AV, ROJO_OSC, AMAR_AV, MORADO;         // naranja de aviso, rojo apagado, amarillo del disputado, morado del pendiente
uint16_t estela[N_ESTELA];
float SENO[360], COSENO[360];                      // tablas: se calculan una vez

// ---------- estado ----------
enum Modo : uint8_t { MAPA, FICHA, LISTA, VISITAS, RESUMEN, ALERTA, ESTADO, APAGADA, CONFLICTOS, CAMBIOS };
Modo modo = MAPA;
int zoomDef = 6, zoom = 6;
float centroX = 0, centroZ = 0, defX = 0, defZ = 0;
int fichaSis = -1, angulo = 0, estadoWifi = 0;
bool hayDatos = false, fichaGrafica = false;
int fasePulso = 0, radioAro = 8;                   // latido de los aros rojos (radio 8..13)
uint32_t tPaso = 0, tDescarga = 0, tReloj = 0, tPagina = 0;
char ultimoError[64] = "";
int orden[MAX_SIS], pagAlerta = 0;                 // alertas ordenadas y pagina (de 3 en 3)
int ordenLista[MAX_SIS], nLista = 0, pagLista = 0; // lista de controlados
uint32_t alertasAntes[MAX_SIS]; int nAntes = -1;   // alertas de la descarga anterior (hash del nombre)
uint32_t nuevas[MAX_SIS]; int nNuevas = 0;         // alertas nuevas aun no vistas
int ordenVis[MAX_SIS], nVis = 0, pagVis = 0;       // pagina VISITAS
int ordenConf[MAX_SIS], nConf = 0, pagConf = 0;    // v3.4: pagina CONFLICTOS
bool carrusel = true;                              // pase automatico en marcha
uint32_t tUltBoot = 0, tPase = 0, luzHasta = 0, tAlerta = 0; int pasoPase = 0;
int pagVisitar = 0, pagCam = 0, trozoTit = 0;
uint32_t ataqAntes[MAX_SIS]; int nAtaqAntes = 0;   // posibles ataques de la descarga anterior (hash del nombre)
uint32_t alertaHash = 0;                           // sistema que sale en la pantalla de alerta
bool alertaFija = false;                           // alerta nueva: se queda hasta pulsar VISTO o VER FICHA
// v2.8: WiFi guardado en la placa, datos guardados, OTA y pantalla ESTADO
char wifiNom[33] = "", wifiClave[65] = ""; bool girar = GIRAR_180;
long cacheT = 0, tUltOk = 0; bool desdeCache = false; // datos guardados en la placa y ultima descarga buena
uint16_t descOk = 0, descFallos = 0; int rssiUlt = 0; char ipUlt[16] = ""; // contadores y senal WiFi de la ultima conexion
char verGit[12] = ""; uint32_t tVer = 0;            // version publicada en GitHub (firmware/version.txt)
int nExp = 0;                                      // sistemas con expansion pendiente (franja del mapa)
const int EXP_X = 4, EXP_Y = 4, EXP_W = 126, EXP_H = 14;   // franja EXPANSION PEND. (esquina del mapa, coordenadas del mapa)

// ---------- funciones que se usan antes de definirse ----------
void pantallaMapa(); void pantallaFicha(int i); void pantallaLista(); void panel(); void pantallaCambios();
void pantallaVisitas(); void pantallaResumen(bool mover); void pantallaAlerta(); void pantallaConflictos();
void titulo(const char *izq, const char *extra = nullptr);
void ordenaAlertas(); void iconoWifi(int e); void revisaAtaques(); void pantallaEstado(); bool hayNueva(); void miraVersion(); bool escuchaParado();
bool parpOn(); void bandaFicha(const Sis &s, bool on); void actualizaFirmware(); bool leeCache(); bool deNoche(); bool conectaWifi(); void apagaWifi();
