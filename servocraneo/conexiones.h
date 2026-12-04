// CONEXIONES: los dos puertos USB, los ajustes guardados en la placa,
// WiFi (datos por UDP, hora de internet, nombre en la red y
// actualizaciones por WiFi desde el Arduino IDE).
#pragma once
#include <Arduino.h>
#include <ArduinoOTA.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <stdarg.h>
#include <time.h>

#include "config.h"

// La placa tiene dos USB-C. "COM" (o "UART") pasa por un chip conversor; "USB" va directo al ESP32-S3.
// El programa escucha en los dos, así que funciona en cualquiera (para subir programas, mejor el COM).
#if ARDUINO_USB_CDC_ON_BOOT
// "USB CDC On Boot: Enabled": Serial es el USB directo y Serial0 el COM
#define PUERTO_COM Serial0
#define PUERTO_USB Serial
#define HAY_USB_DIRECTO 1
#elif defined(ARDUINO_USB_MODE) && ARDUINO_USB_MODE
// "USB CDC On Boot: Disabled" (lo recomendado): Serial es el COM y el USB directo se abre aparte
#define PUERTO_COM Serial
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
#include "HWCDC.h"
HWCDC usbDirecto;
#define PUERTO_USB usbDirecto
#else
#define PUERTO_USB USBSerial
#endif
#define HAY_USB_DIRECTO 1
#else
#define PUERTO_COM Serial
#define HAY_USB_DIRECTO 0
#endif

enum Origen { DESDE_COM, DESDE_USB, DESDE_WIFI };
static const char* const NOMBRES_ORIGEN[] = {"USB", "USB", "WIFI"};

// Junta caracteres hasta un fin de línea. Las líneas demasiado largas se descartan enteras.
struct LectorLineas {
  char linea[256];
  int largo = 0;
  bool descartando = false;

  bool agregar(char c) {
    if (c == '\n' || c == '\r') {
      bool lista = largo > 0 && !descartando;
      if (lista) linea[largo] = 0;
      largo = 0;
      descartando = false;
      return lista;
    }
    if (largo < (int)sizeof(linea) - 1) linea[largo++] = c;
    else descartando = true;
    return false;
  }
};

struct Ajustes {
  char ssid[33];
  char clave[65];
  char nombre[20];
  int brillo;
  int rotacion;
  int bgr;  // 1 = la pantalla trae el rojo y el azul cambiados

  void cargar() {
    Preferences p;
    p.begin("servocraneo", false);
    leer(p, "ssid", ssid, sizeof ssid, WIFI_SSID);
    leer(p, "clave", clave, sizeof clave, WIFI_CLAVE);
    leer(p, "nombre", nombre, sizeof nombre, NOMBRE_UNIDAD);
    brillo = constrain(p.getInt("brillo", BRILLO), 5, 255);
    rotacion = p.getInt("rotacion", ROTACION) & 3;
    bgr = p.getInt("bgr", 0) & 1;
    p.end();
  }
  void guardarTexto(const char* clave_, const char* valor) {
    Preferences p;
    p.begin("servocraneo", false);
    p.putString(clave_, valor);
    p.end();
  }
  void guardarEntero(const char* clave_, int valor) {
    Preferences p;
    p.begin("servocraneo", false);
    p.putInt(clave_, valor);
    p.end();
  }
  void borrarTodo() {
    Preferences p;
    p.begin("servocraneo", false);
    p.clear();
    p.end();
  }

 private:
  static void leer(Preferences& p, const char* k, char* destino, size_t n, const char* porDefecto) {
    if (p.isKey(k)) p.getString(k, destino, n);
    else snprintf(destino, n, "%s", porDefecto);
  }
};

class Red {
 public:
  enum Evento { NADA, CONECTADA, PERDIDA };
  // Se llama mientras llega un programa por WiFi (k = 0..1; error = texto si falló)
  void (*alTransferir)(float k, const char* error) = nullptr;

  void iniciar(const char* ssid, const char* clave) {
    if (!ssid[0]) return;
    WiFi.persistent(false);  // las claves las guardamos nosotros (Ajustes)
    WiFi.setHostname(NOMBRE_RED);
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(ssid, clave);
    if (!horaPedida) {
      configTzTime(ZONA_HORARIA, "pool.ntp.org", "time.google.com");
      horaPedida = true;
    }
    activa = true;
  }

