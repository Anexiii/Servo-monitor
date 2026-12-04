// INTERFAZ: la consola del cogitador. Arranque, páginas de datos,
// registro con letanías, color según el esfuerzo (verde, azul, morado, rojo), sin enlace (con reloj),
// letargo y pantalla de actualización por WiFi.
// C++ puro (sin Arduino) para poder probarlo también en la PC.
#pragma once
#include <stdio.h>

#include "config.h"
#include "consola.h"

struct Rng {
  uint32_t s;
  explicit Rng(uint32_t semilla = 1) : s(semilla ? semilla : 1) {}
  uint32_t sig() {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
  }
  float f() { return (sig() >> 8) * (1.0f / 16777216.0f); }
  float rango(float a, float b) { return a + (b - a) * f(); }
  bool prob(float p) { return f() < p; }
  int indice(int n) { return n <= 1 ? 0 : (int)(sig() % (uint32_t)n); }
};
inline float limitar(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }

struct DatosPC {
  float temp = NAN, cpu = NAN, ram = NAN, disco = NAN;  // °C, %, %, %   (NAN = sin dato)
  float gpuTemp = NAN, gpuUso = NAN;
  float subida = NAN, bajada = NAN;
  int procesos = -1;
  float vigilia = NAN;
  int hora = -1, minuto = -1, segundo = -1;
  int dia = -1, mes = -1;
  bool conectado = false;
};

// 0 bien · 1 apenas un esfuerzo · 2 esfuerzo moderado · 3 crítico · -1 sin dato
inline int gravedad(float v, const float* niveles) {
  if (isnan(v)) return -1;
  return v >= niveles[2] ? 3 : v >= niveles[1] ? 2 : v >= niveles[0] ? 1 : 0;
}

// Frases del registro (escritas para este proyecto)
static const char* const LETANIAS[] = {
    "LETANIA DE MANTENIMIENTO RECITADA",
    "INCIENSO SAGRADO: NIVEL OPTIMO",
    "SERVOMOTORES: NOMINALES",
    "PURGANDO DATOS HERETICOS...",
    "ESPIRITU MAQUINA: SATISFECHO",
    "ALABADO SEA EL OMNISSIAH",
    "VIGILANDO LA NOOSFERA",
    "UNGUENTOS SAGRADOS APLICADOS",
    "PLEGARIA AL DIOS MAQUINA: OK",
    "RUNAS DE DIAGNOSTICO: PURAS",
    "SELLOS DE PUREZA INTACTOS",
    "CONTADOR DE CICLOS EN ORDEN",
    "EL CONOCIMIENTO ES PODER",
    "VALVULAS BENDECIDAS",
};
static const int N_LETANIAS = sizeof(LETANIAS) / sizeof(LETANIAS[0]);

static const char* const LINEAS_ARRANQUE[] = {
    "RITO DE ACTIVACION INICIADO",
    "VERIFICANDO MEMORIA.......OK",
    "UNGIENDO VALVULAS.........OK",
    "CALIBRANDO OPTICAS........OK",
    "SINTONIZANDO NOOSFERA.....OK",
    "DESPERTANDO ESPIRITU MAQUINA",
};
static const int N_ARRANQUE = sizeof(LINEAS_ARRANQUE) / sizeof(LINEAS_ARRANQUE[0]);

static const int N_HIST = 100;  // muestras del historial (cada 1.2 s = 2 minutos)
static const int N_PAGINAS = 3;

class Cogitador {
 public:
  EfectosCRT efectos;

  explicit Cogitador(uint32_t semilla = 1) : rng(semilla) {
    for (int i = 0; i < N_HIST; i++) histCpu[i] = histTemp[i] = histRed[i] = NAN;
    ponerNombre(NOMBRE_UNIDAD);
  }

