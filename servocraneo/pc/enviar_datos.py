#!/usr/bin/env python3
"""
Envía las estadísticas de tu PC al servo-cráneo (ESP32-S3), cada 2 segundos.

Instalar (una vez):
  pip install psutil pyserial
  Windows, temperaturas de CPU y GPU: abrí LibreHardwareMonitor como administrador
    (y si tenés Python con wmi:  pip install wmi). Si no anda por WMI, en LibreHardwareMonitor
    activá  Options > Remote Web Server > Run  y el script lo lee de ahí solo.
  GPU NVIDIA (cualquier sistema): sale sola con nvidia-smi (viene con el driver)

Usar:
  python enviar_datos.py                     por cable USB si la placa está enchufada a la PC; si no, por WiFi
  python enviar_datos.py --usb               solo por cable USB (busca la placa solo)
  python enviar_datos.py --puerto COM5       por cable, eligiendo el puerto
  python enviar_datos.py --configurar-wifi   cargarle tu red WiFi a la placa (por USB, una vez)
  python enviar_datos.py --wifi              por WiFi (busca la placa en la red sola)
  python enviar_datos.py --ip 192.168.0.50   por WiFi, a una IP fija
  python enviar_datos.py --mostrar           solo mostrar los datos, sin enviar
  pythonw enviar_datos.py --oculto           en segundo plano, sin ventana (anota lo que pasa en servocraneo.log)
  python enviar_datos.py --instalar-inicio   Windows: lo deja corriendo oculto y arrancando solo con Windows
  python enviar_datos.py --detener           frena el que esté corriendo (oculto o en ventana)
  python enviar_datos.py --quitar-inicio     lo frena y saca el arranque automático

Mientras corre, escribí y apretá Enter:
  p = pasar de página   d = modo demo   i = info de la placa   b120 = brillo
  l = linterna   u = luz UV   cualquier cosa que empiece con ! = comando tal cual   q = salir
"""
import argparse
import datetime
import getpass
import json
import os
import re
import shutil
import socket
import subprocess
import sys
import threading
import time
import urllib.request

try:
    import psutil
except ImportError:
    sys.exit("Falta psutil. Instalalo con:  pip install psutil")

INTERVALO = 2.0
PUERTO_UDP = 4210
PUERTO_CONTROL = 42107  # solo en esta PC (127.0.0.1): evita que corran dos a la vez y recibe "salir"
BAUDIOS = 115200
NUMERO = re.compile(r"-?\d+(?:[.,]\d+)?")

def _numero(texto):
    m = NUMERO.search(str(texto or ""))
    return float(m.group(0).replace(",", ".")) if m else None

def _elegir(lecturas, preferidos):
    """De una lista (nombre, valor), el primero cuyo nombre tenga alguna palabra preferida; si no, el máximo."""
    lecturas = [(n.lower(), v) for n, v in lecturas if v is not None and v > -40]
    for p in preferidos:
        for n, v in lecturas:
            if p in n:
                return v
    return max((v for _, v in lecturas), default=None)

PREFERIDOS_CPU = ("package", "tctl", "tdie", "cpu (tctl", "core max", "core average")
PREFERIDOS_GPU = ("gpu core", "core")
PREFERIDOS_GPU_USO = ("gpu core", "d3d 3d", "core")

def sensores_lhm_wmi():
    """LibreHardwareMonitor (abierto como administrador) por WMI."""
    try:
        import wmi
    except ImportError:
        return None
    try:
        w = wmi.WMI(namespace="root\\LibreHardwareMonitor")
        cpu, gpu, gpu_uso = [], [], []
        for s in w.Sensor():
            ident = (s.Identifier or "").lower()
            nombre = s.Name or ""
            if s.SensorType == "Temperature":
                if "cpu" in ident:
                    cpu.append((nombre, s.Value))
                elif "/gpu" in ident:
                    gpu.append((nombre, s.Value))
            elif s.SensorType == "Load" and "/gpu" in ident:
                gpu_uso.append((nombre, s.Value))
        if not (cpu or gpu):
            return None
        return (_elegir(cpu, PREFERIDOS_CPU), _elegir(gpu, PREFERIDOS_GPU), _elegir(gpu_uso, PREFERIDOS_GPU_USO))
    except Exception:
        return None