  void cambiar(const char* ssid, const char* clave) {
    if (activa) WiFi.disconnect();
    conectada = false;
    if (ssid[0]) iniciar(ssid, clave);
  }

  void apagar() {
    if (!activa) return;
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    activa = conectada = false;
  }

  bool estaActiva() const { return activa; }
  bool estaConectada() const { return conectada; }
  String ip() const { return conectada ? WiFi.localIP().toString() : String("-"); }
  int senial() const { return conectada ? (int)WiFi.RSSI() : 0; }

  // Hora de internet (si ya llegó). No espera (getLocalTime() demora 10 ms cuando todavía no hay hora).
  bool hora(struct tm& t) const {
    if (!horaPedida) return false;
    time_t ahora = time(nullptr);
    if (ahora < 1700000000) return false;
    localtime_r(&ahora, &t);
    return true;
  }

  Evento actualizar() {
    if (!activa) return NADA;
    bool ahora = WiFi.status() == WL_CONNECTED;
    Evento ev = NADA;
    if (ahora && !conectada) {
      ev = CONECTADA;
      if (!servicios) iniciarServicios();
    } else if (!ahora && conectada) {
      ev = PERDIDA;
    }
    conectada = ahora;
    if (servicios) ArduinoOTA.handle();
    return ev;
  }

  // Lee un paquete UDP (puede traer varias líneas). Devuelve el largo o 0.
  int recibir(char* buf, int n) {
    if (!servicios) return 0;
    if (udp.parsePacket() <= 0) return 0;
    int len = udp.read((uint8_t*)buf, n - 1);
    if (len <= 0) return 0;
    buf[len] = 0;
    ipRemota = udp.remoteIP();
    puertoRemoto = udp.remotePort();
    return len;
  }

  void responder(const char* texto) {
    if (!servicios || puertoRemoto == 0) return;
    udp.beginPacket(ipRemota, puertoRemoto);
    udp.write((const uint8_t*)"@ ", 2);
    udp.write((const uint8_t*)texto, strlen(texto));
    udp.write((const uint8_t*)"\n", 1);
    udp.endPacket();
  }

 private:
  WiFiUDP udp;
  IPAddress ipRemota;
  uint16_t puertoRemoto = 0;
  bool activa = false, conectada = false, servicios = false, horaPedida = false;
  int ultimoPct = -1;

  void iniciarServicios() {
    udp.begin(PUERTO_UDP);
    // Actualizar el programa por WiFi: en el Arduino IDE aparece como puerto de red "servocraneo"
    ArduinoOTA.setHostname(NOMBRE_RED);
    if (strlen(CLAVE_OTA) > 0) ArduinoOTA.setPassword(CLAVE_OTA);
    ArduinoOTA.onStart([this]() {
      ultimoPct = -1;
      if (alTransferir) alTransferir(0, nullptr);
    });
    ArduinoOTA.onProgress([this](unsigned int hecho, unsigned int total) {
      int pct = total ? (int)(100ULL * hecho / total) : 0;
      if (pct != ultimoPct && (pct % 2 == 0 || pct == 100)) {
        ultimoPct = pct;
        if (alTransferir) alTransferir(pct / 100.0f, nullptr);
      }
    });
    ArduinoOTA.onError([this](ota_error_t e) {
      const char* que = e == OTA_AUTH_ERROR ? "CLAVE OTA INCORRECTA" : e == OTA_BEGIN_ERROR ? "NO HAY LUGAR PARA EL PROGRAMA"
                      : e == OTA_CONNECT_ERROR ? "FALLO LA CONEXION" : e == OTA_RECEIVE_ERROR ? "SE CORTO LA TRANSFERENCIA"
                      : "FALLO AL TERMINAR";
      if (alTransferir) alTransferir(0, que);
      delay(2500);
    });
    ArduinoOTA.begin();
    MDNS.addService("servocraneo", "udp", PUERTO_UDP);
    servicios = true;
  }
};