  void ponerNombre(const char* n) { snprintf(nombre_, sizeof nombre_, "%s", n); }
  const char* nombre() const { return nombre_; }
  void ponerEtiqueta(const char* e) { etiqueta = e; }  // "USB", "WIFI", "DEMO" (arriba, al lado del reloj)
  bool enLetargo() const { return letargo; }
  // esfuerzo de la PC: 0 bien · 1 apenas · 2 moderado · 3 crítico · -1 no hay datos (sin enlace o arrancando)
  int nivelMaximo() const {
    if (modo_ != PANEL) return -1;
    int m = 0;
    for (int i = 0; i < N_VIGIAS - 1; i++) m = nivelAnterior[i] > m ? nivelAnterior[i] : m;  // el disco no cuenta
    return m;
  }
  void pausarPaginas(bool p) { pausadas = p; proxPagina = t + SEGUNDOS_POR_PAGINA; }
  bool paginasPausadas() const { return pausadas; }
  void irAPagina(int p) {
    pag = ((p % N_PAGINAS) + N_PAGINAS) % N_PAGINAS;
    proxPagina = t + SEGUNDOS_POR_PAGINA;
    glitchHasta = t + 0.3;
  }

  double tiempo() const { return t; }
  bool enAlerta() const { return alerta; }
  int pagina() const { return pag; }
  int modo() const { return (int)modo_; }  // 0 arranque, 1 panel, 2 sin enlace
  const char* ultimaLinea() const { return nLineas ? lineas[(nLineas - 1) % 4] : ""; }

  // brillo del LED del ojo (0..1): late despacio, rápido en alerta, apagado en letargo
  float brilloOjo() const {
    if (letargo) return 0.04f;
    float vel = alerta ? 7.0f : (modo_ == SIN_ENLACE ? 1.2f : 2.0f);
    return 0.35f + 0.65f * (0.5f + 0.5f * sinf((float)fmod(t * vel, 6.2831853)));
  }

  void registrar(const char* texto) {
    char* dst = lineas[nLineas % 4];
    snprintf(dst, 40, "%s", texto);
    nLineas++;
    escritos = 0;
  }

  void siguientePagina() { irAPagina(pag + 1); }

  void actualizar(float dt, const DatosPC& d) {
    t += dt;
    bool antes = datos.conectado;
    datos = d;
    escritos += dt * 45;

    if (modo_ == ARRANQUE && t > DURACION_ARRANQUE) {
      modo_ = d.conectado ? PANEL : SIN_ENLACE;
      registrar(d.conectado ? "ENLACE NOOSFERICO ESTABLECIDO" : "ESPERANDO ENLACE...");
      proxPagina = t + SEGUNDOS_POR_PAGINA;
      proxLetania = t + 6;
      glitchHasta = t + 0.35;
    } else if (modo_ != ARRANQUE) {
      if (d.conectado && !antes) {
        modo_ = PANEL;
        registrar("ENLACE NOOSFERICO ESTABLECIDO");
        glitchHasta = t + 0.35;
        proxLetania = t + 6;
        proxPagina = t + SEGUNDOS_POR_PAGINA;
      } else if (!d.conectado && antes) {
        modo_ = SIN_ENLACE;
        registrar("!! ENLACE PERDIDO !!");
        glitchHasta = t + 0.35;
        sinEnlaceDesde = t;
      }
    }
    if (modo_ == SIN_ENLACE && sinEnlaceDesde < 0) sinEnlaceDesde = t;
    if (modo_ != SIN_ENLACE) sinEnlaceDesde = -1;
    letargo = MINUTOS_LETARGO > 0 && modo_ == SIN_ENLACE && t - sinEnlaceDesde > MINUTOS_LETARGO * 60;

    if (modo_ == PANEL) {
      if (t > proxPagina) {
        if (pausadas) proxPagina = t + SEGUNDOS_POR_PAGINA;
        else siguientePagina();
      }
      if (t > proxMuestra) {
        for (int i = 0; i < N_HIST - 1; i++) {
          histCpu[i] = histCpu[i + 1];
          histTemp[i] = histTemp[i + 1];
          histRed[i] = histRed[i + 1];
        }
        histCpu[N_HIST - 1] = d.cpu;
        histTemp[N_HIST - 1] = d.temp;
        histRed[N_HIST - 1] = d.bajada;
        proxMuestra = t + 1.2;
      }
      vigilarAlertas();
      if (t > proxLetania) {
        proxLetania = t + rng.rango(7, 14);
        if (rng.prob(0.35f) && !isnan(d.cpu)) {
          char b[40];
          if (rng.prob(0.5f) && !isnan(d.temp)) snprintf(b, sizeof b, "NUCLEO TERMICO A %.0fC", d.temp);
          else snprintf(b, sizeof b, "CARGA DEL NUCLEO: %.0f%%", d.cpu);
          registrar(b);
        } else {
          registrar(LETANIAS[rng.indice(N_LETANIAS)]);
        }
      }
    } else {
      alerta = false;
    }
    efectosCRT(dt);
  }