def sensores_lhm_web(url="http://localhost:8085/data.json"):
    """LibreHardwareMonitor con 'Remote Web Server' activado (Options > Remote Web Server > Run)."""
    try:
        with urllib.request.urlopen(url, timeout=1.5) as r:
            arbol = json.load(r)
    except Exception:
        return None
    cpu, gpu, gpu_uso = [], [], []

    def recorrer(nodo, camino):
        texto = nodo.get("Text", "")
        sid = (nodo.get("SensorId") or "").lower()
        tipo = (nodo.get("Type") or "").lower()
        ruta = (camino + " " + texto).lower()
        valor_txt = str(nodo.get("Value") or "")
        if not tipo and not nodo.get("Children") and valor_txt:  # versiones viejas: sin Type ni SensorId
            tipo = "temperature" if ("°c" in valor_txt.lower() or "temperatures" in camino.lower()) else "load" if "load" in camino.lower() else ""
        if sid or tipo:
            valor = _numero(valor_txt)
            es_cpu = "cpu" in sid or (not sid and any(x in ruta for x in ("cpu", "ryzen", "intel core", "processor")))
            es_gpu = "/gpu" in sid or (not sid and any(x in ruta for x in ("gpu", "geforce", "radeon", "nvidia")))
            if tipo == "temperature":
                if es_cpu:
                    cpu.append((texto, valor))
                elif es_gpu:
                    gpu.append((texto, valor))
            elif tipo == "load" and es_gpu:
                gpu_uso.append((texto, valor))
        for hijo in nodo.get("Children", []):
            recorrer(hijo, camino + " " + texto)

    recorrer(arbol, "")
    if not (cpu or gpu):
        return None
    return (_elegir(cpu, PREFERIDOS_CPU), _elegir(gpu, PREFERIDOS_GPU), _elegir(gpu_uso, PREFERIDOS_GPU_USO))

def temp_cpu_linux():
    if not hasattr(psutil, "sensors_temperatures"):
        return None
    try:
        sensores = psutil.sensors_temperatures() or {}
        for nombre in ("coretemp", "k10temp", "zenpower", "cpu_thermal", "acpitz"):
            if sensores.get(nombre):
                return max(s.current for s in sensores[nombre] if s.current)
        for lecturas in sensores.values():
            if lecturas:
                return lecturas[0].current
    except Exception:
        pass
    return None

def gpu_nvidia():
    if not shutil.which("nvidia-smi"):
        return (None, None)
    try:
        r = subprocess.run(["nvidia-smi", "--query-gpu=temperature.gpu,utilization.gpu", "--format=csv,noheader,nounits"],
                           capture_output=True, text=True, timeout=3)
        temp, uso = r.stdout.strip().splitlines()[0].split(",")
        return (float(temp), float(uso))
    except Exception:
        return (None, None)

def disco_principal():
    ruta = os.environ.get("SystemDrive", "C:") + "\\" if sys.platform == "win32" else "/"
    return psutil.disk_usage(ruta).percent

class Medidor:
    def __init__(self):
        psutil.cpu_percent(interval=None)  # la primera lectura siempre da 0
        self.red_antes = psutil.net_io_counters()
        self.t_antes = time.time()
        self.fuente_temp = None

    def sensores(self):
        if sys.platform == "win32":
            for nombre, f in (("LibreHardwareMonitor (WMI)", sensores_lhm_wmi), ("LibreHardwareMonitor (web)", sensores_lhm_web)):
                r = f()
                if r:
                    self.fuente_temp = nombre
                    return r
            return (None, None, None)
        t = temp_cpu_linux()
        self.fuente_temp = "psutil" if t is not None else None
        return (t, None, None)

    def linea(self):
        ahora = time.time()
        red = psutil.net_io_counters()
        dt = max(ahora - self.t_antes, 0.001)
        subida = max(red.bytes_sent - self.red_antes.bytes_sent, 0) / dt / 1024
        bajada = max(red.bytes_recv - self.red_antes.bytes_recv, 0) / dt / 1024
        self.red_antes, self.t_antes = red, ahora

        temp, gpu_temp, gpu_uso = self.sensores()
        if gpu_temp is None or gpu_uso is None:
            nv_temp, nv_uso = gpu_nvidia()
            gpu_temp = gpu_temp if gpu_temp is not None else nv_temp
            gpu_uso = gpu_uso if gpu_uso is not None else nv_uso

        partes = []
        if temp is not None:
            partes.append(f"T={temp:.0f}")
        partes.append(f"C={psutil.cpu_percent(interval=None):.0f}")
        partes.append(f"R={psutil.virtual_memory().percent:.0f}")
        partes.append(f"D={disco_principal():.0f}")
        if gpu_temp is not None:
            partes.append(f"G={gpu_temp:.0f}")
        if gpu_uso is not None:
            partes.append(f"U={gpu_uso:.0f}")
        partes.append(f"S={subida:.0f}")
        partes.append(f"B={bajada:.0f}")
        partes.append(f"P={len(psutil.pids())}")
        partes.append(f"V={(ahora - psutil.boot_time()) / 3600:.2f}")
        hoy = datetime.datetime.now()
        partes.append(f"H={hoy:%H:%M:%S}")
        partes.append(f"F={hoy.day}/{hoy.month}")
        return ";".join(partes) + "\n"

