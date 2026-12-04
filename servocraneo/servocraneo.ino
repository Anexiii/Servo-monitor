// SERVO-CRÁNEO v2 — consola de cogitador en fósforo verde
// ESP32-S3 DevKitC-1 N16R8 + pantalla ST7789 1.3" 240x240 (sin pin CS)
// Muestra las estadísticas de tu PC (las manda pc/enviar_datos.py).
// Cómo subirlo: ver COMO_SUBIRLO.md. En corto:
// Librería: LovyanGFX · Placa: "ESP32S3 Dev Module" · Flash Size: 16MB
// PSRAM: "OPI PSRAM" · USB CDC On Boot: "Disabled" · Partition: "16M Flash (3MB APP/9.9MB FATFS)"
// Para probar sin la PC: abrí el monitor serie (115200, "Nueva línea") y escribí  !demo
// Para ver todos los comandos escribí  ?
#include <Arduino.h>
#include <esp_system.h>

#include "config.h"
#include "conexiones.h"
#include "extras.h"
#include "interfaz.h"
#include "pantalla.h"

#define VERSION_FW "2.0"

LGFX lcd;
Lienzo lienzo;
Cogitador* cogitador = nullptr;
Ajustes ajustes;
Red red;
Demo demo;
Reloj reloj;
LedEstado ledEstado;
Salida linterna(PIN_LINTERNA), luzUV(PIN_UV);
LectorLineas lectorCom;
#if HAY_USB_DIRECTO
LectorLineas lectorUsb;
#endif

DatosPC datos;
uint32_t ultimoDatoMs = 0;
Origen fuenteDatos = DESDE_COM;
bool estabaConectado = false;
float brilloActual = -1;
int brilloEnviado = -1;
int cuadrosPorSegundo = 0;

// Todo lo que contesta la placa empieza con "@ " (así el script de la PC lo distingue).
void responder(Origen o, const char* fmt, ...) {
  char b[200];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(b, sizeof b, fmt, ap);
  va_end(ap);
  if (o == DESDE_WIFI) {
    red.responder(b);
    return;
  }
#if HAY_USB_DIRECTO
  if (o == DESDE_USB) {
    if (PUERTO_USB) {
      PUERTO_USB.print("@ ");
      PUERTO_USB.println(b);
    }
    return;
  }
#endif
  PUERTO_COM.print("@ ");
  PUERTO_COM.println(b);
}

void anunciar(const char* texto) {
  PUERTO_COM.print("@ ");
  PUERTO_COM.println(texto);
#if HAY_USB_DIRECTO
  if (PUERTO_USB) {
    PUERTO_USB.print("@ ");
    PUERTO_USB.println(texto);
  }
#endif
}

void mostrarAyuda(Origen o) {
  static const char* const AYUDA[] = {
      "--- COMANDOS (escribilos en el monitor serie, con 'Nueva linea') ---",
      "!demo            datos inventados para probar sin la PC (otra vez = apagar)",
      "!p   !p1..!p3    pasar de pagina / ir a una pagina",
      "!pausa           frenar o seguir la rotacion de paginas",
      "!b   !b120       ver / cambiar el brillo (5..255). Se guarda",
      "!rot !rot1       ver / girar la imagen (0..3). Se guarda",
      "!colores         carta de colores. Si ROJO se ve azul:  !bgr  (se guarda)",
      "!nombre TEXTO    nombre de arriba a la izquierda (hasta 18 letras). Se guarda",
      "!wifi            estado del WiFi",
      "!wifi Red;Clave  conectar a una red y guardarla   (!wifi- = olvidarla)",
      "!l  !u           linterna / luz UV (si estan instaladas, ver config.h)",
      "!info            diagnostico   !reiniciar   !fabrica (borra lo guardado)",
      "Datos de la PC:  T=65;C=40;R=70;D=80;G=60;U=55;S=12;B=900;P=214;V=5.4;H=23:10:05;F=30/11",
  };
  for (const char* l : AYUDA) responder(o, "%s", l);
}

// Carta de colores (!colores): tres franjas con el nombre del color que tienen que tener.
// Si la de arriba ("ROJO") se ve azul, la pantalla trae el rojo y el azul cambiados: se arregla con !bgr.
uint32_t cartaHastaMs = 0;