  // Mientras llega un programa nuevo por WiFi. k = 0..1, error = texto si falló.
  void dibujarTransferencia(Lienzo& L, float k, const char* error = nullptr) {
    L.limpiar(0);
    L.rect(0, 0, ANCHO, 12, 10);
    L.texto(nombre_, 3, 2, 0);
    L.texto("TRANSFERENCIA", 120, 40, 13, false, 1);
    L.texto("DEL ESPIRITU MAQUINA", 120, 52, 13, false, 1);
    L.sprite(CRANEO, 0, 32, 90, 70, 2, 0, 8 + (int)(6 * k));
    L.marco(10, 150, 220, 14, 8);
    L.rect(12, 152, (int)(216 * limitar(k, 0, 1)), 10, 13);
    char b[24];
    snprintf(b, sizeof b, "%d%%", (int)(k * 100 + 0.5f));
    textoGrande(L, b, 120, 172, 15, 2, 1);
    L.texto(error ? error : "NO DESCONECTAR LA ENERGIA", 120, 214, error ? 15 : 7, false, 1);
  }

  void dibujar(Lienzo& L) {
    L.limpiar(0);
    if (modo_ == ARRANQUE) {
      dibujarArranque(L);
      return;
    }
    dibujarEncabezado(L);
    if (modo_ == SIN_ENLACE) dibujarSinEnlace(L);
    else if (pag == 0) dibujarEstado(L);
    else if (pag == 1) dibujarRegistroTermico(L);
    else dibujarNoosfera(L);
    dibujarRegistro(L);
    if (t < glitchHasta) estatica(L);
  }

 private:
  enum Modo { ARRANQUE, PANEL, SIN_ENLACE };
  static constexpr float DURACION_ARRANQUE = 7.5f;
  double t = 0;
  Rng rng;
  DatosPC datos;
  Modo modo_ = ARRANQUE;
  int pag = 0;
  double proxPagina = 0, proxMuestra = 0, proxLetania = 0, glitchHasta = 0, sinEnlaceDesde = -1;
  double glitchFilasHasta = 0;
  bool alerta = false, letargo = false;
  static constexpr int N_VIGIAS = 6;  // temp, cpu, ram, uso gpu, temp gpu, disco (el último no cambia el color)
  int nivelAnterior[N_VIGIAS] = {0, 0, 0, 0, 0, 0};
  float histCpu[N_HIST], histTemp[N_HIST], histRed[N_HIST];
  char lineas[4][40] = {};
  int nLineas = 0;
  float escritos = 0;
  char nombre_[20] = "";
  const char* etiqueta = "";
  bool pausadas = false;

