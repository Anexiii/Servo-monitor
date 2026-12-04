# Servo-cráneo: monitor de PC estilo Warhammer 40K

Un servo-cráneo impreso en 3D que muestra el estado de tu PC en el ojo. Es una consola de fósforo verde con efectos de tubo CRT. El color cambia según el esfuerzo de la máquina: verde, azul, morado y rojo.

<p align="center">
  <img src="3d/craneo/render_craneo_consola.png" width="380" alt="Servo-cráneo con la pantalla en el ojo">
  <img src="3d/brazo_mechanicus/brazo_armado.png" width="330" alt="Servo-cráneo sobre el brazo articulado Mechanicus">
</p>

<p align="center"><img src="servocraneo/pantallas_v2.png" width="720" alt="Pantallas de la consola"></p>

## Qué hace

- **Consola de cogitador** en una pantalla de 240 × 240:
  - arranque con letanías
  - tres páginas que rotan solas: estado del espíritu máquina, gráficos de los últimos 2 minutos, y red y sistema
  - un registro con mensajes al pie
- **Muestra:** temperatura y uso de la CPU, RAM, disco, temperatura y uso de la GPU, subida y bajada de red, procesos y horas encendida.
- **Color según el esfuerzo:**
  - la pantalla y el LED de la placa toman el color del peor valor
  - al pasar a morado o rojo, el registro lo avisa ("!! NUCLEO SATURADO !!")
- **Efectos CRT:** líneas de barrido, viñeta, franja de brillo, parpadeo y "glitches".
- **Por cable USB o por WiFi:** el script de la PC elige solo. Puede correr oculto y arrancar con Windows.
- **Sin enlace,** muestra un reloj. Con WiFi, la hora sale de internet.
- **Por WiFi también:** se actualiza el programa desde el Arduino IDE.
- **Piezas 3D:**
  - el cráneo, con cuna para la placa y retén para la pantalla
  - un brazo articulado tipo lámpara, estilo Mechanicus, con uniones dentadas y tornillería impresa en PETG

## Hardware

| Qué | Detalle |
|---|---|
| Placa | ESP32-S3 DevKitC-1 **N16R8** (16 MB de flash, 8 MB de PSRAM). Sirven los clones |
| Pantalla | ST7789 1,3" 240 × 240, versión **sin pin CS** (pines GND VCC SCK SDA RES DC BLK) |
| Cables | 7 dupont hembra-hembra de unos 20 cm y un cable USB-C |
| Para el cráneo | 2 tornillos M2 × 6, 2 M2 × 8, 4 M3 × 12 de cabeza avellanada y 2 M3 × 20; 6 imanes de 6 × 3 mm |

### Conexión

| Pantalla | ESP32-S3 |
|---|---|
| GND | GND |
| VCC | **3V3** (no a 5 V) |
| SCK | 12 |
| SDA | 11 |
| RES | 10 |
| DC | 9 |
| BLK | 13 |

Ver también [`servocraneo/conexion.png`](servocraneo/conexion.png).

## Subir el programa a la placa

