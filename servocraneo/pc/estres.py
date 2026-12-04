"""Prueba de esfuerzo escalonada para el servo-cráneo: la CPU sube de a 20 % cada 5 segundos.

Usar:  python estres.py        (escalones de 5 s: 20 %, 40 %, 60 %, 80 % y 100 %; en total 25 s)
       python estres.py 3      (escalones de 3 s, o los segundos que quieras)
Ctrl+C lo corta antes.

Así se ven pasar los colores del esfuerzo de la CPU: verde, azul (desde 35 %), morado (desde 65 %) y rojo
(desde 80 %). Ojo: la temperatura también cuenta, así que el cráneo puede cambiar de color un poco antes.
"""
import multiprocessing as mp
import sys
import time

PERIODO = 0.1      # cada núcleo trabaja una parte de cada décima de segundo y descansa el resto
PASO_PCT = 20

def quemar(carga, parar):
    x = 1
    while not parar.is_set():
        inicio = time.perf_counter()
        ocupado = PERIODO * carga.value
        while time.perf_counter() - inicio < ocupado:
            for _ in range(2000):
                x = (x * 1103515245 + 12345) % 2147483648
        resto = PERIODO - (time.perf_counter() - inicio)
        if resto > 0:
            time.sleep(resto)

def color(pct):
    if pct >= 80:
        return "ROJO"
    if pct >= 65:
        return "MORADO"
    if pct >= 35:
        return "AZUL"
    return "VERDE"

if __name__ == "__main__":
    escalon = float(sys.argv[1]) if len(sys.argv) > 1 else 5
    n = mp.cpu_count()
    carga = mp.Value("d", 0.0, lock=False)
    parar = mp.Event()
    niveles = list(range(PASO_PCT, 101, PASO_PCT))
    print(f"Subiendo la carga de los {n} núcleos de a {PASO_PCT} % cada {escalon:.0f} s "
          f"(en total {len(niveles) * escalon:.0f} s). Ctrl+C para cortar.\n")
    procesos = [mp.Process(target=quemar, args=(carga, parar), daemon=True) for _ in range(n)]
    for p in procesos:
        p.start()
    try:
        for pct in niveles:
            carga.value = pct / 100
            fin = time.time() + escalon
            while (falta := fin - time.time()) > 0:
                barra = "#" * (pct // 5) + "." * (20 - pct // 5)
                print(f"\r  [{barra}] {pct:3d} %   el cráneo debería ir en {color(pct):<6s}   quedan {falta:3.0f} s ",
                      end="", flush=True)
                time.sleep(min(1.0, falta))
            print()
    except KeyboardInterrupt:
        print()
    finally:
        parar.set()
        for p in procesos:
            p.join(timeout=2)
            if p.is_alive():
                p.terminate()
    print("Listo: la CPU vuelve a la calma.")