void mostrarCarta() {
  static const char* const NOMBRES[3] = {"ROJO", "VERDE", "AZUL"};
  static const uint8_t COLORES[3][3] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}};
  lcd.startWrite();
  for (int i = 0; i < 3; i++) {
    uint8_t r = COLORES[i][0], g = COLORES[i][1], b = COLORES[i][2];
    if (ajustes.bgr) { uint8_t c = r; r = b; b = c; }
    lcd.fillRect(0, i * 80, ANCHO, 80, lcd.color565(r, g, b));
    lcd.setTextColor(lcd.color565(255, 255, 255));
    lcd.setTextSize(3);
    lcd.drawString(NOMBRES[i], (ANCHO - (int)strlen(NOMBRES[i]) * 18) / 2, i * 80 + 28);
  }
  lcd.endWrite();
  cartaHastaMs = millis() + 15000;
}

// Se convierte de a bloques de filas (con barrido, viñeta y tinte) y se manda por DMA
// usando dos memorias que se alternan: mientras una se envía, se prepara la otra.
static const int FILAS_BLOQUE = 12;
static uint16_t bloques[2][ANCHO * FILAS_BLOQUE];

void mostrar(const EfectosCRT& efectos) {
  lcd.startWrite();
  int cual = 0;
  for (int y0 = 0; y0 < ALTO; y0 += FILAS_BLOQUE) {
    uint16_t* b = bloques[cual];
    for (int j = 0; j < FILAS_BLOQUE; j++) filaCRT(lienzo, y0 + j, efectos, b + j * ANCHO);
    for (int i = 0; i < ANCHO * FILAS_BLOQUE; i++) b[i] = (uint16_t)((b[i] >> 8) | (b[i] << 8));  // orden de bytes de la pantalla
    lcd.pushImageDMA(0, y0, ANCHO, FILAS_BLOQUE, (const lgfx::swap565_t*)b);
    cual ^= 1;
  }
  lcd.waitDMA();
  lcd.endWrite();
}

void pantallaTransferencia(float k, const char* error) {
  static EfectosCRT limpio;
  limpio.banda = -100;
  limpio.bgr = ajustes.bgr;
  cogitador->dibujarTransferencia(lienzo, k, error);
  lcd.setBrightness(ajustes.brillo);
  mostrar(limpio);
  ledEstado.poner(0, (uint8_t)(BRILLO_LED_RGB * k), BRILLO_LED_RGB);
}

bool esDeNoche(int h) {
  if (HORA_NOCHE_DESDE < 0 || h < 0) return false;
  if (HORA_NOCHE_DESDE > HORA_NOCHE_HASTA) return h >= HORA_NOCHE_DESDE || h < HORA_NOCHE_HASTA;
  return h >= HORA_NOCHE_DESDE && h < HORA_NOCHE_HASTA;
}

void actualizarBrillo(float dt) {
  float objetivo = ajustes.brillo;
  if (esDeNoche(datos.hora)) objetivo = min(objetivo, (float)BRILLO_NOCHE);
  if (cogitador->enLetargo()) objetivo = min(objetivo, (float)BRILLO_LETARGO);
  if (brilloActual < 0) brilloActual = objetivo;
  brilloActual += (objetivo - brilloActual) * limitar(dt * 1.5f, 0, 1);
  int v = (int)(brilloActual + 0.5f);
  if (v != brilloEnviado) {
    lcd.setBrightness(v);
    brilloEnviado = v;
  }
}

