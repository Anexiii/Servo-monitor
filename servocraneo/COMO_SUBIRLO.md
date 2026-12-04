# Cómo subir el programa a la placa

Para la **ESP32-S3 DevKitC-1 N16R8** con la **pantalla ST7789 1.3" 240x240**. No hace falta nada más: el LED del ojo, la linterna y la UV quedan apagados en `config.h` hasta que los tengas.

## 0. Antes de empezar

- **Cable USB-C de datos.** Muchos cables solo cargan. Si la PC no "ve" la placa, probá otro cable antes que nada.
- **Pantalla conectada** según `conexion.png`: VCC al **3V3** (no a 5V), GND, SCK→12, SDA→11, RES→10, DC→9, BLK→13. Guiate por los números impresos en la placa.
- **Los dos USB-C de la placa.** El marcado **COM** (o UART) es el que conviene para subir programas. El programa del servo-cráneo funciona por cualquiera de los dos.

## 1. Instalar el Arduino IDE

Bajá el **Arduino IDE 2** de arduino.cc/en/software e instalalo con las opciones por defecto.

## 2. Agregar las placas ESP32 (una sola vez)

1. **Archivo → Preferencias**. En **"URLs adicionales del gestor de placas"** pegá:
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
2. **Herramientas → Placa → Gestor de placas**. Buscá **esp32** e instalá **"esp32 by Espressif Systems"**, la versión **3.3.x** más nueva. Si te ofrece una 4.0 "RC", no la elijas: todavía es de prueba.

## 3. Instalar la librería de la pantalla (una sola vez)

**Herramientas → Gestionar librerías**. Buscá **LovyanGFX** (de lovyan03) e instalá la última **1.2.x**. Con el núcleo 3.3 hace falta la **1.2.19 o más nueva**: las anteriores dan un error de compilación con `gpio_hal_iomux_func_sel`.

## 4. Ajustes de la placa (Herramientas)

| Opción | Valor |
|---|---|
| Placa | **ESP32S3 Dev Module** (está dentro de "esp32") |
| USB CDC On Boot | **Disabled** |
| Flash Size | **16MB (128Mb)** |
| Partition Scheme | **16M Flash (3MB APP/9.9MB FATFS)** |
| PSRAM | **OPI PSRAM** |
| USB Mode | Hardware CDC and JTAG (viene así) |
| Upload Speed | 921600 (si falla al subir, 460800) |
| Erase All Flash Before Sketch Upload | **Disabled** (si no, cada vez borra el WiFi y los ajustes guardados) |

Lo demás dejalo como viene. Estos ajustes quedan guardados en el IDE.

## 5. Primero: la prueba de pantalla

1. Enchufá la placa a la PC por el USB **COM**.
2. **Archivo → Abrir** → `prueba_pantalla/prueba_pantalla.ino`.
3. **Herramientas → Puerto**: elegí el COM que apareció al enchufar la placa. Si tenés dudas, desenchufala y fijate cuál desaparece.
4. Apretá **Subir** (la flecha →). La primera vez tarda un par de minutos en compilar.
5. Tenés que ver la pantalla **roja, verde y azul**, el LED de la placa del mismo color, y después un marco con "PANTALLA OK" y una cuenta regresiva.
6. Si algo no sale así, al final de `prueba_pantalla.ino` hay una tabla de problemas.

## 6. El programa del servo-cráneo

1. **Archivo → Abrir** → `servocraneo/servocraneo.ino`. Se abren varias pestañas (config.h, interfaz.h…): son parte del mismo programa.
2. Si en la prueba tuviste que cambiar algo (colores invertidos, velocidad), cambialo igual en `config.h`.
3. **Subir**.
4. Vas a ver el rito de activación y después **"SIN ENLACE NOOSFÉRICO"**: es lo normal mientras la PC no le mande datos. El LED de la placa queda en **ámbar tenue**.

### Probarlo sin la PC

Abrí el **Monitor serie** (la lupa de arriba a la derecha). Abajo elegí **115200 baudios** y **"Nueva línea"**. Escribí:

- `!demo` — inventa datos para ver las tres páginas. Cada minuto simula un rato de carga pesada, así ves los colores del esfuerzo: verde, azul, morado y rojo. Otra vez `!demo` lo apaga.
- `!colores` — carta de colores: arriba ROJO, al medio VERDE, abajo AZUL. Si la franja de arriba se ve azul, `!bgr` lo arregla (queda guardado).
- `?` — lista de todos los comandos.
- `!b120` — brillo (se guarda en la placa).
- `!rot1` — gira la imagen (se guarda). Para el cráneo del 3MF: `!rot1` o `!rot3`.
- `!p2` — ir a la página 2. `!pausa` frena la rotación de páginas.
- `!nombre SERVO-CRANEO 09` — cambia el nombre de arriba.
- `!info` — diagnóstico: versión, memoria, cuadros por segundo, WiFi.

## 7. Mandarle los datos de tu PC