def mostrar_respuesta(texto):
    texto = texto.strip()
    if texto.startswith("@"):
        print("  [placa]", texto[1:].strip())

class ConexionUSB:
    """Puerto serie que se reconecta solo si desenchufás la placa."""

    def __init__(self, puerto=None):
        try:
            import serial  # noqa: F401
        except ImportError:
            sys.exit("Falta pyserial. Instalalo con:  pip install pyserial")
        self.puerto_pedido = puerto
        self.ser = None
        self.nombre = None
        self.lock = threading.Lock()
        self.ultimas = []
        threading.Thread(target=self._leer, daemon=True).start()

    @staticmethod
    def buscar():
        from serial.tools import list_ports
        puertos = list(list_ports.comports())
        # primero el conversor del puerto "COM" (CP210x, CH34x), después el USB directo del ESP32-S3
        for p in puertos:
            if p.vid in (0x10C4, 0x1A86) or any(x in (p.description or "").upper() for x in ("CP210", "CH34", "CH910", "USB-SERIAL", "USB SERIAL", "UART")):
                return p.device
        for p in puertos:
            if p.vid == 0x303A or "JTAG" in (p.description or "").upper():
                return p.device
        return None

    def abrir(self):
        import serial
        puerto = self.puerto_pedido or self.buscar()
        if not puerto:
            return False
        s = serial.Serial()
        s.port, s.baudrate, s.timeout, s.write_timeout = puerto, BAUDIOS, 0.2, 1
        s.dtr = False  # así al abrir el puerto NO se reinicia la placa
        s.rts = False
        try:
            s.open()
        except Exception as e:
            print(f"No pude abrir {puerto}: {e}")
            if "denied" in str(e).lower() or "acceso" in str(e).lower() or "busy" in str(e).lower():
                print("  El puerto lo puede usar un programa a la vez: cerrá el monitor serie del Arduino IDE"
                      + (", o frená el monitoreo en segundo plano (detener_monitor.bat)." if monitor_corriendo() else "."))
            return False
        with self.lock:
            self.ser, self.nombre = s, puerto
        print(f"Conectado por USB en {puerto}")
        return True

    def cerrar(self):
        with self.lock:
            if self.ser:
                try:
                    self.ser.close()
                except Exception:
                    pass
            self.ser = None

    def enviar(self, linea):
        with self.lock:
            s = self.ser
        if not s:
            if not self.abrir():
                return False
            with self.lock:
                s = self.ser
        try:
            s.write(linea.encode())
            return True
        except Exception:
            print("Se perdió la conexión USB. Reintentando...")
            self.cerrar()
            return False

    def _leer(self):
        resto = b""
        while True:
            with self.lock:
                s = self.ser
            if not s:
                time.sleep(0.3)
                continue
            try:
                datos = s.read(256)
            except Exception:
                self.cerrar()
                continue
            resto += datos
            while b"\n" in resto:
                linea, resto = resto.split(b"\n", 1)
                texto = linea.decode("utf-8", "replace")
                self.ultimas = (self.ultimas + [texto])[-20:]
                mostrar_respuesta(texto)