// Cada línea: T=65;C=40;R=70;D=80;G=60;U=55;S=120;B=900;P=214;V=5.4;H=23:10:05;F=30/11
// T temp CPU · C uso CPU · R RAM · D disco · G temp GPU · U uso GPU
// S subida KB/s · B bajada KB/s · P procesos · V horas encendida · H hora · F fecha
void procesarDatos(char* linea, Origen o) {
  DatosPC nuevo;
  int reconocidos = 0;
  for (char* parte = strtok(linea, ";"); parte; parte = strtok(nullptr, ";")) {
    while (*parte == ' ') parte++;
    char* igual = strchr(parte, '=');
    if (!igual || igual == parte) continue;
    const char* v = igual + 1;
    float f = atof(v);
    reconocidos++;
    switch (toupper((unsigned char)parte[0])) {
      case 'T': nuevo.temp = limitar(f, -40, 150); break;
      case 'C': nuevo.cpu = limitar(f, 0, 100); break;
      case 'R': nuevo.ram = limitar(f, 0, 100); break;
      case 'D': nuevo.disco = limitar(f, 0, 100); break;
      case 'G': nuevo.gpuTemp = limitar(f, -40, 150); break;
      case 'U': nuevo.gpuUso = limitar(f, 0, 100); break;
      case 'S': nuevo.subida = max(f, 0.0f); break;
      case 'B': nuevo.bajada = max(f, 0.0f); break;
      case 'P': nuevo.procesos = max(atoi(v), 0); break;
      case 'V': nuevo.vigilia = max(f, 0.0f); break;
      case 'H': {
        int h = -1, m = -1, s = -1;
        if (sscanf(v, "%d:%d:%d", &h, &m, &s) >= 2) reloj.ajustar(h, m, s);
        break;
      }
      case 'F': {
        int d = -1, me = -1;
        if (sscanf(v, "%d/%d", &d, &me) == 2 && d >= 1 && d <= 31 && me >= 1 && me <= 12) {
          reloj.dia = d;
          reloj.mes = me;
        }
        break;
      }
      default: reconocidos--; break;
    }
  }
  if (!reconocidos) {
    if (o != DESDE_WIFI) responder(o, "No entendi esa linea. Escribi ? para ver los comandos");
    return;
  }
  if (demo.activa) return;  // en modo demo mandan los datos inventados
  nuevo.hora = datos.hora;
  nuevo.minuto = datos.minuto;
  nuevo.segundo = datos.segundo;
  nuevo.dia = datos.dia;
  nuevo.mes = datos.mes;
  datos = nuevo;
  ultimoDatoMs = millis();
  fuenteDatos = o;
  if (!estabaConectado) responder(o, "ENLACE OK: la placa esta recibiendo los datos");
  estabaConectado = true;
}

bool leerEntero(const char* s, int& v) {
  if (!*s) return false;
  char* fin;
  long n = strtol(s, &fin, 10);
  if (fin == s || *fin) return false;
  v = (int)n;
  return true;
}

void comandoWifi(const char* arg, Origen o) {
  if (!arg[0]) {
    if (!ajustes.ssid[0]) responder(o, "WIFI: sin configurar. Usa  !wifi MiRed;MiClave");
    else if (red.estaConectada())
      responder(o, "WIFI: conectado a \"%s\"  IP %s  senial %d dBm  (%s.local)", ajustes.ssid, red.ip().c_str(), red.senial(), NOMBRE_RED);
    else responder(o, "WIFI: intentando conectar a \"%s\"...", ajustes.ssid);
    return;
  }
  if (o == DESDE_WIFI) {
    responder(o, "Por seguridad el WiFi solo se cambia por USB");
    return;
  }
  if (strcmp(arg, "-") == 0) {
    ajustes.ssid[0] = ajustes.clave[0] = 0;
    ajustes.guardarTexto("ssid", "");
    ajustes.guardarTexto("clave", "");
    red.apagar();
    responder(o, "WIFI: red olvidada y WiFi apagado");
    cogitador->registrar("NOOSFERA DESCONECTADA");
    return;
  }
  const char* pc = strchr(arg, ';');
  size_t largoSsid = pc ? (size_t)(pc - arg) : strlen(arg);
  if (largoSsid == 0 || largoSsid > 32) {
    responder(o, "WIFI: el nombre de la red tiene que tener entre 1 y 32 letras");
    return;
  }
  const char* clave = pc ? pc + 1 : "";
  if (strlen(clave) > 63 || (clave[0] && strlen(clave) < 8)) {
    responder(o, "WIFI: la clave tiene que tener entre 8 y 63 letras (o nada si la red es abierta)");
    return;
  }
  memcpy(ajustes.ssid, arg, largoSsid);
  ajustes.ssid[largoSsid] = 0;
  snprintf(ajustes.clave, sizeof ajustes.clave, "%s", clave);
  ajustes.guardarTexto("ssid", ajustes.ssid);
  ajustes.guardarTexto("clave", ajustes.clave);
  red.cambiar(ajustes.ssid, ajustes.clave);
  responder(o, "WIFI: guardado. Conectando a \"%s\"... (te aviso la IP cuando conecte)", ajustes.ssid);
  cogitador->registrar("SINTONIZANDO NOOSFERA...");
}