  void vigilarAlertas() {
    struct Vigia {
      float v;
      const float* niveles;
      const char *subeMorado, *subeRojo, *consejo, *baja, *unidad;
    } vigias[N_VIGIAS] = {
        {datos.temp, NIVELES_TEMP, "NUCLEO TERMICO ELEVADO", "!! ALERTA TERMICA !!", "APLICAR UNGUENTOS REFRIGERANTES", "TEMPERATURA NORMALIZADA", "C"},
        {datos.cpu, NIVELES_CPU, "ESPIRITU MAQUINA EN ESFUERZO", "!! NUCLEO SATURADO !!", "RECITAR LETANIA DE PACIENCIA", "CARGA DEL NUCLEO EN CALMA", "%"},
        {datos.ram, NIVELES_RAM, "MEMORIA CASI COLMADA", "!! MEMORIA CRITICA !!", "PURGAR DATOS IMPUROS", "MEMORIA PURIFICADA", "%"},
        {datos.gpuUso, NIVELES_GPU_USO, "OPTICAS EN COMBATE", "!! OPTICAS AL LIMITE !!", "CONCEDER REPOSO A LAS OPTICAS", "OPTICAS EN REPOSO", "%"},
        {datos.gpuTemp, NIVELES_GPU_TEMP, "OPTICAS DE COMBATE CALIENTES", "!! GPU EN LLAMAS !!", "VENTILAR EL RELICARIO", "OPTICAS ENFRIADAS", "C"},
        {datos.disco, NIVELES_DISCO, "ARCHIVOS SAGRADOS CASI LLENOS", "!! ARCHIVOS COLMADOS !!", "LIBERAR ESPACIO EN EL RELICARIO", "ARCHIVOS EN ORDEN", "%"},
    };
    bool hayAlerta = false;
    for (int i = 0; i < N_VIGIAS; i++) {
      Vigia& v = vigias[i];
      int g = gravedad(v.v, v.niveles);
      if (g < 0) g = 0;
      int antes = nivelAnterior[i];
      // histéresis: para bajar de nivel tiene que bajar 3 unidades por debajo del límite
      if (g < antes && v.v > v.niveles[antes - 1] - 3) g = antes;
      if (g > antes && g >= 2) {  // al azul se pasa en silencio; morado y rojo quedan en el registro
        char b[40];
        snprintf(b, sizeof b, "%s: %.0f%s", g == 3 ? v.subeRojo : v.subeMorado, v.v, v.unidad);
        registrar(g == 3 ? v.subeRojo : b);
        if (g == 3) registrar(v.consejo);
        glitchHasta = t + (g == 3 ? 0.4 : 0.15);
      } else if (g < 2 && antes >= 2) {
        registrar(v.baja);
      }
      nivelAnterior[i] = g;
      if (i < N_VIGIAS - 1) hayAlerta |= g == 3;  // el disco no prende la alerta
    }
    alerta = hayAlerta;
  }

  void efectosCRT(float dt) {
    int nivel = nivelMaximo();
    efectos.tono = (uint8_t)(nivel > 0 ? nivel : 0);  // la pantalla toma el color del esfuerzo
    float objetivo = letargo ? 0.3f : 1.0f;
    efectos.brillo += (objetivo - efectos.brillo) * limitar(dt * 1.5f, 0, 1);
    if (!EFECTOS_CRT) {
      efectos.parpadeo = 1;
      efectos.banda = -100;
      memset(efectos.corrimiento, 0, sizeof efectos.corrimiento);
      return;
    }
    efectos.parpadeo = 0.95f + 0.05f * rng.f();
    efectos.banda = (float)fmod(t * 70.0, 420.0) - 60;  // franja que baja cada 6 segundos
    if (rng.prob(0.04f * dt)) glitchFilasHasta = t + 0.12;
    for (int y = 0; y < ALTO; y++) efectos.corrimiento[y] = 0;
    if (t < glitchFilasHasta || t < glitchHasta) {
      int y0 = rng.indice(ALTO), alto = 3 + rng.indice(14), corr = rng.indice(9) - 4;
      for (int y = y0; y < y0 + alto && y < ALTO; y++) efectos.corrimiento[y] = (int8_t)corr;
    }
  }

  void estatica(Lienzo& L) {
    float k = (float)((glitchHasta - t) / 0.35);
    int n = (int)(2500 * limitar(k, 0, 1));
    for (int i = 0; i < n; i++) L.p(rng.indice(ANCHO), rng.indice(ALTO), (uint8_t)(3 + rng.indice(9)));
  }