1. **Cerrá el monitor serie del Arduino IDE.** El puerto lo puede usar un solo programa a la vez.
2. Instalá **Python 3** de python.org. En Windows, marcá **"Add python.exe to PATH"** al instalar.
3. **En Windows, lo más fácil:** doble clic en `pc/iniciar_monitor.bat`. La primera vez instala lo que falta y después busca la placa sola: por cable si está enchufada a la PC, si no por WiFi. O a mano, en una terminal dentro de `servocraneo/pc`:
   ```
   pip install psutil pyserial
   python enviar_datos.py
   ```
4. Busca la placa solo. Cuando la placa contesta **"ENLACE OK"**, la consola pasa al panel con tus datos.
5. Mientras corre podés escribir `p` (página), `d` (demo), `i` (info), `b150` (brillo) y Enter. Con `q` salís.

**Temperaturas en Windows.** Windows no las da por su cuenta. `pc/instalar_temperaturas.bat` instala PawnIO y LibreHardwareMonitor y lo abre como administrador; en su menú **Options** activá Start Minimized, Minimize To Tray, Run On Windows Startup y Remote Web Server → Run. A mano: abrí **LibreHardwareMonitor** como administrador. Si el script dice que no puede leerlas, en LibreHardwareMonitor activá **Options → Remote Web Server → Run** y el script las toma de ahí. Si tenés GPU NVIDIA, su temperatura sale sola.

## 8. WiFi (opcional)

Así la placa no necesita el cable de datos, solo alimentación:

1. Con la placa por USB y el monitor serie cerrado: doble clic en `pc/configurar_wifi.bat` (o `python enviar_datos.py --configurar-wifi`). Te pide el nombre y la clave de tu red, **de 2,4 GHz** (el ESP32 no ve redes de 5 GHz). La placa la guarda y avisa su IP.
2. Desde ahí el script la encuentra solo en la red (si no hay cable, o con `--wifi` para forzarlo). Si todavía no está, sigue buscando.
### En segundo plano y con Windows

| Archivo (en `pc/`) | Qué hace |
|---|---|
| `arrancar_con_windows.bat` | Deja el monitoreo corriendo **sin ventana** y hace que arranque solo con Windows. Lo que pasa queda en `pc/servocraneo.log` |
| `detener_monitor.bat` | Lo frena (sigue arrancando con Windows) |
| `quitar_arranque.bat` | Lo frena y ya no arranca con Windows |

Corre uno solo a la vez: si abrís `iniciar_monitor.bat` con el oculto andando, te avisa.

**Ojo al subir un programa nuevo por cable:** si el monitoreo está usando el USB, el Arduino IDE no puede usar el puerto. Corré antes `detener_monitor.bat` (o subilo por WiFi).

Con WiFi la placa también toma la **hora de internet**: el reloj anda aunque la PC esté apagada.

**Actualizar el programa por WiFi.** Una vez que la placa tiene WiFi, en el Arduino IDE aparece en **Herramientas → Puerto** como **"servocraneo"** (puerto de red). Subís igual que siempre; la clave es la de `CLAVE_OTA` en `config.h` (de ejemplo dice `cambiame`: poné la tuya antes de subir el programa). Si no aparece, revisá que el firewall de Windows deje pasar al Arduino IDE.

## 9. Problemas frecuentes

| Qué pasa | Qué hacer |
|---|---|
| No aparece ningún puerto | Otro cable (de datos). Otro USB de la PC. En Windows puede faltar el driver: el chip del USB COM es CH343 (WCH) o CP210x (Silicon Labs) |
| Se queda en "Connecting...." al subir | Mantené apretado **BOOT**, apretá y soltá **RST**, soltá BOOT. Cuando termine de subir, apretá RST |
| Error con `gpio_hal_iomux_func_sel` | Actualizá LovyanGFX a 1.2.19 o más nueva |
| "Sketch too big" / no entra | Partition Scheme: **16M Flash (3MB APP/9.9MB FATFS)** y Flash Size 16MB |
| El script dice "acceso denegado" al puerto | Está abierto el monitor serie del Arduino IDE: cerralo |
| Pantalla negra con luz de fondo | Revisá SCK, SDA, DC y RES. Hacé primero la prueba de pantalla |
| Colores "en negativo" | `INVERTIR_COLORES false` en config.h |
| Imagen con rayas o ruido | `VELOCIDAD_SPI 20000000` en config.h, o cables más cortos |
| El LED RGB de la placa no prende | `PIN_LED_RGB 38` en config.h, o uní con estaño el puentecito "RGB" al lado del LED. No es grave |
| Se reinicia sola y avisa "tensión baja" | Otro cable o puerto USB. El WiFi pide picos de corriente |
| `!wifi` dice "intentando conectar" todo el tiempo | Nombre o clave mal escritos, o la red es de 5 GHz |
| Quiero borrar todo lo guardado | `!fabrica` en el monitor serie |