void comandoInfo(Origen o) {
  responder(o, "SERVO-CRANEO v" VERSION_FW "  \"%s\"", ajustes.nombre);
#ifdef ESP_ARDUINO_VERSION_STR
  responder(o, "Nucleo ESP32 para Arduino %s", ESP_ARDUINO_VERSION_STR);
#endif
  responder(o, "Chip %s  rev %d  %d MHz  flash %u MB  PSRAM %u KB", ESP.getChipModel(), (int)ESP.getChipRevision(), (int)ESP.getCpuFreqMHz(),
            (unsigned)(ESP.getFlashChipSize() / (1024 * 1024)), (unsigned)(ESP.getPsramSize() / 1024));
  responder(o, "Memoria libre %u KB  encendida hace %lu s  %d cuadros/s", (unsigned)(ESP.getFreeHeap() / 1024), (unsigned long)(millis() / 1000), cuadrosPorSegundo);
  responder(o, "Brillo %d  rotacion %d  pagina %d/3%s  colores %s", ajustes.brillo, ajustes.rotacion, cogitador->pagina() + 1,
            cogitador->paginasPausadas() ? " (pausada)" : "", ajustes.bgr ? "BGR" : "RGB");
  static const char* const NOMBRES_NIVEL[4] = {"verde", "azul", "morado", "rojo"};
  int nivel = cogitador->nivelMaximo();
  if (nivel >= 0) responder(o, "Esfuerzo: %s", NOMBRES_NIVEL[nivel]);
  if (demo.activa) responder(o, "Datos: MODO DEMO");
  else if (datos.conectado) responder(o, "Datos: por %s, el ultimo hace %lu ms", NOMBRES_ORIGEN[fuenteDatos], (unsigned long)(millis() - ultimoDatoMs));
  else responder(o, "Datos: sin enlace con la PC");
  comandoWifi("", o);
}

void procesarComando(char* linea, Origen o) {
  const char* p = linea + 1;
  char palabra[16];
  int n = 0;
  while (*p && isalpha((unsigned char)*p) && n < 15) palabra[n++] = (char)tolower((unsigned char)*p++);
  palabra[n] = 0;
  while (*p == ' ') p++;
  const char* arg = p;
  int v;

  if (linea[0] == '?' || !strcmp(palabra, "ayuda") || !strcmp(palabra, "h") || (!palabra[0] && !arg[0])) {
    mostrarAyuda(o);
  } else if (!strcmp(palabra, "p")) {
    if (leerEntero(arg, v)) cogitador->irAPagina(v - 1);
    else cogitador->siguientePagina();
    responder(o, "PAGINA %d/3", cogitador->pagina() + 1);
  } else if (!strcmp(palabra, "pausa")) {
    bool p_ = leerEntero(arg, v) ? v != 0 : !cogitador->paginasPausadas();
    cogitador->pausarPaginas(p_);
    responder(o, "%s", p_ ? "Rotacion de paginas en pausa" : "Rotacion de paginas activa");
  } else if (!strcmp(palabra, "b")) {
    if (leerEntero(arg, v)) {
      ajustes.brillo = constrain(v, 5, 255);
      ajustes.guardarEntero("brillo", ajustes.brillo);
      brilloActual = ajustes.brillo;
    }
    responder(o, "BRILLO %d (5..255)", ajustes.brillo);
  } else if (!strcmp(palabra, "rot")) {
    if (leerEntero(arg, v)) {
      ajustes.rotacion = v & 3;
      ajustes.guardarEntero("rotacion", ajustes.rotacion);
      lcd.setRotation(ajustes.rotacion);
    }
    responder(o, "ROTACION %d (0..3)", ajustes.rotacion);
  } else if (!strcmp(palabra, "colores")) {
    mostrarCarta();
    responder(o, "COLORES: arriba ROJO, al medio VERDE, abajo AZUL. Si ROJO se ve azul, escribi !bgr");
  } else if (!strcmp(palabra, "bgr")) {
    ajustes.bgr = leerEntero(arg, v) ? (v != 0) : !ajustes.bgr;
    ajustes.guardarEntero("bgr", ajustes.bgr);
    mostrarCarta();
    responder(o, "COLORES: rojo y azul %s (guardado). Mira la carta otra vez", ajustes.bgr ? "cambiados" : "normales");
  } else if (!strcmp(palabra, "demo")) {
    bool a = leerEntero(arg, v) ? v != 0 : !demo.activa;
    demo.activar(a);
    if (!a) ultimoDatoMs = 0;
    estabaConectado = false;
    cogitador->registrar(a ? "SIMULACRO DE NOOSFERA ACTIVO" : "SIMULACRO TERMINADO");
    responder(o, "%s", a ? "MODO DEMO: datos inventados (escribi !demo otra vez para salir)" : "MODO DEMO apagado");
  } else if (!strcmp(palabra, "l") || !strcmp(palabra, "u")) {
    bool esLinterna = palabra[0] == 'l';
    Salida& s = esLinterna ? linterna : luzUV;
    if (!s.instalada()) {
      responder(o, "%s no instalada: poné su pin en config.h (PIN_%s)", esLinterna ? "Linterna" : "Luz UV", esLinterna ? "LINTERNA" : "UV");
      return;
    }
    s.poner(leerEntero(arg, v) ? v != 0 : !s.prendida());
    cogitador->registrar(esLinterna ? (s.prendida() ? "LUMEN: ENCENDIDO" : "LUMEN: APAGADO")
                                    : (s.prendida() ? "ESPECTRO UV: ACTIVO" : "ESPECTRO UV: INACTIVO"));
    responder(o, "%s %s", esLinterna ? "LINTERNA" : "UV", s.prendida() ? "PRENDIDA" : "APAGADA");
  } else if (!strcmp(palabra, "nombre")) {
    if (arg[0]) {
      snprintf(ajustes.nombre, 19, "%s", arg);
      ajustes.guardarTexto("nombre", ajustes.nombre);
      cogitador->ponerNombre(ajustes.nombre);
    }
    responder(o, "NOMBRE \"%s\"", ajustes.nombre);
  } else if (!strcmp(palabra, "wifi")) {
    comandoWifi(arg, o);
  } else if (!strcmp(palabra, "info")) {
    comandoInfo(o);
  } else if (!strcmp(palabra, "quien")) {  // lo usa la PC para encontrar la placa en la red
    responder(o, "SERVOCRANEO;%s;%s", ajustes.nombre, red.ip().c_str());
  } else if (!strcmp(palabra, "reiniciar") || !strcmp(palabra, "fabrica")) {
    if (o == DESDE_WIFI) {
      responder(o, "Por seguridad eso solo se hace por USB");
      return;
    }
    if (palabra[0] == 'f') ajustes.borrarTodo();
    responder(o, "%s", palabra[0] == 'f' ? "Ajustes borrados. Reiniciando..." : "Reiniciando...");
    delay(300);
    ESP.restart();
  } else {
    responder(o, "No conozco \"%s\". Escribi ? para ver los comandos", linea);
  }
}