  void textoGrande(Lienzo& L, const char* s, int x, int y, uint8_t v, int escala, int alinear = 0) {
    int ancho = largoTexto(s) * FUENTE_GRANDE_W * escala;
    if (alinear == 1) x -= ancho / 2;
    if (alinear == 2) x -= ancho;
    while (*s) {
      int c = siguienteCaracter(s);
      if (c < 32 || c > 126) c = '?';
      for (int j = 0; j < FUENTE_GRANDE_H; j++)
        for (int i = 0; i < FUENTE_GRANDE_W; i++)
          if (FUENTE_GRANDE[c - 32][j] >> (FUENTE_GRANDE_W - 1 - i) & 1) L.rect(x + i * escala, y + j * escala, escala, escala, v);
      x += FUENTE_GRANDE_W * escala;
    }
  }

  void barra(Lienzo& L, int x, int y, int w, int h, float frac, int grav) {
    int segmentos = w / 4;
    int llenos = (int)(limitar(frac, 0, 1) * segmentos + 0.5f);
    bool titila = grav == 3 && fmod(t, 0.5) < 0.25;
    for (int i = 0; i < segmentos; i++) {
      uint8_t v = i < llenos ? (titila ? 7 : (i == llenos - 1 ? 15 : 12)) : 2;
      L.rect(x + i * 4, y, 3, h, v);
    }
  }

  void engranaje(Lienzo& L, int cx, int cy, int r, float angulo, uint8_t v) {
    const int dientes = 10;
    for (int k = 0; k < dientes; k++) {
      float a = angulo + k * 6.2831853f / dientes;
      float co = cosf(a), si = sinf(a);
      for (int d = -2; d <= 2; d++) {
        float px = -si * d * 0.9f, py = co * d * 0.9f;
        L.linea((int)(cx + co * (r - 2) + px), (int)(cy + si * (r - 2) + py), (int)(cx + co * (r + 4) + px), (int)(cy + si * (r + 4) + py), v);
      }
    }
    for (int a = 0; a < 360; a += 2) {
      float rad = a * 0.0174533f;
      for (int rr = r - 5; rr <= r; rr++) L.maximo((int)(cx + cosf(rad) * rr), (int)(cy + sinf(rad) * rr), v);
      L.maximo((int)(cx + cosf(rad) * (r / 3)), (int)(cy + sinf(rad) * (r / 3)), v);
    }
    for (int k = 0; k < 4; k++) {
      float a = angulo + k * 1.5708f;
      L.linea((int)(cx + cosf(a) * (r / 3)), (int)(cy + sinf(a) * (r / 3)), (int)(cx + cosf(a) * (r - 5)), (int)(cy + sinf(a) * (r - 5)), (uint8_t)(v - 3));
    }
  }

  int nivelLente() const {
    return 8 + (int)(6 * brilloOjo());
  }

  void dibujarEncabezado(Lienzo& L) {
    bool titila = alerta && fmod(t, 0.8) < 0.4;
    L.rect(0, 0, ANCHO, 12, titila ? 4 : 10);
    L.texto(alerta ? "!! ALERTA !!" : nombre_, 3, 2, titila ? 15 : 0);
    if (etiqueta[0]) L.texto(etiqueta, ANCHO - 68, 2, titila ? 15 : 0, false, 2);
    char b[12];
    bool puntos = datos.segundo < 0 || (datos.segundo & 1) == 0;
    if (datos.hora >= 0) snprintf(b, sizeof b, puntos ? "%02d:%02d" : "%02d %02d", datos.hora % 100, datos.minuto % 100);
    else snprintf(b, sizeof b, "--:--");
    L.texto(b, ANCHO - 3, 2, titila ? 15 : 0, false, 2);
    if (modo_ == PANEL)
      for (int i = 0; i < N_PAGINAS; i++) {
        int x = ANCHO - 62 + i * 7;
        if (i == pag) L.rect(x, 4, 4, 4, titila ? 15 : 0);
        else L.marco(x, 4, 4, 4, titila ? 15 : 0);
      }
  }

