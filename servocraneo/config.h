// CONFIGURACIÓN — todo lo que conviene ajustar está acá.
// Lo marcado con (*) también se cambia SIN reprogramar, con comandos
// por el monitor serie (escribí  ?  para ver la lista). Esos cambios se
// guardan en la placa y tienen prioridad sobre lo que diga este archivo.
#pragma once

// ---------------- Pantalla ST7789 1.3" 240x240 (pines: GND VCC SCK SDA RES DC BLK) ----------------
#define PIN_SCK 12
#define PIN_MOSI 11  // SDA de la pantalla
#define PIN_RES 10
#define PIN_DC 9
#define PIN_BLK 13   // BLK de la pantalla (luz de fondo)
#define INVERTIR_COLORES true   // si los colores salen "en negativo", poné false
#define VELOCIDAD_SPI 40000000  // si se ve con ruido o rayas (cables largos), probá 20000000
#define ROTACION 0              // (*) 0..3. En el cráneo impreso va 1 (o 3 si queda cabeza abajo)

// ---------------- LED RGB que viene soldado en la placa ----------------
// Casi todas las N16R8 lo tienen en el 48 (la DevKitC-1 v1.1 original, en el 38). -1 = no usarlo.
// Si no prende: en algunas placas hay que unir con estaño el puentecito "RGB" que está al lado del LED.
#define PIN_LED_RGB 48
#define BRILLO_LED_RGB 24  // 0..255 (ese LED es MUY fuerte: con 20-30 alcanza)

// ---------------- Extras opcionales (-1 = no instalado) ----------------
#define PIN_LED_OJO -1   // LED rojo del ojo del cráneo, con resistencia de 220 ohm (ej. 14)
#define PIN_LINTERNA -1  // linterna, con transistor (ej. 15). Ver la guía del cráneo
#define PIN_UV -1        // luz UV, con transistor (ej. 16)

// ---------------- WiFi (opcional) ----------------
// Lo más cómodo: dejarlo vacío y cargarlo después con el comando  !wifi MiRed;MiClave
// (o con  python enviar_datos.py --configurar-wifi). Sin WiFi funciona igual, por el cable USB.
#define WIFI_SSID ""   // ej. "MiRed" (vacío = configurarlo después con !wifi)
#define WIFI_CLAVE ""  // ej. "MiClave"
#define NOMBRE_RED "servocraneo"  // en la red aparece como servocraneo.local
#define CLAVE_OTA "cambiame"      // poné tu clave: la pide el Arduino IDE al subir programas por WiFi ("" = sin clave)
#define ZONA_HORARIA "<-03>3"     // hora de Argentina (UTC-3). Con WiFi la hora sale de internet
#define PUERTO_UDP 4210

// ---------------- Consola ----------------
#define NOMBRE_UNIDAD "SERVO-CRANEO 07"           // (*) aparece arriba a la izquierda (hasta 18 letras)
static const float SEGUNDOS_POR_PAGINA = 12.0f;  // las páginas rotan solas (se pausa con !pausa)
static const float SEGUNDOS_SIN_DATOS = 10.0f;   // sin datos de la PC este tiempo -> "sin enlace"
static const float MINUTOS_LETARGO = 0.0f;       // sin enlace este tiempo -> se atenúa (0 = nunca)
static const bool EFECTOS_CRT = true;

// ---------------- Brillo de la luz de fondo (0..255) ----------------
static const int BRILLO = 220;
static const int BRILLO_LETARGO = 25;
static const int BRILLO_NOCHE = 70;     // de noche (necesita la hora: de la PC o de internet)
static const int HORA_NOCHE_DESDE = -1; // -1 = sin modo noche (para usarlo: 23)
static const int HORA_NOCHE_HASTA = 7;

// ---------------- Niveles de esfuerzo ----------------
// La pantalla y el LED de la placa toman el color del peor valor:
// verde = bien · azul = apenas un esfuerzo · morado = esfuerzo moderado · rojo (titila) = crítico
// Cada fila: desde dónde es {azul, morado, rojo}. Para bajar de nivel tiene que bajar 3 por debajo.
static const float NIVELES_CPU[3] = {35.0f, 65.0f, 80.0f};
static const float NIVELES_TEMP[3] = {60.0f, 72.0f, 85.0f};
static const float NIVELES_RAM[3] = {80.0f, 88.0f, 95.0f};
static const float NIVELES_GPU_USO[3] = {35.0f, 65.0f, 80.0f};
static const float NIVELES_GPU_TEMP[3] = {60.0f, 72.0f, 84.0f};
// El disco lleno no es esfuerzo: no cambia el color, solo avisa en el registro (desde morado).
static const float NIVELES_DISCO[3] = {90.0f, 95.0f, 98.0f};
