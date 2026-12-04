// EXTRAS: LED RGB de la placa (indicador de estado), modo demostración,
// reloj, y lo opcional para más adelante (LED del ojo, linterna, UV).
#pragma once
#include <Arduino.h>

#include "config.h"
#include "interfaz.h"

// el color del esfuerzo de la PC, igual que la pantalla: verde = bien · azul = apenas un esfuerzo ·
// morado = esfuerzo moderado · rojo que titila = crítico.  ámbar tenue = sin enlace · blanco = arrancando
class LedEstado {
 public:
  void actualizar(const Cogitador& c) {
    if (PIN_LED_RGB < 0) return;
    uint32_t ahora = millis();
    if (ahora - ultimoMs < 40) return;
    ultimoMs = ahora;
    float k = c.brilloOjo();
    float r = 0, g = 0, b = 0;
    if (c.enLetargo()) { r = 0.04f; g = 0.02f; }
    else if (c.modo() == 0) { r = g = b = 0.5f * k; }
    else if (c.modo() == 2) { r = 0.5f * k; g = 0.2f * k; }
    else {
      switch (c.nivelMaximo()) {
        case 3: r = fmod(c.tiempo(), 0.5) < 0.25 ? 1.0f : 0.1f; break;
        case 2: r = 0.55f * k; b = 1.0f * k; break;
        case 1: g = 0.25f * k; b = 1.0f * k; break;
        default: g = 0.8f * k; b = 0.1f * k;
      }
    }
    poner((uint8_t)(r * BRILLO_LED_RGB), (uint8_t)(g * BRILLO_LED_RGB), (uint8_t)(b * BRILLO_LED_RGB));
  }

  void poner(uint8_t r, uint8_t g, uint8_t b) {
    if (PIN_LED_RGB < 0 || (r == r0 && g == g0 && b == b0)) return;
    r0 = r; g0 = g; b0 = b;
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
    rgbLedWrite(PIN_LED_RGB, r, g, b);
#else
    neopixelWrite(PIN_LED_RGB, r, g, b);
#endif
  }

 private:
  uint32_t ultimoMs = 0;
  int r0 = -1, g0 = -1, b0 = -1;
};

class Salida {  // linterna o UV: prendido/apagado. pin < 0 = no está instalada
 public:
  explicit Salida(int pin) : pin_(pin) {}
  void iniciar() {
    if (pin_ < 0) return;
    pinMode(pin_, OUTPUT);
    digitalWrite(pin_, LOW);
  }
  bool instalada() const { return pin_ >= 0; }
  bool prendida() const { return estado; }
  void poner(bool p) {
    if (pin_ < 0) return;
    estado = p;
    digitalWrite(pin_, p ? HIGH : LOW);
  }

 private:
  int pin_;
  bool estado = false;
};

// Lleva la hora entre dato y dato de la PC (y si se corta el enlace, sigue andando).
struct Reloj {
  int32_t base = -1;  // segundos del día en baseMs
  uint32_t baseMs = 0;
  int dia = -1, mes = -1;

  void ajustar(int h, int m, int s) {
    if (h < 0 || h > 23 || m < 0 || m > 59) return;
    int32_t nuevo = h * 3600 + m * 60 + (s >= 0 && s < 60 ? s : 0);
    int32_t actual = segundos();
    if (actual >= 0 && s < 0) {  // la PC no mandó segundos: corregir solo si se fue más de 90 s
      int32_t d = ((nuevo - actual) % 86400 + 86400 + 43200) % 86400 - 43200;
      if (d > -90 && d < 90) return;
    }
    base = nuevo;
    baseMs = millis();
  }
  int32_t segundos() const {
    if (base < 0) return -1;
    return (int32_t)((base + (millis() - baseMs) / 1000) % 86400);
  }
};

// Inventa datos parecidos a los de una PC, para ver la consola sin el script de la PC.
// Cada minuto simula un rato de carga pesada (del segundo 25 al 40), así se ven también las alertas.
class Demo {
 public:
  bool activa = false;

  void activar(bool a) {
    activa = a;
    t = 0;
    acumulado = 1;
  }

  // true cuando hay datos nuevos (una vez por segundo)
  bool actualizar(float dt, DatosPC& d) {
    if (!activa) return false;
    t += dt;
    acumulado += dt;
    if (acumulado < 1.0f) return false;
    acumulado = 0;
    float ciclo = fmodf(t, 60.0f);
    bool pesado = ciclo > 25 && ciclo < 40;
    float objCpu = pesado ? 99 + azar(-1, 1) : 16 + 12 * sinf(t * 0.21f) + azar(0, 10);
    cpu += (objCpu - cpu) * 0.5f;
    temp += ((36 + cpu * 0.58f) - temp) * 0.25f;
    ram += ((pesado ? 88 : 58 + 6 * sinf(t * 0.05f)) - ram) * 0.08f;
    gpuUso += ((pesado ? 85 : 8 + azar(0, 6)) - gpuUso) * 0.3f;
    gpuTemp += ((34 + gpuUso * 0.5f) - gpuTemp) * 0.1f;
    bajada = fabsf(azar(0, 1) < 0.15f ? azar(800, 6000) : azar(5, 120));
    subida = fabsf(azar(2, 60));
    procesos = 230 + (int)(20 * sinf(t * 0.03f)) + (int)azar(0, 4);

    DatosPC n;
    n.temp = temp;
    n.cpu = limitar(cpu, 0, 100);
    n.ram = ram;
    n.disco = 71;
    n.gpuTemp = gpuTemp;
    n.gpuUso = limitar(gpuUso, 0, 100);
    n.subida = subida;
    n.bajada = bajada;
    n.procesos = procesos;
    n.vigilia = 5.4f + t / 3600;
    n.hora = d.hora;
    n.minuto = d.minuto;
    n.segundo = d.segundo;
    n.dia = d.dia;
    n.mes = d.mes;
    d = n;
    return true;
  }

 private:
  float t = 0, acumulado = 0;
  float cpu = 20, temp = 45, ram = 58, gpuUso = 10, gpuTemp = 40, subida = 10, bajada = 50;
  int procesos = 230;
  uint32_t s = 0x9E3779B9u;
  float azar(float a, float b) {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return a + (b - a) * ((s >> 8) * (1.0f / 16777216.0f));
  }
};