  void titulo(Lienzo& L, const char* s) {
    L.texto(s, 6, 16, 13);
    L.punteada(6, 233, 27, 5);
  }

  void dibujarEstado(Lienzo& L) {
    titulo(L, "ESTADO DEL ESPIRITU MAQUINA");
    L.sprite(CRANEO, 0, 32, 6, 32, 2, 0, nivelLente());
    L.marco(2, 30, 68, 68, 4);

    int peor = nivelMaximo() > 0 ? nivelMaximo() : 0;
    L.texto("NUCLEO TERMICO", 78, 33, 8);
    char b[24];
    if (isnan(datos.temp)) snprintf(b, sizeof b, "--");
    else snprintf(b, sizeof b, "%.0fC", datos.temp);
    textoGrande(L, b, 78, 45, 15, 2);
    const char* humor[4] = {"SERENO", "DESPIERTO", "INQUIETO", "FURIOSO"};
    L.texto("HUMOR:", 78, 82, 8);
    L.texto(humor[peor], 120, 82, peor == 3 && fmod(t, 0.6) < 0.3 ? 6 : 15);

    struct {
      const char* et;
      float v, maximo;
      const char* u;
      const float* niveles;
    } filas[4] = {{"CARGA DEL NUCLEO", datos.cpu, 100, "%", NIVELES_CPU},
                  {"MEMORIA", datos.ram, 100, "%", NIVELES_RAM},
                  {"OPTICAS (GPU)", datos.gpuTemp, 100, "C", NIVELES_GPU_TEMP},
                  {"ARCHIVOS (DISCO)", datos.disco, 100, "%", NIVELES_DISCO}};
    for (int i = 0; i < 4; i++) {
      int y = 102 + i * 23;
      int g = gravedad(filas[i].v, filas[i].niveles);
      L.texto(filas[i].et, 6, y, 10);
      if (g < 0) snprintf(b, sizeof b, "SIN DATOS");
      else snprintf(b, sizeof b, "%s%.0f%s", g >= 2 ? "! " : "", filas[i].v, filas[i].u);
      L.texto(b, 234, y, g >= 2 ? 15 : 12, false, 2);
      barra(L, 6, y + 11, 228, 7, g < 0 ? 0 : filas[i].v / filas[i].maximo, g);
    }
  }

  void curva(Lienzo& L, const float* h, int x0, int y0, int w, int alto, uint8_t v, bool punteada) {
    int px = -1, py = -1;
    for (int i = 0; i < N_HIST; i++) {
      if (isnan(h[i])) { px = -1; continue; }
      int x = x0 + i * (w - 1) / (N_HIST - 1);
      int y = y0 + alto - 1 - (int)(limitar(h[i], 0, 100) / 100 * (alto - 1));
      if (px >= 0 && (!punteada || (i & 1))) L.linea(px, py, x, y, v);
      px = x;
      py = y;
    }
  }

  void dibujarRegistroTermico(Lienzo& L) {
    titulo(L, "REGISTRO DE LOS ULTIMOS 2 MIN");
    const int x0 = 26, y0 = 34, w = 208, h = 120;
    L.marco(x0 - 1, y0 - 1, w + 2, h + 2, 6);
    for (int k = 1; k < 4; k++) L.punteada(x0, x0 + w - 1, y0 + h * k / 4, 3, 3);
    for (int k = 1; k < 6; k++)
      for (int y = y0; y < y0 + h; y += 3) L.p(x0 + w * k / 6, y, 3);
    L.texto("100", x0 - 3, y0 - 1, 8, false, 2);
    L.texto("50", x0 - 3, y0 + h / 2 - 4, 8, false, 2);
    L.texto("0", x0 - 3, y0 + h - 8, 8, false, 2);
    curva(L, histTemp, x0, y0, w, h, 8, true);
    curva(L, histCpu, x0, y0, w, h, 15, false);
    L.rect(6, 162, 12, 2, 15);
    L.texto("CARGA %", 22, 158, 12);
    L.punteada(110, 122, 162, 8, 2);
    L.texto("NUCLEO C", 126, 158, 12);
    float mx = 0, suma = 0;
    int n = 0;
    for (float v : histCpu)
      if (!isnan(v)) { mx = v > mx ? v : mx; suma += v; n++; }
    char b[40];
    if (n) snprintf(b, sizeof b, "MAX %.0f%%   PROMEDIO %.0f%%", mx, suma / n);
    else snprintf(b, sizeof b, "REUNIENDO DATOS...");
    L.texto(b, 6, 174, 10);
  }