1. Instalá el [Arduino IDE](https://www.arduino.cc/en/software), el soporte de placas **esp32** de Espressif (probado con la 3.3) y la librería **LovyanGFX** (probado con la 1.2).
2. Abrí `servocraneo/servocraneo.ino`.
3. Configurá la placa como **ESP32S3 Dev Module**:
   - Flash Size: **16MB**
   - Partition Scheme: **16M Flash (3MB APP/9.9MB FATFS)**
   - PSRAM: **OPI PSRAM**
   - USB CDC On Boot: **Disabled**
4. Enchufala por el USB-C que dice **COM** y subí el programa.

Los ajustes (pines, brillo, nombre, límites de cada color) están en [`servocraneo/config.h`](servocraneo/config.h). La guía completa, con la solución a los problemas comunes, está en [`servocraneo/COMO_SUBIRLO.md`](servocraneo/COMO_SUBIRLO.md).

Para probarlo sin la PC, abrí el monitor serie (115200, "Nueva línea") y escribí `!demo`.

## El programa de la PC

Está en `servocraneo/pc`. Necesita Python 3 con `psutil` y `pyserial`; `iniciar_monitor.bat` los instala solo la primera vez.

| Archivo | Qué hace |
|---|---|
| `iniciar_monitor.bat` | Manda los datos en una ventana, donde también podés escribir comandos |
| `arrancar_con_windows.bat` | Lo deja corriendo oculto y hace que arranque con Windows |
| `detener_monitor.bat` / `quitar_arranque.bat` | Lo frena, o lo frena y lo saca del arranque |
| `configurar_wifi.bat` | Le carga tu red WiFi a la placa, por USB |
| `instalar_temperaturas.bat` | Instala LibreHardwareMonitor para leer la temperatura de la CPU |
| `enviar_datos.py` | El script en sí. En Linux o macOS: `python3 enviar_datos.py` |
| `estres.py` | Prueba de esfuerzo: sube la CPU de a 20 % para ver los colores |

Cada 2 segundos manda una línea de texto como esta:

```
T=65;C=40;R=70;D=80;G=60;U=55;S=120;B=900;P=214;V=5.4;H=23:10:05;F=30/11
```

Cada letra es un dato:
- **T** temperatura de la CPU y **C** su uso
- **R** RAM y **D** disco
- **G** temperatura de la GPU y **U** su uso
- **S** subida y **B** bajada, en KB/s
- **P** cantidad de procesos y **V** horas encendida
- **H** hora y **F** fecha

## Comandos

Se escriben en el monitor serie o en la ventana de `iniciar_monitor.bat`. Con `?` aparece la lista completa.

| Comando | Qué hace |
|---|---|
| `!demo` | Datos inventados para probar sin la PC |
| `!p`, `!p1`…`!p3`, `!pausa` | Pasar de página, ir a una página, frenar la rotación |
| `!b120` | Brillo (5–255) |
| `!rot1` | Girar la imagen (0–3). En el cráneo va 1 (o 3) |
| `!colores` / `!bgr` | Carta de colores. Si el rojo se ve azul, `!bgr` lo corrige |
| `!nombre TEXTO` | Nombre de arriba a la izquierda |
| `!wifi Red;Clave` | Conectar a una red WiFi de 2,4 GHz |
| `!info`, `!reiniciar`, `!fabrica` | Diagnóstico, reiniciar, borrar lo guardado |

Lo que se cambia con comandos queda guardado en la placa.

## Piezas 3D

Los STL están en las **Releases** del repositorio. Las guías para imprimir y armar están en:

- [`3d/craneo/LEEME.md`](3d/craneo/LEEME.md): el cráneo, la cuna de la ESP32, el retén de la pantalla y el pie de escritorio.
- [`3d/brazo_mechanicus/LEEME_BRAZO_MECHANICUS.md`](3d/brazo_mechanicus/LEEME_BRAZO_MECHANICUS.md): el brazo articulado. Se sujeta con una prensa al escritorio y tiene un alcance de unos 40 cm. Todo es impreso, también los bulones.

  Archivos reeditados por Claude, ya que si se lo pedia sin un ejemplo parecia la calavera de MediEvil

## Estructura

```
servocraneo/          programa de la ESP32 (se abre con el Arduino IDE)
  servocraneo.ino       setup, loop, datos y comandos
  config.h              ajustes
  pantalla.h            configuración de la pantalla (LovyanGFX)
  consola.h             lienzo de 16 niveles de brillo y efectos CRT
  interfaz.h            páginas, colores, alertas y registro
  extras.h              LED de la placa, modo demo, reloj, luces opcionales
  conexiones.h          USB, ajustes guardados, WiFi, hora, actualización por WiFi
  fuentes.h             letras de terminal
  pc/                   programa de la PC
3d/                   guías e imágenes de las piezas impresas
```

## Licencias

- **Código** (carpeta `servocraneo`): [MIT](LICENSE).
- **Piezas 3D** (carpeta `3d` y los STL de las Releases): [CC BY-NC-SA 4.0](3d/LICENCIA.md). El cráneo es un remix de **"Servoskull: toilet paper"**, de **Artem**, publicado en Creality Cloud con esa licencia.
- **Letras de terminal** (`fuentes.h`): koi6x9 y koi9x15b, de las fuentes X11 de dominio público (xfonts-cyrillic).

Es un proyecto de fans, no oficial. Warhammer 40,000 y sus términos son marcas de Games Workshop; este proyecto no tiene relación con Games Workshop.