class ConexionWifi:
    """Manda los datos por UDP. Si no encuentra la placa sigue buscando (útil al arrancar con Windows,
    cuando la red tarda en levantar), y cada minuto vuelve a preguntar por si la placa cambió de IP."""

    def __init__(self, ip=None):
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
        self.sock.bind(("", 0))
        self.ip_fija = ip
        self.ip = ip
        self.ultima_busqueda = 0.0
        threading.Thread(target=self._leer, daemon=True).start()
        if not self.ip:
            print("Buscando el servo-cráneo en la red...")
            fin = time.time() + 5
            while not self.ip and time.time() < fin:
                self._preguntar()
                time.sleep(1.0)
            if not self.ip:
                self._por_nombre()
        if self.ip:
            print(f"Enviando por WiFi a {self.ip}:{PUERTO_UDP}")
        else:
            print("Todavía no encuentro la placa en la red; sigo buscando sola.\n"
                  "  ¿Le cargaste el WiFi? (configurar_wifi.bat)  ¿Está prendida y en la misma red que la PC?")

    def _direcciones_broadcast(self):
        dirs = {"255.255.255.255"}
        try:
            for info in socket.getaddrinfo(socket.gethostname(), None, socket.AF_INET):
                ip = info[4][0]
                if not ip.startswith("127."):
                    dirs.add(ip.rsplit(".", 1)[0] + ".255")  # suponiendo una red /24, la más común en casa
        except Exception:
            pass
        return dirs

    def _preguntar(self):
        self.ultima_busqueda = time.time()
        for d in self._direcciones_broadcast():
            try:
                self.sock.sendto(b"!quien\n", (d, PUERTO_UDP))
            except OSError:
                pass

    def _por_nombre(self):
        try:
            self.ip = socket.gethostbyname("servocraneo.local")
            print("Encontrado por nombre: servocraneo.local")
        except OSError:
            pass

    def enviar(self, linea):
        if not self.ip_fija and time.time() - self.ultima_busqueda > (60 if self.ip else 5):
            self._preguntar()
        if not self.ip:
            return False
        try:
            self.sock.sendto(linea.encode(), (self.ip, PUERTO_UDP))
            return True
        except OSError as e:
            print("Error al enviar por WiFi:", e)
            return False

    def _leer(self):
        self.sock.settimeout(None)
        while True:
            try:
                datos, (ip, _) = self.sock.recvfrom(1024)
            except OSError:
                time.sleep(0.5)
                continue
            for linea in datos.decode("utf-8", "replace").splitlines():
                if "SERVOCRANEO;" in linea:
                    if not self.ip_fija and ip != self.ip:
                        partes = linea.split(";")
                        nombre = partes[1] if len(partes) >= 3 else "?"
                        print(f"Encontrado: \"{nombre}\" en {ip}")
                        self.ip = ip
                    continue
                mostrar_respuesta(linea)

class ConexionAuto:
    """Por cable si la placa está enchufada a la PC; si no, por WiFi. Cambia sola si la enchufás o desenchufás."""

    def __init__(self):
        self.usb = ConexionUSB()
        self.wifi = None
        self.proximo_usb = 0.0
        self.medio = None

    def _usando(self, medio):
        if medio != self.medio:
            self.medio = medio
            print(f"Mandando los datos por {medio}")

    def enviar(self, linea):
        ahora = time.time()
        if self.usb.ser or ahora >= self.proximo_usb:
            if self.usb.enviar(linea):
                self._usando("USB")
                return True
            self.proximo_usb = ahora + 15
        if self.wifi is None:
            self.wifi = ConexionWifi()
        if self.wifi.enviar(linea):
            self._usando("WiFi")
            return True
        return False

class SinEnviar:
    def enviar(self, linea):
        return True

def configurar_wifi(args):
    print("Voy a guardarle tu red WiFi a la placa (por el cable USB).")
    ssid = input("Nombre de la red WiFi (tiene que ser de 2,4 GHz): ").strip()
    if not ssid:
        sys.exit("Cancelado.")
    clave = getpass.getpass("Clave del WiFi (no se ve mientras escribís; Enter si es abierta): ")
    if ";" in ssid:
        sys.exit("El nombre de la red no puede tener ';'.")
    usb = ConexionUSB(args.puerto)
    if not usb.abrir():
        sys.exit("No encontré la placa por USB. Usá --puerto COMx")
    time.sleep(0.5)
    usb.enviar(f"!wifi {ssid};{clave}\n")
    print("Esperando que se conecte (hasta 30 s)...")
    fin = time.time() + 30
    while time.time() < fin:
        for t in usb.ultimas:
            m = re.search(r"WIFI conectado: IP ([\d.]+)", t)
            if m:
                print(f"\nListo. La placa quedó en {m.group(1)}. Desde ahora podés usar:\n  python enviar_datos.py --wifi")
                return
            if "entre 8 y 63" in t or "entre 1 y 32" in t:
                sys.exit("La placa rechazó los datos (mirá el mensaje de arriba).")
        time.sleep(0.3)
    print("\nNo conectó todavía. Revisá el nombre y la clave, y que la red sea de 2,4 GHz (el ESP32 no ve 5 GHz).\n"
          "La placa la sigue intentando sola; con  !wifi  ves el estado.")