void procesarLinea(char* linea, Origen o) {
  while (*linea == ' ' || *linea == '\t') linea++;
  int n = strlen(linea);
  while (n > 0 && (linea[n - 1] == ' ' || linea[n - 1] == '\t')) linea[--n] = 0;
  if (!n || linea[0] == '@') return;  // '@' = respuestas de la placa (por si algo las devuelve como eco)
  if (linea[0] == '!' || linea[0] == '?') procesarComando(linea, o);
  else procesarDatos(linea, o);
}

void leerPuertos() {
  int maximo = 512;  // no más de 512 letras por cuadro, para no trabar la animación
  while (PUERTO_COM.available() && maximo-- > 0)
    if (lectorCom.agregar((char)PUERTO_COM.read())) procesarLinea(lectorCom.linea, DESDE_COM);
#if HAY_USB_DIRECTO
  maximo = 512;
  while (PUERTO_USB.available() && maximo-- > 0)
    if (lectorUsb.agregar((char)PUERTO_USB.read())) procesarLinea(lectorUsb.linea, DESDE_USB);
#endif
}

void leerRed() {
  switch (red.actualizar()) {
    case Red::CONECTADA: {
      char b[48];
      snprintf(b, sizeof b, "NOOSFERA: %s", red.ip().c_str());
      cogitador->registrar(b);
      char aviso[96];
      snprintf(aviso, sizeof aviso, "WIFI conectado: IP %s (%s.local)", red.ip().c_str(), NOMBRE_RED);
      anunciar(aviso);
      break;
    }
    case Red::PERDIDA:
      cogitador->registrar("NOOSFERA PERDIDA");
      anunciar("WIFI desconectado, reintentando...");
      break;
    default: break;
  }
  char buf[512];
  for (int k = 0; k < 4; k++) {
    if (!red.recibir(buf, sizeof buf)) break;
    char* l = buf;
    while (*l) {
      char* fin = l + strcspn(l, "\r\n");
      bool habiaMas = *fin != 0;
      *fin = 0;
      if (*l) procesarLinea(l, DESDE_WIFI);
      if (!habiaMas) break;
      l = fin + 1;
    }
  }
}

