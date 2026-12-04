# Confines Salvajes — Referencias de assets 3D

> Estado: **12 categorías decididas** (revisadas y aprobadas en chat).
> Estilo objetivo: **3D low-poly/estilizado**, no realista. Resumen
> visual también disponible en el dashboard (`docs/index.html`,
> sección "Referencias visuales").

## Decidido ✅

### Personaje — Vesna (malla base)
- **Universal Base Characters** y **Modular Character Outfits - Fantasy** —
  Quaternius (versiones Standard gratuitas, CC0). Sustituyen a la malla de
  PolyOne Studio considerada antes. Montaje: `Tools/adaptar_vesna.py`.
  https://quaternius.com
- Las animaciones son propias, calculadas por código (Mixamo se probó
  y se rechazó). Ver `design/vesna-modelo-y-animacion.md`.
- Vestuario, amputación, mochila, armas y bestiario: construidos por el script.

### Bestiario — Hurgadores / Ecoraños / Lindesombra
- **Ultimate Monsters Pack** — Quaternius (gratis, CC0).
  https://sketchfab.com/3d-models/ultimate-monsters-pack-fd72e114d119488da71fe3a16f216c4f
- 50 criaturas con animaciones de ataque, muerte, correr, caminar,
  salto y más, ya incluidas.
- Cada monstruo se reskinea por separado para encajar con su hábitat
  de distrito (madriguera / cueva / emboscada forestal).

### Bestiario — Estampida gris
- **Low-Poly Horses Pack** — Amir (gratis).
  https://ahmedamirdev.itch.io/amir-low-poly-horses-pack
- Animaciones Idle, Walk, Run ya incluidas.
- Se usa solo como esqueleto/animación base — reskin a tono grisáceo
  y pétreo para que no lea como "caballo normal" (la forma genérica
  es intencionalmente un punto de partida, no el resultado final).

### Bestiario — Yugales
- **El dragón del propio LowPoly Animated Monsters** — Quaternius
  (mismo pack que arriba, gratis, CC0; tags incluyen "Dragons").
  https://quaternius.itch.io/lowpoly-animated-monsters
- Animaciones de vuelo, ataque y más ya incluidas.
- Reskin con motivos de la Ciudadela (guardia alada) — se descartó un
  pack aparte de monturas voladoras (CGTrader) porque el enlace dejó
  de funcionar y esto mantiene todo en la misma familia visual sin
  coste añadido.

### Entorno — Hondoval (aldea pobre)
- **Medieval Village MegaKit** — Quaternius (gratis, CC0, versión
  Standard con 60-70% de las piezas; versión Source de pago con el
  resto).
  https://quaternius.itch.io/medieval-village-megakit
- 300+ piezas modulares (muros, techos, escaleras, etc.), sin
  animaciones — entorno estático.
- Ambientado "a la pobre": menos props, paleta más apagada.