class Bitacora:
    """Reemplaza la pantalla en modo oculto: anota con fecha y hora en servocraneo.log (máx. ~1 MB)."""

    def __init__(self, ruta):
        self.f = open(ruta, "w", encoding="utf-8")
        self.lock = threading.Lock()
        self.inicio = True

    def write(self, texto):
        with self.lock:
            for parte in texto.splitlines(keepends=True):
                if self.inicio:
                    self.f.write(time.strftime("%d/%m %H:%M:%S  "))
                self.f.write(parte)
                self.inicio = parte.endswith("\n")
            self.f.flush()
            if self.f.tell() > 1_000_000:
                self.f.seek(0)
                self.f.truncate()
        return len(texto)

    def flush(self):
        pass

def tomar_candado():
    """Un solo monitoreo a la vez: el que logra abrir el puerto de control es el único.
    Además escucha ahí el pedido de cerrar que manda detener_monitor.bat."""
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        s.bind(("127.0.0.1", PUERTO_CONTROL))
    except OSError:
        s.close()
        return False

    def escuchar():
        while True:
            try:
                datos, _ = s.recvfrom(64)
            except OSError:
                time.sleep(1)
                continue
            if datos.strip() == b"salir":
                print("Me pidieron cerrar (detener_monitor.bat). ¡Chau!")
                os._exit(0)

    threading.Thread(target=escuchar, daemon=True).start()
    return True

SCRIPT = os.path.abspath(__file__)
CARPETA = os.path.dirname(SCRIPT)
RUTA_LOG = os.path.join(CARPETA, "servocraneo.log")

def monitor_corriendo():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        s.bind(("127.0.0.1", PUERTO_CONTROL))
        return False
    except OSError:
        return True
    finally:
        s.close()

def cerrar_otros_monitores():
    """Cierra los monitoreos que estén corriendo: primero se lo pide a las buenas y después cierra lo que quede
    (versiones viejas sin "salir" y sus ventanas de cmd). Nunca toca el que está configurando el WiFi ni a sí mismo."""
    try:
        socket.socket(socket.AF_INET, socket.SOCK_DGRAM).sendto(b"salir", ("127.0.0.1", PUERTO_CONTROL))
    except OSError:
        pass
    fin = time.time() + 3
    while monitor_corriendo() and time.time() < fin:
        time.sleep(0.2)
    yo = psutil.Process()
    propios = {yo.pid} | {p.pid for p in yo.parents()}
    cerrados = 0
    for p in psutil.process_iter(["pid", "name", "cmdline"]):
        if p.info["pid"] in propios:
            continue
        linea = " ".join(p.info["cmdline"] or []).lower()
        nombre = (p.info["name"] or "").lower()
        es_monitor = "enviar_datos.py" in linea and "--configurar-wifi" not in linea
        es_ventana = nombre == "cmd.exe" and "iniciar_monitor.bat" in linea
        if es_monitor or es_ventana:
            try:
                p.kill()
                cerrados += 1
            except psutil.Error:
                pass
    return cerrados

def ruta_pythonw():
    """pythonw = Python sin ventana. Mejor el atajo general (sobrevive a actualizaciones de Python)."""
    atajo = shutil.which("pythonw")
    if atajo and "windowsapps" not in atajo.lower():
        return atajo
    junto = os.path.join(os.path.dirname(sys.executable), "pythonw.exe")
    return junto if os.path.exists(junto) else None

