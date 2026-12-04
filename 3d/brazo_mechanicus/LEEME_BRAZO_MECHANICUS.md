# Brazo Mechanicus para el servocráneo

Es un brazo estilo lámpara que se sujeta con una prensa al borde del escritorio. Tiene dos tramos de 20 cm entre ejes, así que el cráneo llega a unos 40 cm del borde.

- **Estilo:** pistones hidráulicos, mangueras acanaladas, remaches, ventanas en ojiva, franjas de peligro y perillas en forma de engranaje.
- **Todo impreso:** también los bulones y las tuercas. Lo único metálico son los 2 tornillos M3 × 20 que ya usaba el pie de escritorio.

Imágenes incluidas: `brazo_armado.png` (armado), `brazo_detalles.png` (de cerca), `brazo_poses.png` (posiciones de ejemplo) y `brazo_piezas.png` (cómo va cada pieza en la cama).

## Cómo trabaja

Cada articulación son dos discos cara contra cara con **36 dientes**. Una perilla-bulón Ø16 los aprieta contra una tuerca impresa.

- Los dientes son los que sostienen el peso, no la fricción: apretada a mano, la articulación no cede.
- **Para mover:** aflojá la perilla **una vuelta**, separá un poco las piezas, girá (traba cada **10°**) y volvé a apretar a mano.
- Cada pieza va en su propia "capa", en escalera. Por eso los tramos se cruzan sin chocar.

| Articulación | Se traba con | Recorrido |
|---|---|---|
| Giro de la torre | perilla-tuerca alta, arriba de la prensa | 360° (por fricción) |
| Hombro | perilla de unión | unos 270° (de 40° bajo la horizontal de un lado a 50° bajo la del otro) |
| Codo | perilla de unión | ±160° (los tramos se pueden plegar casi uno sobre otro) |
| Muñeca | perilla de unión | ver nota |
| Giro del cráneo | perilla chica bajo el plato | 360° (por fricción) |

**Nota sobre la muñeca:** el cráneo siempre va arriba del brazo. Con el plato horizontal, el último tramo puede llegar desde abajo o de costado, pero no bajando empinado: hasta unos 30° si el brazo sale hacia afuera, y nada si vuelve hacia la prensa. Para que el cráneo mire hacia abajo, inclinás la muñeca.

## Piezas a imprimir (todas sin soportes)

Los STL ya vienen orientados como van en la cama.

| Archivo | Cant. | Cómo va en la cama | Medidas (mm) |
|---|---|---|---|
| `tramo.stl` | **2** | de canto, con el canal del cable abajo | 244 × 19 × 40 |
| `torre.stl` | 1 | parada, base abajo | 82 × 82 × 110 |
| `cabezal.stl` | 1 | plato abajo | 104 × 81 × 58 |
| `prensa.stl` | 1 | acostada, con la "C" sobre la cama | 96 × 88 × 51 |
| `montura.stl` | 1 | parada, base abajo (reemplaza al pie del cráneo) | 64 × 66 × 53 |
| `perilla_union.stl` | **3** | perilla abajo, bulón para arriba | 48 × 48 × 50 |
| `perilla_craneo.stl` | 1 | perilla abajo | 36 × 36 × 42 |
| `perilla_prensa.stl` | 1 | perilla abajo | 48 × 48 × 76 |
| `perilla_tuerca.stl` | 1 | plana | 36 × 36 × 20 |
| `bulon_torre.stl` | 1 | cabeza abajo | 24 × 28 × 49 |
| `tuerca.stl` | **4** | plana | 24 × 28 × 11 |
| `zapata.stl` | 1 | plana | 34 × 34 × 8 |

- **Cama chica:** el tramo mide 244 mm. En una cama de 220 × 220 entra en diagonal.
- **Material:** PETG, todo. En total son unos 750 g.
- **Piezas del brazo** (tramos, torre, cabezal, prensa, montura): capa de 0,2 mm, 4 paredes y 40 % de relleno.
- **Tornillería** (perillas, bulón, tuercas): capa de 0,16–0,2 mm y relleno al 100 %, o al menos 6 paredes. Así la rosca sale fuerte.
- **PETG bien pegado:** imprimí a 240–250 °C, con poco ventilador (30 % o menos) y sin apurar. La fuerza del bulón depende de que las capas queden bien soldadas.
- **Ajuste de la rosca:** la rosca está hecha con juego para PETG. Si alguna entra dura, pasá el bulón por la tuerca varias veces antes de armar. Un poco de vela o grafito en la rosca ayuda.

## Armado

1. **Prensa.** Meté una tuerca por la ranura de la mandíbula de abajo: entra por la cara que tiene los remaches. Enroscá desde abajo la perilla de la prensa y poné la zapata en la punta, con el agujero hacia el bulón. Toma mesas de hasta unos 44 mm.
2. **Giro de la torre** (antes de poner la prensa en la mesa). Meté la cabeza del bulón de la torre en el hexágono de abajo de la mandíbula de arriba, con la rosca para arriba. Ensartá la torre y enroscá la perilla-tuerca arriba.
3. **Cómo reconocer las puntas del tramo.** Una punta tiene un hueco hexagonal atrás: es la de la **tuerca**. La otra no lo tiene: es la de la **perilla**.
4. **Hombro.**
   - Poné una tuerca en el hueco de atrás del disco de la torre.
   - Apoyá el tramo 1 delante del disco por la punta sin hueco, con dientes contra dientes.
   - Pasá una perilla de unión de adelante hacia atrás y enroscala en la tuerca.
5. **Codo.**
   - Tuerca en el hueco de atrás de la otra punta del tramo 1.
   - El tramo 2 va delante, por su punta sin hueco.
   - Perilla de unión desde adelante.
6. **Muñeca.**
   - Tuerca en el hueco de atrás de la punta libre del tramo 2.
   - El cabezal va delante.
   - Perilla de unión desde adelante.
7. **Montura.** Sacale el pie de escritorio al cráneo y atornillá la montura en su lugar, con los mismos 2 tornillos M3 × 20 desde adentro del cráneo. Apoyala en el plato del cabezal y enroscá desde abajo la perilla del cráneo, que pasa por el plato y entra en la rosca de la montura.
8. **Cable.** Abajo de cada tramo hay un canal donde el cable USB entra a presión (cables de 3,6 a 5 mm). Dejá un rulo flojo en cada articulación.
9. **A la mesa.** Calzá la prensa en el borde y apretá la perilla de abajo.

## Uso y cuidados

- Apretá siempre **a mano**: las roscas son de plástico y una llave las pasa de rosca.
- Si al girar una articulación la perilla se endurece, aflojala un poco más. Al girar, la rosca avanza un poquito.
- El giro del cráneo y el de la torre no tienen dientes: se traban por fricción, porque el peso no los hace girar.
