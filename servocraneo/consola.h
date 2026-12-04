// CONSOLA: pantalla de fósforo verde de 240x240 con 16 niveles de brillo,
// texto en fuente de terminal, dibujos, y efectos de tubo CRT al enviar.
// C++ puro (sin Arduino) para poder probarlo también en la PC.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "fuentes.h"

static const int ANCHO = 240, ALTO = 240;

// Servo-cráneo 30x32 (diseño original). Cada carácter es un nivel de brillo 0..F; "." transparente.
// La lente del ojo aumético son los niveles E y F (se animan). Filas 0-21: cráneo, 22-31: mandíbula.
static const char* const CRANEO[32] = {
    ".........338888866633.........",
    ".......3388888885866633.......",
    "......388BB888865555566333....",
    ".....388BBB8866655E55555553...",
    "....388BBB88866655555555553...",
    "...388BB8888886665555555E553..",
    "..388BB888888866655555555553..",
    "..388BB888888866655555555553..",
    ".388888888888886655E555555563.",
    ".388888888888866644444555E553.",
    ".3888888000888886660004444443.",
    ".3888800AAA008888000000086663.",
    ".388800AEEEA00880000000006663.",
    ".38880AEFFEEA0880000000006663.",
    ".38880AEEEEEA0880000000006663.",
    "..38800AEEEA0086000000000663..",
    "..388800AAA00888800000006663..",
    "...388880008880008800086663...",
    "....3888888888000888886663....",
    ".....38888888880888886663.....",
    ".....38888888880888886663.....",
    ".....38888888888888886663.....",
    ".....3888C3C3C3C3C3C36663.....",
    ".....3888C3C3C3C3C3C36663.....",
    ".....38888C3C3C3C3C386663.....",
    "......338888888888866633......",
    ".......3888888888886663.......",
    ".......3865555555555663.......",
    "........33515151515533........",
    ".........351515151553.........",
    ".........355555555553.........",
    "..........3333333333..........",
};

// Convierte UTF-8 a ASCII de terminal (á -> A, ñ -> N, etc.)
inline int siguienteCaracter(const char*& s) {
  const uint8_t* u = (const uint8_t*)s;
  if (u[0] < 0x80) {
    s += 1;
    return u[0];
  }
  if ((u[0] & 0xE0) == 0xC0 && u[1]) {
    int cp = ((u[0] & 0x1F) << 6) | (u[1] & 0x3F);
    s += 2;
    switch (cp) {
      case 0xE1: case 0xC1: return 'A';
      case 0xE9: case 0xC9: return 'E';
      case 0xED: case 0xCD: return 'I';
      case 0xF3: case 0xD3: return 'O';
      case 0xFA: case 0xDA: case 0xFC: case 0xDC: return 'U';
      case 0xF1: case 0xD1: return 'N';
      case 0xB0: return 'o';
      case 0xA1: return '!';
      case 0xBF: return '?';
    }
    return '?';
  }
  s += ((u[0] & 0xF0) == 0xE0) ? 3 : 4;
  return '?';
}

inline int largoTexto(const char* s) {
  int n = 0;
  while (*s) {
    siguienteCaracter(s);
    n++;
  }
  return n;
}

struct Lienzo {
  uint8_t px[ANCHO * ALTO];  // nivel de brillo 0..15

  void limpiar(uint8_t v = 0) { memset(px, v, sizeof px); }
  inline void p(int x, int y, uint8_t v) {
    if ((unsigned)x < (unsigned)ANCHO && (unsigned)y < (unsigned)ALTO) px[y * ANCHO + x] = v;
  }
  inline void maximo(int x, int y, uint8_t v) {
    if ((unsigned)x < (unsigned)ANCHO && (unsigned)y < (unsigned)ALTO && px[y * ANCHO + x] < v) px[y * ANCHO + x] = v;
  }
  void rect(int x, int y, int w, int h, uint8_t v) {
    for (int j = y; j < y + h; j++)
      for (int i = x; i < x + w; i++) p(i, j, v);
  }
  void marco(int x, int y, int w, int h, uint8_t v) {
    for (int i = x; i < x + w; i++) { p(i, y, v); p(i, y + h - 1, v); }
    for (int j = y; j < y + h; j++) { p(x, j, v); p(x + w - 1, j, v); }
  }
  void punteada(int x0, int x1, int y, uint8_t v, int paso = 2) {
    for (int x = x0; x <= x1; x += paso) p(x, y, v);
  }
  void linea(int x0, int y0, int x1, int y1, uint8_t v) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, err = dx + dy;
    while (true) {
      maximo(x0, y0, v);
      if (x0 == x1 && y0 == y1) break;
      int e2 = 2 * err;
      if (e2 >= dy) { err += dy; x0 += sx; }
      if (e2 <= dx) { err += dx; y0 += sy; }
    }
  }
  // Texto. alinear: 0 izquierda, 1 centro, 2 derecha. fondo < 0 = transparente. Devuelve el ancho.
  int texto(const char* s, int x, int y, uint8_t v, bool grande = false, int alinear = 0, int fondo = -1) {
    const int W = grande ? FUENTE_GRANDE_W : FUENTE_CHICA_W, H = grande ? FUENTE_GRANDE_H : FUENTE_CHICA_H;
    int ancho = largoTexto(s) * W;
    if (alinear == 1) x -= ancho / 2;
    if (alinear == 2) x -= ancho;
    if (fondo >= 0) rect(x - 1, y, ancho + 2, H, (uint8_t)fondo);
    while (*s) {
      int c = siguienteCaracter(s);
      if (c < 32 || c > 126) c = '?';
      for (int j = 0; j < H; j++) {
        uint16_t bits = grande ? FUENTE_GRANDE[c - 32][j] : FUENTE_CHICA[c - 32][j];
        for (int i = 0; i < W; i++)
          if (bits >> (W - 1 - i) & 1) p(x + i, y + j, v);
      }
      x += W;
    }
    return ancho;
  }
  // Sprite de niveles ('0'..'F', '.' transparente), con escala y ajuste de brillo.
  // lente >= 0: los píxeles 'E'/'F' (la lente del ojo) usan ese nivel.
  void sprite(const char* const* filas, int desde, int hasta, int x, int y, int escala, int ajuste = 0, int lente = -1) {
    for (int j = desde; j < hasta; j++)
      for (int i = 0; filas[j][i]; i++) {
        char c = filas[j][i];
        if (c == '.') continue;
        int v = (c <= '9' ? c - '0' : c - 'A' + 10) + ajuste;
        if (lente >= 0 && (c == 'E' || c == 'F')) v = lente + (c == 'F');
        v = v < 0 ? 0 : (v > 15 ? 15 : v);
        rect(x + i * escala, y + (j - desde) * escala, escala, escala, (uint8_t)v);
      }
  }
};