### Entorno — Salobre (aldea pesquera)
- **El mismo Medieval Village MegaKit** (arriba) para las casas, +
  **Pirate Kit, 70+ modelos** (Quaternius, gratis, CC0) para
  barcos/muelles/props costeros. Visor 3D en Sketchfab:
  https://sketchfab.com/3d-models/pirate-kit-70-models-52af2bc5ac5846ff84a0d671b897c0a2
  (descarga en https://quaternius.com)
- Incluye personajes animados; los barcos/muelles son props estáticos.
- Se descartó la primera opción (Modular Wooden Docks, de otro autor)
  en cuanto se encontró este pack del propio Quaternius — mantiene
  todo en la misma familia visual sin mezclar autores.

### Entorno — Vedamonte (bosque)
- **Stylized Nature MegaKit** — Quaternius (gratis, CC0).
  https://quaternius.itch.io/stylized-nature-megakit
- 110+ modelos (árboles, rocas, plantas), sin animaciones.
- También sirve como vegetación transversal para otros distritos.

### Entorno — Caldamina (minas)
- **LowPoly Modular Dungeon Pack** — Quaternius (gratis, CC0).
  https://quaternius.itch.io/lowpoly-modular-dungeon-pack
- Más de 45 assets modulares (muros, puertas, antorchas, barriles),
  sin animaciones — entorno estático. Misma familia visual que el
  resto.

### Entorno — Altiplana
- **LowPoly Crops Pack** — Quaternius (gratis, CC0).
  https://opengameart.org/content/lowpoly-crops-pack
  (descarga directa en OpenGameArt, no pasa por itch.io)
- Más de 100 modelos de cultivos, cada uno en 5 etapas de
  crecimiento.
- **+ LowPoly Farm Buildings** — Quaternius (gratis, CC0).
  https://quaternius.itch.io/lowpoly-farm-buildings
- 13 edificios de granja. Misma familia visual que el resto.

### Entorno — La Ciudadela
- **Castle Kit** — Kenney (gratis, CC0).
  https://opengameart.org/content/castle-kit
- 75+ objetos (murallas, torres, puertas, armas de asedio).
- **Autor distinto a Quaternius** (caso poco habitual) — se aceptó porque no existe ningún pack equivalente de
  Quaternius y el estilo flat-shaded es compatible con el resto.

### Prop — Fantasy Props MegaKit (armas y objetos varios)
- **Fantasy Props MegaKit** — Quaternius (gratis, CC0).
  https://quaternius.itch.io/fantasy-props-megakit
- Más de 200 props medievales: armas, herramientas, verduras,
  pociones, puestos de mercado, cofres, muebles y más — pack
  transversal para equipar interiores/combate en varios distritos.
- No incluye un modelo de muleta/bastón (se comprobó) — ver la
  entrada de la muleta de Vesna más abajo.

### Prop — Muleta/bastón de Vesna
- **Modelado a medida** (concept mesh propio, no viene de ningún
  pack de terceros): `design/assets/muleta-vesna-concept.obj` (+
  `.mtl`).
- Un bastón tosco e improvisado, no una muleta médica sofisticada
  (encaja con el distrito más pobre y con que "se lo fabricó ella
  misma"): palo de madera con una torcedura natural (no es un tubo
  perfecto), zona de agarre envuelta en cuerda/cuero, contera de
  metal reciclado abajo y un mango sencillo en forma de "T" arriba.
- Geometría octogonal low-poly (259 vértices, 272 caras), separada en
  3 grupos de material (`madera_reciclada`, `cuero_cuerda`,
  `metal_reciclado`) listos para texturizar o riguear en
  Blender/Unreal. Pensado como blockout — el fuste atraviesa el mango
  en T sin boolean limpio, a refinar a mano si hace falta.

## Visores 3D en el dashboard

El dashboard (`docs/index.html`, sección "Referencias visuales") incrusta
un visor 3D real (Sketchfab, rotar/zoom) para los assets que tienen una
página pública en Sketchfab: Hurgadores/Ecoraños/Lindesombra, Yugales
(mismo modelo que el anterior) y Salobre (Pirate Kit). El resto
(Vesna, Estampida gris, Hondoval, Vedamonte) no tiene una versión en
Sketchfab confirmada todavía, así que se queda como enlace directo al
pack hasta que aparezca una.

### Bestiario — Bracemar (tentáculos)
- **Tentacle Eye Monster** — Scrubmuffin (Sketchfab, gratis, **CC BY
  4.0**). https://sketchfab.com/3d-models/tentacle-eye-monster-e6279ed4b504415d92c18f6ba4994b53
- Se descartó usar el modelo entero (ojo + cuerpo demasiado
  realista/hiperdetallado para nuestro estilo) y también se descartó
  modelarlo a medida (se probó, ver nota de proceso abajo) — en su
  lugar se **reutilizan solo los tentáculos** del modelo, descartando
  el resto.
- Es una malla de render (393.6k triángulos / 197.1k vértices) sin
  riguear ni animar — hace falta, en Blender/Unreal (no disponible en
  esta sesión), (1) extraer solo la geometría de los tentáculos, (2)
  decimar/retopologizar a low-poly, y (3) aplicar un material plano
  (flat-shaded) a tono con el resto del bestiario.
- **Licencia CC BY 4.0: requiere atribución visible al autor
  (Scrubmuffin) en los créditos del juego.**
- *Nota de proceso:* antes de esta decisión se intentó modelar
  Bracemar a medida (misma técnica que la muleta de Vesna); el
  resultado funcionaba geométricamente pero no convenció — se
  prefirió partir de un asset real encontrado en internet, como el
  resto del bestiario.

## Notas de coherencia visual

Se priorizó mantener todo dentro del catálogo de **Quaternius** (mismo
autor, misma paleta y nivel de detalle) siempre que fue posible, en
vez de mezclar varias fuentes con estéticas distintas — esto surgió
tras comparar la aldea pesquera (pack de otro autor) con la aldea
medieval y notar que desentonaba visualmente. Las únicas piezas que
no son de Quaternius (caballos de Amir, muelles
de loafbrr) se tratan como base de forma/animación a reskinear, no
como assets finales tal cual.