  void formatoRed(float kb, char* b, int n) {
    if (isnan(kb)) snprintf(b, n, "--");
    else if (kb >= 1024) snprintf(b, n, "%.1f MB/S", kb / 1024);
    else snprintf(b, n, "%.0f KB/S", kb);
  }

  void dibujarNoosfera(Lienzo& L) {
    titulo(L, "NOOSFERA Y SISTEMA");
    char b[32];
    L.texto("TRANSMISION", 6, 34, 8);
    formatoRed(datos.subida, b, sizeof b);
    textoGrande(L, b, 6, 45, 15, 1);
    L.texto("RECEPCION", 6, 66, 8);
    formatoRed(datos.bajada, b, sizeof b);
    textoGrande(L, b, 6, 77, 15, 1);
    float giro = (float)fmod(t * (0.4 + (isnan(datos.cpu) ? 0 : datos.cpu) / 30.0), 6.2831853);
    engranaje(L, 192, 66, 24, giro, 12);
    float mx = 1;
    for (float v : histRed)
      if (!isnan(v) && v > mx) mx = v;
    L.texto("ACTIVIDAD DE RECEPCION", 6, 100, 8);
    for (int i = 0; i < N_HIST; i++) {
      int x = 6 + i * 228 / N_HIST;
      int alto = isnan(histRed[i]) ? 0 : (int)(histRed[i] / mx * 24);
      L.rect(x, 136 - alto, 1, alto, 12);
      L.p(x, 137, 4);
    }
    int y = 145;
    const char* et[3] = {"PROCESOS ACTIVOS", "VIGILIA", "CARGA DE OPTICAS"};
    for (int i = 0; i < 3; i++, y += 12) {
      L.texto(et[i], 6, y, 10);
      if (i == 0) { if (datos.procesos >= 0) snprintf(b, sizeof b, "%d", datos.procesos); else snprintf(b, sizeof b, "--"); }
      else if (i == 1) { if (!isnan(datos.vigilia)) snprintf(b, sizeof b, "%dH %02dM", (int)datos.vigilia, (int)(fmod(datos.vigilia, 1.0) * 60)); else snprintf(b, sizeof b, "--"); }
      else { if (!isnan(datos.gpuUso)) snprintf(b, sizeof b, "%.0f%%", datos.gpuUso); else snprintf(b, sizeof b, "--"); }
      L.texto(b, 234, y, 15, false, 2);
    }
  }