// Se aplican al convertir cada fila a color: no gastan memoria extra.
struct EfectosCRT {
  float brillo = 1.0f;
  float parpadeo = 1.0f;
  float banda = 0;
  int8_t corrimiento[ALTO];
  uint8_t tono = 0;          // color del fósforo: 0 verde · 1 azul · 2 morado · 3 rojo
  bool bgr = false;          // pantallas que traen el rojo y el azul cambiados (comando !bgr)
  EfectosCRT() { memset(corrimiento, 0, sizeof corrimiento); }
};

// Color del fósforo según nivel (0..15) y tono (0 verde · 1 azul · 2 morado · 3 rojo), en 0..255 por canal
inline void colorFosforo(int nivel, int tono, float& r, float& g, float& b) {
  static const float TONOS[4][3] = {{60, 255, 110}, {70, 150, 255}, {185, 90, 255}, {255, 55, 45}};
  float k = powf(nivel / 15.0f, 1.35f);
  r = TONOS[tono][0] * k;
  g = TONOS[tono][1] * k;
  b = TONOS[tono][2] * k;
  if (nivel == 15) { r += (255 - r) * 0.3f; g += (255 - g) * 0.3f; b += (255 - b) * 0.3f; }  // el máximo tira a blanco
  r += 3; g += 9; b += 5;  // el negro de un CRT nunca es negro del todo
}

inline uint16_t rgb565(float r, float g, float b) {
  int R = r > 255 ? 255 : (int)r, G = g > 255 ? 255 : (int)g, B = b > 255 ? 255 : (int)b;
  return (uint16_t)(((R & 0xF8) << 8) | ((G & 0xFC) << 3) | (B >> 3));
}

// Convierte una fila del lienzo a RGB565 con barrido, viñeta, franja y corrimiento
inline void filaCRT(const Lienzo& L, int y, const EfectosCRT& e, uint16_t* salida) {
  static float base[4][16][3];
  static bool listo = false;
  if (!listo) {
    for (int a = 0; a < 4; a++)
      for (int n = 0; n < 16; n++) colorFosforo(n, a, base[a][n][0], base[a][n][1], base[a][n][2]);
    listo = true;
  }
  const int A = e.tono & 3;
  const int R = e.bgr ? 2 : 0, B = e.bgr ? 0 : 2;
  float f = e.brillo * e.parpadeo * ((y & 1) ? 0.62f : 1.0f);  // líneas de barrido
  float d = fabsf(y - e.banda);
  if (d < 14) f *= 1.0f + 0.22f * (1 - d / 14);
  // viñeta: 4 anillos; calculamos dónde empieza cada uno en esta fila
  static const float radios[4] = {0.62f, 0.86f, 1.12f, 1.45f};
  static const float atenuar[5] = {1.0f, 0.88f, 0.7f, 0.5f, 0.32f};
  const float c = 119.5f, R2 = 120.0f * 120.0f, dy2 = (y - c) * (y - c);
  int limite[4];
  for (int k = 0; k < 4; k++) {
    float q = radios[k] * R2 - dy2;
    limite[k] = q > 0 ? (int)sqrtf(q) : -1;
  }
  uint16_t pal[5][16];
  for (int k = 0; k < 5; k++)
    for (int n = 0; n < 16; n++) {
      float m = f * atenuar[k];
      pal[k][n] = rgb565(base[A][n][R] * m, base[A][n][1] * m, base[A][n][B] * m);
    }
  const uint8_t* fila = &L.px[y * ANCHO];
  int corr = e.corrimiento[y];
  for (int x = 0; x < ANCHO; x++) {
    int dx = abs((int)(x - c));
    int anillo = 4;
    for (int k = 0; k < 4; k++)
      if (dx <= limite[k]) { anillo = k; break; }
    int xs = x - corr;
    uint8_t n = (xs >= 0 && xs < ANCHO) ? fila[xs] : 0;
    salida[x] = pal[anillo][n];
  }
}
