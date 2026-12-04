# Servo-cráneo con consola: remix del cráneo portarrollos

Base: **"Servoskull: toilet paper"** de **Artem** (Creality Cloud), licencia **CC BY-NC-SA**.
Esta versión modificada se puede usar y compartir solo sin fines comerciales, dando crédito al autor original y con la misma licencia.

## Qué cambió respecto del original

- **Sin los brazos del papel higiénico.**
- **Pantalla en el ojo del engranaje.** Hay una ventana de 24.6 mm con las esquinas redondeadas y la pantalla queda hundida 5 mm. Va acostada, con los pines hacia la nariz, así la placa queda escondida.
- **LED rojo de 5 mm** en la lente del otro ojo.
- **Linterna y luz UV** en los dos cilindros del módulo de la sien, en diagonal arriba del ojo-pantalla:
  - Cilindro grande: LED de **10 mm** blanco (linterna).
  - Cilindro chico: LED **UV de 5 mm** (395 nm, o 365 nm si lo conseguís).
  - Los dos entran desde adentro del cráneo y frenan con su ceja. Les agregué un bisel para que la pared no quede finita.
- **Nuca completa.** La cara plana de atrás ahora es una bóveda redondeada, con la sutura lambdoidea marcada. Se saca para armar y se sostiene con 3 imanes.
- **Chasis interno.** Es una placa que se atornilla al cráneo con 4 M3 y tiene ventanas para los cables. La ESP32 va en una **cuna**: apoya en dos columnas, tiene guías y topes con aire y un **puente** atornillado que pasa sobre el módulo sin tocarlo. No se pega ni se aprieta. La placa va corrida de costado para que uno de sus USB-C quede justo sobre el agujero de abajo.
- **Pie de escritorio.** Se atornilla abajo y el cable baja por adentro del pie.
- El resto (águila, implantes, módulos, dientes, ranuras de la corona) queda igual que en el original. Se volvió a mallar a 0.4 mm.

## Piezas (en `servocraneo_craneo_stl.zip`, ya orientadas para imprimir)

| Pieza | Cómo imprimir |
|---|---|
| `craneo` | El borde de atrás en la cama, como el original. Soportes tipo árbol |
| `nuca` | El borde en la cama, la bóveda para arriba. Soportes tipo árbol solo adentro (la parte de arriba de la bóveda y las torres de los imanes) |
| `chasis_esp32` | Plano, con las columnas para arriba. Sin soportes |
| `pie_escritorio` | Parado sobre su base. Soporte solo en la salida del cable |
| `reten_pantalla` | Plano, con el rebaje para arriba |
| `puente_esp32` | Plano. Sin soportes |

La corona con pinchos sale del 3MF original, que no la toqué.

## Además vas a necesitar

- 2 tornillos M2 × 6 (retén de la pantalla) y 2 tornillos M2 × 8 (puente de la ESP32; × 6 también sirve).
- 4 tornillos M3 × 12 de cabeza avellanada (chasis).
- 2 tornillos M3 × 20 (pie).
- **6 imanes de neodimio de 6 × 3 mm** (3 pares) y pegamento instantáneo.
- LED rojo de 5 mm + resistencia de 220 Ω (ojo, pin 14).
- **Linterna:** LED blanco de 10 mm, resistencia de 68 Ω, transistor 2N2222 (o BC337) y resistencia de 1 kΩ.
- **UV:** LED UV de 5 mm, resistencia de 82 Ω, transistor 2N2222 y resistencia de 1 kΩ.
- Cables dupont hembra-hembra de 20 cm y termofusible.

## Conexión de la linterna y la UV

Los LEDs grandes consumen más de lo que da un pin de la ESP32, así que cada uno va con un transistor y se alimenta de 5 V:

```
5V ──[68 Ω]──(+ LED 10 mm −)── colector 2N2222        5V ──[82 Ω]──(+ LED UV −)── colector 2N2222
GPIO 15 ──[1 kΩ]── base                               GPIO 16 ──[1 kΩ]── base
GND ── emisor                                         GND ── emisor
```

Los pines se cambian en `config.h` (`PIN_LINTERNA`, `PIN_UV`). Para prender o apagar las luces:
- En `enviar_datos.py`, escribí **l** + Enter (linterna) o **u** + Enter (UV).
- O mandá por serie o UDP `!l`, `!l1`, `!l0`, `!u`, `!u1`, `!u0`.

La consola registra "LUMEN: ENCENDIDO" o "ESPECTRO UV: ACTIVO". **No mires la luz UV de frente.**

## Armado

1. **Pantalla** (ver `montaje_pantalla.png`). Va primero, con la nuca y el chasis afuera: se mete con la mano por la abertura de atrás del cráneo.
   - Enchufale antes los 7 cables dupont: afuera es mucho más fácil.
   - Metela en el bolsillo que está detrás del engranaje del ojo: el vidrio hacia adelante y **los pines hacia la nariz**. Empujala hasta que el vidrio apoye en el marco de adelante; mirá por el ojo que quede derecha.
   - Ponele el retén del lado contrario a los pines, con **el rebaje mirando a la pantalla**, y atornillalo a las dos torres con los 2 M2 × 6. El retén frena contra las torres y le deja 0,2 mm de aire: podés ajustar a fondo sin miedo a romperla. Si queda floja, un pedacito de cinta en el retén.
   - Pasá los cables hacia atrás, hacia donde va a ir el chasis.
2. **LEDs.** Metelos desde adentro: el rojo en la lente del ojo, el de 10 mm en el cilindro grande y el UV en el chico. Fijalos con termofusible y soldales cables largos.
3. **Imanes.** Antes de pegarlos, juntá cada par: así quedan con la polaridad correcta. Pegá uno de cada par en el chasis (en la cara de atrás) y el otro en la torre de la nuca que le toca.
4. **ESP32.** Enchufale los dupont y apoyala en la cuna del chasis: los pines hacia el chasis y los USB-C hacia abajo, entre las guías. Poné el **puente** sobre el módulo plateado y atornillalo a los dos postes con los 2 M2. El puente frena en los postes y le deja 0,3 mm de aire al módulo: la placa queda encerrada pero sin apretar. Sin termofusible: se saca sacando el puente. Conectá todo (ver `conexion.png` y el esquema de arriba).
5. **Rotación.** Como la pantalla va girada, la imagen sale de costado. Se arregla con el comando `!rot1` (o `!rot3` si sale cabeza abajo), por el monitor serie del Arduino IDE (antes corré `detener_monitor.bat`) o en la ventana de `iniciar_monitor.bat`. Queda guardado en la placa.
6. **Probar** con el cable USB-C por el agujero de abajo: entra en el USB-C de la **derecha** (mirando la placa del lado del módulo, con los USB abajo). Cualquiera de los dos sirve: el programa y el script de la PC andan por los dos.
7. **Cerrar.** Atornillá el chasis a las 4 torres con los M3 × 12 y apoyá la nuca: los imanes la sostienen.
8. **Pie.** Pasá el cable por el canal y atornillá el pie desde adentro con los 2 M3 × 20, antes de poner el chasis.

## Si algo no entra

Antes de imprimir el chasis, medí tu ESP32: está pensado para una placa de 25,4 × 62,7 mm (entra hasta 26,2 × 63,5). La ESP32 y la pantalla tienen aire alrededor, así que un poco de diferencia no importa.