void actualizarHora() {
  struct tm t;
  if (red.hora(t)) {
    datos.hora = t.tm_hour;
    datos.minuto = t.tm_min;
    datos.segundo = t.tm_sec;
    datos.dia = t.tm_mday;
    datos.mes = t.tm_mon + 1;
    return;
  }
  int32_t s = reloj.segundos();
  datos.hora = s < 0 ? -1 : s / 3600;
  datos.minuto = s < 0 ? -1 : (s / 60) % 60;
  datos.segundo = s < 0 ? -1 : s % 60;
  datos.dia = reloj.dia;
  datos.mes = reloj.mes;
}

void avisarReinicio() {
  switch (esp_reset_reason()) {
    case ESP_RST_BROWNOUT:
      cogitador->registrar("!! REINICIO POR TENSION BAJA !!");
      anunciar("Se reinicio por tension baja: proba otro cable o puerto USB");
      break;
    case ESP_RST_PANIC:
      cogitador->registrar("!! REINICIO POR FALLA !!");
      anunciar("Se reinicio por una falla del programa");
      break;
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:
      cogitador->registrar("!! REINICIO POR WATCHDOG !!");
      anunciar("Se reinicio porque el programa se trabo (watchdog)");
      break;
    default: break;
  }
}

void setup() {
  PUERTO_COM.begin(115200);
#if HAY_USB_DIRECTO
  PUERTO_USB.begin(115200);
  PUERTO_USB.setTxTimeoutMs(0);  // si nadie lee el USB directo, no esperar
#endif
  ajustes.cargar();

  lcd.init();
  lcd.setRotation(ajustes.rotacion);
  lcd.setBrightness(ajustes.brillo);
  lcd.fillScreen(TFT_BLACK);
  if (PIN_LED_OJO >= 0) pinMode(PIN_LED_OJO, OUTPUT);
  linterna.iniciar();
  luzUV.iniciar();

  cogitador = new Cogitador(esp_random());
  cogitador->ponerNombre(ajustes.nombre);
  red.alTransferir = pantallaTransferencia;
  red.iniciar(ajustes.ssid, ajustes.clave);  // no espera: se conecta mientras arranca

  anunciar("SERVO-CRANEO v" VERSION_FW " listo. Escribi ? para ver los comandos, o !demo para probar sin la PC");
  if (ajustes.ssid[0]) {
    char b[64];
    snprintf(b, sizeof b, "Conectando al WiFi \"%s\"...", ajustes.ssid);
    anunciar(b);
  }
  avisarReinicio();
}

void loop() {
  static uint32_t anterior = micros();
  static uint32_t inicioCuenta = millis();
  static int cuadros = 0;
  uint32_t ahoraUs = micros();
  float dt = (ahoraUs - anterior) / 1e6f;
  if (dt > 0.1f) dt = 0.1f;
  anterior = ahoraUs;

  leerPuertos();
  leerRed();
  if (demo.actualizar(dt, datos)) {
    ultimoDatoMs = millis();
    fuenteDatos = DESDE_COM;
  }
  actualizarHora();
  datos.conectado = ultimoDatoMs > 0 && millis() - ultimoDatoMs < SEGUNDOS_SIN_DATOS * 1000;
  if (!datos.conectado && estabaConectado) estabaConectado = false;
  cogitador->ponerEtiqueta(demo.activa ? "DEMO" : datos.conectado ? NOMBRES_ORIGEN[fuenteDatos] : "");

  cogitador->actualizar(dt, datos);
  cogitador->dibujar(lienzo);
  cogitador->efectos.bgr = ajustes.bgr;
  if (millis() >= cartaHastaMs) mostrar(cogitador->efectos);
  actualizarBrillo(dt);
  ledEstado.actualizar(*cogitador);
  if (PIN_LED_OJO >= 0) analogWrite(PIN_LED_OJO, (int)(cogitador->brilloOjo() * 255));

  cuadros++;
  if (millis() - inicioCuenta >= 1000) {
    cuadrosPorSegundo = cuadros;
    cuadros = 0;
    inicioCuenta = millis();
  }
  // ~30 cuadros por segundo
  uint32_t usado = micros() - ahoraUs;
  if (usado < 33000) delay((33000 - usado) / 1000);
}