  void dibujarSinEnlace(Lienzo& L) {
    int lente = letargo ? 6 : 7 + (int)(5 * brilloOjo());
    if (datos.hora >= 0) {
      L.sprite(CRANEO, 0, 32, 10, 30, 2, letargo ? -5 : -2, lente);
      char b[24];
      bool puntos = datos.segundo < 0 || (datos.segundo & 1) == 0;
      snprintf(b, sizeof b, puntos ? "%02d:%02d" : "%02d %02d", datos.hora % 100, datos.minuto % 100);
      textoGrande(L, b, 156, 40, letargo ? 9 : 15, 3, 1);
      if (datos.dia > 0 && datos.mes > 0) snprintf(b, sizeof b, "DIA %02d/%02d", datos.dia % 100, datos.mes % 100);
      else snprintf(b, sizeof b, "HORA TERRANA");
      L.texto(b, 156, 92, letargo ? 5 : 9, false, 1);
    } else {
      L.sprite(CRANEO, 0, 32, 75, 24, 3, letargo ? -5 : -2, lente);
    }
    bool titila = fmod(t, 1.2) < 0.8;
    L.texto(letargo ? "-- LETARGO --" : "SIN ENLACE NOOSFERICO", 120, 126, titila ? 15 : 8, false, 1);
    int puntos = (int)fmod(t * 2, 4.0);
    char b[48] = "ESPERANDO AL COGITADOR";
    for (int i = 0; i < puntos; i++) strcat(b, ".");
    L.texto(b, 120, 140, 9, false, 1);
    bool ayuda = fmod(t, 8.0) < 4.0;
    L.texto(ayuda ? "EJECUTA enviar_datos.py EN LA PC" : "O ESCRIBI !demo EN EL MONITOR SERIE", 120, 162, 5, false, 1);
    if (rng.prob(0.3f)) {
      int y = 120 + rng.indice(60);
      for (int x = 0; x < ANCHO; x += 1 + rng.indice(3)) L.maximo(x, y, (uint8_t)(1 + rng.indice(3)));
    }
  }

  void dibujarRegistro(Lienzo& L) {
    L.linea(0, 196, ANCHO - 1, 196, 6);
    int desde = nLineas > 4 ? nLineas - 4 : 0;
    for (int k = desde, fila = 0; k < nLineas; k++, fila++) {
      const char* s = lineas[k % 4];
      int y = 199 + fila * 10;
      bool ultima = k == nLineas - 1;
      char buf[44] = "> ";
      int n = ultima ? (int)escritos : 99;
      strncat(buf, s, n < 38 ? n : 38);
      bool urgente = s[0] == '!';
      L.texto(buf, 3, y, ultima ? 15 : (uint8_t)(6 + fila * 2), false, 0);
      if (ultima) {
        int x = 3 + largoTexto(buf) * FUENTE_CHICA_W;
        if (fmod(t, 0.6) < 0.35) L.rect(x + 1, y, 5, 8, urgente ? 15 : 12);
      }
    }
  }

  void dibujarArranque(Lienzo& L) {
    float tt = (float)t;
    char titulo_[32];
    snprintf(titulo_, sizeof titulo_, "+++ %s +++", nombre_);
    L.texto(titulo_, 6, 6, 15);
    int y = 22;
    for (int i = 0; i < N_ARRANQUE; i++) {
      float inicio = 0.6f + i * 0.75f;
      if (tt < inicio) break;
      char buf[44];
      int n = (int)((tt - inicio) * 40);
      snprintf(buf, sizeof buf, "> %.*s", n, LINEAS_ARRANQUE[i]);
      L.texto(buf, 6, y, 12);
      y += 11;
    }
    float inicioBarra = 0.6f + N_ARRANQUE * 0.75f;
    if (tt > inicioBarra) {
      float k = limitar((tt - inicioBarra) / 1.2f, 0, 1);
      L.marco(6, y + 4, 228, 10, 8);
      L.rect(8, y + 6, (int)(224 * k), 6, 13);
      char b[16];
      snprintf(b, sizeof b, "%3d%%", (int)(k * 100));
      L.texto(b, 234, y + 17, 10, false, 2);
    }
    float aparece = limitar((tt - 1.0f) / 4.0f, 0, 1);
    if (aparece > 0) L.sprite(CRANEO, 0, 32, 75, 128, 3, (int)(-15 + 15 * aparece), 8 + (int)(6 * aparece));
    if (tt > inicioBarra + 1.4f) L.texto("ALABADO SEA EL OMNISSIAH", 120, 238 - 9, fmod(t, 0.5) < 0.3 ? 15 : 9, false, 1);
    if (fmod(t, 0.6) < 0.35 && tt < inicioBarra) L.rect(6, y + 1, 5, 8, 12);
  }
};