def powershell(codigo, **variables):
    """Corre PowerShell pasándole los datos por variables de entorno (así no hay problemas de comillas)."""
    entorno = dict(os.environ, **variables)
    r = subprocess.run(["powershell", "-NoProfile", "-NonInteractive", "-Command", codigo], env=entorno,
                       capture_output=True, text=True, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    if r.returncode != 0:
        raise RuntimeError((r.stderr or r.stdout).strip())
    return r.stdout.strip()

def arrancar_oculto(pythonw):
    flags = getattr(subprocess, "DETACHED_PROCESS", 0) | getattr(subprocess, "CREATE_NEW_PROCESS_GROUP", 0)
    for extra in (getattr(subprocess, "CREATE_BREAKAWAY_FROM_JOB", 0), 0):  # que no muera al cerrar esta ventana
        try:
            subprocess.Popen([pythonw, SCRIPT, "--oculto"], cwd=CARPETA, creationflags=flags | extra, close_fds=True,
                             stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            return True
        except OSError:
            continue
    return False

def instalar_inicio():
    if sys.platform != "win32":
        sys.exit("Esto es solo para Windows. En Linux usá un servicio de systemd o el autostart del escritorio.")
    pythonw = ruta_pythonw()
    if not pythonw:
        sys.exit("No encuentro pythonw.exe (Python sin ventana). ¿Python está instalado de python.org?")
    n = cerrar_otros_monitores()
    if n:
        print(f"Cerré {n} proceso(s) del monitoreo que estaban abiertos.")
    lnk = powershell(
        "$d=[Environment]::GetFolderPath('Startup');"
        "Remove-Item (Join-Path $d 'servocraneo.cmd') -ErrorAction SilentlyContinue;"
        "$l=Join-Path $d 'Servo-craneo.lnk';"
        "$s=(New-Object -ComObject WScript.Shell).CreateShortcut($l);"
        "$s.TargetPath=$env:SC_OBJ; $s.Arguments=$env:SC_ARGS; $s.WorkingDirectory=$env:SC_DIR;"
        "$s.Description='Servo-craneo: manda las estadisticas de la PC a la placa'; $s.Save(); $l",
        SC_OBJ=pythonw, SC_ARGS=f'"{SCRIPT}" --oculto', SC_DIR=CARPETA)
    print(f"Arranque con Windows listo: {lnk}")
    if not arrancar_oculto(pythonw):
        sys.exit("No pude arrancarlo ahora; va a arrancar solo la próxima vez que inicies Windows.")
    fin = time.time() + 10
    while not monitor_corriendo() and time.time() < fin:
        time.sleep(0.3)
    if not monitor_corriendo():
        sys.exit(f"Lo lancé pero no quedó corriendo. Mirá {RUTA_LOG}")
    print("Ya está corriendo en segundo plano, sin ventana. Espero unos segundos a ver qué pasa...\n")
    time.sleep(9)
    try:
        with open(RUTA_LOG, encoding="utf-8") as f:
            print("".join(f.readlines()[-8:]))
    except OSError:
        pass
    print("Para frenarlo: detener_monitor.bat   Para que no arranque más con Windows: quitar_arranque.bat")

def detener(quitar_inicio=False):
    antes = monitor_corriendo()
    n = cerrar_otros_monitores()
    if monitor_corriendo():
        print("No pude detenerlo. Probá reiniciar la PC.")
    elif antes or n:
        print("Monitoreo detenido. La placa va a mostrar \"SIN ENLACE\" en unos segundos.")
    else:
        print("No había ningún monitoreo corriendo.")
    if quitar_inicio and sys.platform == "win32":
        powershell("$d=[Environment]::GetFolderPath('Startup');"
                   "Remove-Item (Join-Path $d 'Servo-craneo.lnk'),(Join-Path $d 'servocraneo.cmd') -ErrorAction SilentlyContinue")
        print("Listo: ya no arranca con Windows. Para volver a ponerlo: arrancar_con_windows.bat")
    elif sys.platform == "win32":
        print("Va a volver a arrancar solo la próxima vez que inicies Windows (para que no: quitar_arranque.bat).")

def hilo_teclado(conexion):
    atajos = {"p": "!p", "d": "!demo", "i": "!info", "l": "!l", "u": "!u", "?": "?"}
    for linea in sys.stdin:
        linea = linea.strip()
        if not linea:
            continue
        if linea.lower() == "q":
            os._exit(0)
        if linea[0] in "!?":
            comando = linea
        elif re.fullmatch(r"[bB]\d{1,3}", linea):
            comando = "!" + linea.lower()
        elif linea.lower() in atajos:
            comando = atajos[linea.lower()]
        else:
            print("  (p = página, d = demo, i = info, b120 = brillo, l = linterna, u = UV, !algo = comando, q = salir)")
            continue
        conexion.enviar(comando + "\n")

def main():
    ap = argparse.ArgumentParser(description="Envía las estadísticas de la PC al servo-cráneo")
    ap.add_argument("--usb", action="store_true", help="solo por cable USB")
    ap.add_argument("--puerto", help="puerto serie (ej. COM5 o /dev/ttyUSB0)")
    ap.add_argument("--wifi", action="store_true", help="enviar por WiFi, buscando la placa en la red")
    ap.add_argument("--ip", help="enviar por WiFi a esta IP")
    ap.add_argument("--configurar-wifi", action="store_true", help="cargarle la red WiFi a la placa (por USB)")
    ap.add_argument("--mostrar", action="store_true", help="solo mostrar los datos, sin enviar")
    ap.add_argument("--intervalo", type=float, default=INTERVALO, help="segundos entre envíos (por defecto 2)")
    ap.add_argument("--oculto", action="store_true", help="en segundo plano: sin teclado, anota todo en servocraneo.log")
    ap.add_argument("--instalar-inicio", action="store_true", help="Windows: correr oculto y arrancar con Windows")
    ap.add_argument("--detener", action="store_true", help="frenar el monitoreo que esté corriendo")
    ap.add_argument("--quitar-inicio", action="store_true", help="frenarlo y sacar el arranque con Windows")
    args = ap.parse_args()

    if args.instalar_inicio:
        return instalar_inicio()
    if args.detener or args.quitar_inicio:
        return detener(quitar_inicio=args.quitar_inicio)
    if args.oculto:  # con pythonw no hay consola: todo lo que se imprime va a la bitácora
        sys.stdout = sys.stderr = Bitacora(RUTA_LOG)
        print("Servo-cráneo: monitoreo en segundo plano")

    if args.configurar_wifi:
        return configurar_wifi(args)
    if not args.mostrar and not tomar_candado():
        print("Ya está corriendo el monitoreo (seguramente en segundo plano, sin ventana).\n"
              "  Para frenarlo: detener_monitor.bat")
        sys.exit(0 if args.oculto else 1)
    if args.mostrar:
        conexion = SinEnviar()
        print("Modo prueba: solo muestro los datos")
    elif args.wifi or args.ip:
        conexion = ConexionWifi(args.ip)
    elif args.usb or args.puerto:
        conexion = ConexionUSB(args.puerto)
        if not conexion.abrir():
            print("No encontré la placa por USB todavía; sigo intentando (enchufala en el USB marcado COM)...")
    else:
        conexion = ConexionAuto()

    medidor = Medidor()
    time.sleep(0.5)
    primera = medidor.linea()
    if "T=" not in primera:
        print("Aviso: no pude leer la temperatura de la CPU.")
        if sys.platform == "win32":
            print("  Abrí LibreHardwareMonitor como administrador (y activá Options > Remote Web Server > Run).")
    elif medidor.fuente_temp:
        print(f"Temperaturas desde {medidor.fuente_temp}")
    if not args.oculto:
        print("Ctrl+C o q para salir.   p = página, d = demo, i = info, b120 = brillo, l = linterna, u = UV\n")
        threading.Thread(target=hilo_teclado, args=(conexion,), daemon=True).start()
    demo_apagado = bool(args.mostrar)
    enviando = False
    while True:
        try:
            if not demo_apagado:  # si quedó el !demo prendido desde el monitor serie, la placa ignoraría los datos reales
                demo_apagado = conexion.enviar("!demo0\n")
            linea = medidor.linea()
            if conexion.enviar(linea):
                if not args.oculto:
                    print(linea.strip())
                elif not enviando:
                    print("Enviando datos:", linea.strip())
                enviando = True
            elif enviando:
                print("Se cortó el envío; sigo intentando...")
                enviando = False
        except Exception as e:  # que un error raro no frene el monitoreo
            print("Error:", repr(e))
        time.sleep(args.intervalo)

if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("\nLoado sea el Omnissiah. ¡Chau!")
