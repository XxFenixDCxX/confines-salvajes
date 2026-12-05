# Vesna — modelo y animación (traspaso, 2026-12-04)

## Decidido con el usuario
- Le falta la **pierna derecha, por encima de la rodilla**.
- Modo movimiento: muleta en la mano derecha (reposo, andar, correr).
- Modo arma: **muleta bajo la axila izquierda**, arma en la derecha; no corre.
- Primer cuerpo (ya sustituido): maniquí recortado (`SKM_Vesna`).
- Animaciones **propias, por código en C++**. Nada genérico descargado.
- Primero se termina la animación; **después, en sesión nueva, se define cómo es
  Vesna y se adapta todo**.

## Estado
- Todas aprobadas por el usuario (2026-12-04): reposo, andar y correr con muleta;
  guardia y avance con arma. Lo de "Mejorable" queda para la adaptación.
- Vídeos locales (ignorados por git): `Saved/vesna-*.mp4`.

## Cómo funciona
- `Vesna/VesnaGait.cpp`: una función por marcha (`CrutchIdle`, `CrutchWalk`,
  `CrutchRun`, `CombatIdle`, `CombatWalk`) que devuelve objetivos (tobillo,
  contera, cadera, tronco, manos). `Evaluate` las mezcla.
- `Vesna/VesnaAnimInstance.cpp`: coloca el esqueleto del maniquí sobre esos
  objetivos (IK de dos huesos) y busca el suelo bajo pie y contera.
- `Vesna/VesnaStanceComponent`: modos, velocidades, zancadas (andar 105, correr
  210, arma 125 cm) y orientación de la muleta.
- Espacio de la malla: +Y delante, +X izquierda, suelo en Z = 0.
- En los apoyos, pie y contera retroceden lo mismo que avanza el cuerpo: si se
  cambia una zancada o una velocidad no patinan, pero cambia la cadencia.

## Aspecto de Vesna (elegido por el usuario, 2026-12-04)
- Menuda y fibrosa, brazos y hombros marcados por años de muleta.
- Cara seria y observadora, piel curtida, alguna marca.
- Pelo corto a la mandíbula.
- Túnica hasta medio muslo, remendada, con cinturón ancho.
- Bota alta con polaina reforzada hasta la rodilla; nunca piel al aire en pie ni
  pierna (Hurgadores).
- Paleta de tierras apagadas con un solo acento: pañuelo rojo óxido.
- **Dos aspectos**:
  - **18 años, huertos** (hasta que se va con Aldric): sin mochila ni bestiario.
  - **20 años, mercader** (desde que decide irse): mochila alta con armazón y manta,
    bestiario, y **espada y ballesta visibles en la mochila**.
- Muñón: pernera doblada y atada con cordel.
- **Bocetos de la segunda ronda aprobados** (2026-12-04): mochila estrecha, manta a
  la altura de los hombros, empuñadura sobre el hombro derecho, bestiario en la
  cadera izquierda, delantal a los 18.
- **Armas en la espalda** (pedido por el usuario): el arma que empuña no puede verse
  en la mochila. Con espada, la ballesta sigue en la espalda; con ballesta, la
  espada; en modo muleta, las dos. Al cambiar, una animación la **coge** de la
  espalda (y la devuelve); nada de aparecer o desaparecer de golpe.
- Ojo al construir: la mochila no debe chocar con brazos ni muleta. Espada,
  ballesta, mochila y bestiario, como piezas separadas del cuerpo.

## Modelo actual (2026-12-04, aprobado en el juego)
- Base: Quaternius **Universal Base Characters** y **Modular Character Outfits -
  Fantasy**, versiones Standard gratuitas, **CC0**. Zips en `~/Downloads`,
  extraídos en `Saved/Terceros/` (ignorado por git). Blender 5.3.0 (Homebrew).
- `Tools/adaptar_vesna.py` monta los dos aspectos en Blender y, con `exportar`,
  escribe las piezas (`Cuerpo`, `Huertos`, `Mercader`, `Bota`, `Pie`, `Espada`,
  `Ballesta`, `Virote`, `Cuerda`, `BotaSuelta`) en
  `Saved/VesnaModelo/export/`. Uso en la cabecera del script.
- `Tools/importar_vesna.py` las reimporta en `/Game/Vesna/Modelo` (commandlet).
- `VesnaStanceComponent` usa `Cuerpo` como malla y cuelga el resto como piezas
  que siguen su pose. Aspecto por defecto: mercader; `-VesnaHuertos` fuerza huertos.
- El diseño de las manos está aprobado (puño derecho ya cerrado en la malla).
- Esqueleto con los nombres del maniquí, sin `spine_04/05`: el código reparte el
  giro del tronco entre las vértebras que haya. Cadera 93,2 cm, rodilla 53,5,
  tobillo 7,1 (`VesnaGait::AnkleHeight`); brazos unos 4 cm más cortos.

- La bota va aparte del cuerpo (aprobado, 2026-12-05): `Bota` (calzada), `Pie` (pie descalzo
  con la pernera remangada) y `BotaSuelta` (malla estática, origen en el tobillo). El gesto está
  en `Vesna/VesnaBoot`; ver `design/encuentro-hondoval.md`.

## Al cambiar de cuerpo
1. Mantener los nombres de hueso del maniquí; si no, adaptar `VesnaAnimInstance`.
2. Reajustar medidas: tobillo, pivotes de talón y almohadilla (`PlaceFoot`),
   `CrutchLength`, `ArmpitOffset`, `GripOffset`, posiciones de manos.
3. Muleta: las dos piezas telescópicas miden 87 cm plegadas (`CrutchLength`);
   revisar el vástago (`Tools/muleta_telescopica.py`) si cambia la altura de la axila.
4. Capturar y revisar: `Tools/captura_vesna.py`.

## Muleta telescópica (aprobada, 2026-12-05)
- Elegida por el usuario frente a una muleta de axila fija de una pieza.
- `Tools/muleta_telescopica.py` parte el OBJ en `MuletaBaja` (contera, fuste, collar
  y cuña) y `MuletaAlta` (travesaño en T y vástago con agarre de cuerda);
  `Tools/importar_muleta.py` las deja en `/Game/Vesna/Props/Telescopica`.
- `PlantCrutch` pone la baja desde la contera y la alta desde la mano o la axila,
  las dos a escala fija: el vástago desliza (~35–43 cm fuera en guardia).
- El apoyo de la axila se acercó 3 cm al cuerpo (`ArmpitOffset`): antes la parte
  alta quedaba dentro del brazo.
- La cuña es decorativa (sin animación de ponerla).

## Siguiente tanda (pedida el 2026-12-05)
Terminada: probada por el usuario en el editor (2026-12-05), con bordes de prueba
para trepar, y subida a `main`. Pueden salir más mecánicas. Mando sin probar.

### Ataque y disparo
Hecho y **aprobado en vídeo** (2026-12-05). Por código, apoyada en la muleta y el pie,
sin desplazarse: golpeando o recargando no anda ni salta.

| Control | Movimiento | Duración |
|---|---|---|
| Clic izq. (mando `RT`) | Espada, tajo diagonal: sube sobre el hombro derecho, corta abajo a la izquierda girando el tronco y vuelve a guardia | 0,7 s |
| Segundo clic antes de volver | Revés: desde abajo a la izquierda, corte horizontal hacia la derecha | 0,6 s |
| Mantener clic izq. | Estocada: recoge el codo, carga en la muleta y lanza la punta con el cuerpo | 0,9 s |
| Mantener clic der. (`LT`) | Ballesta, apuntar: algo de lado, a la altura del ojo, brazo casi extendido; avanza despacio | 0,3 s |
| Clic izq. apuntando | Disparo: retroceso corto de muñeca y hombro, sale un virote visible | 0,3 s |
| Automática tras disparar | Recarga a una mano, parada: la muleta aguanta sola en la axila, engancha el estribo en un gancho del cinturón, empuja para tensar y la izquierda pone el virote | 1,6 s |

La espada ya hace daño y rebota al chocar, y el virote hace daño y se queda clavado (ver
`design/encuentro-hondoval.md`); no hay mira en pantalla.

- `Vesna/VesnaCombat`: botones y tiempos (el tajo sale al soltar, para distinguirlo de
  la estocada). `Vesna/VesnaAttack.cpp`: las posturas. `Vesna/VesnaBolt`: el virote.
- Tajo, revés y recarga van referidos al tronco o la cadera; la estocada y apuntar, al
  espacio de la malla, para que salgan rectos al frente.
- La ballesta engancha **la cuerda** (no el estribo) en el gancho delantero derecho del
  cinturón: así al empujarla hacia abajo se tensa. Tres virotes de repuesto en la
  correa izquierda (no se gastan). La cuerda es una pieza aparte (`Cuerda`) que el juego
  estira; el virote, `Virote`.
- Apuntando solo avanza, a 70 cm/s, mirando hacia la cámara.
- Captura: `-VesnaShots -VesnaAtaque` y `-VesnaShots -VesnaRecarga`.
- Sin probar: gatillos del mando.

### Agacharse
Hecho y **aprobado en vídeo** (2026-12-05), como base del sigilo. Reptar queda fuera.

| Control | Postura |
|---|---|
| Toque de `C` (mando `B`) | Agacharse o levantarse. Con muleta: cadera baja y muleta abierta como tercer apoyo; avanza a 55 cm/s adelantando muleta y deslizando el pie. Con arma: muleta recogida bajo la axila; puede apuntar y disparar |
| Mantener `C` estando quieta | Rodilla a tierra: baja la muleta con la mano y la suelta cerca del suelo, a un lado. Un toque o querer andar vuelve a agachada |

- Correr la levanta; agachada no salta. La cápsula pasa de 90 a 64 de media altura y la cámara baja suave.
- De rodillas: sin arma, las dos manos cuelgan relajadas (el puño derecho de la malla se abre copiando
  en espejo los dedos izquierdos, `RelaxRightHand`); con espada, la izquierda igual; con ballesta, la
  izquierda la sujeta bajo la cureña y al apuntar envuelve la empuñadura.
- Captura: `-VesnaShots -VesnaAgachada`. Vídeo local: `Saved/vesna-agachada.mp4`.
- Sin probar: botón `B` del mando.

### Trepar
Hecho y **aprobado en vídeo** (2026-12-05). `Espacio` ante un borde trepable; sin borde, salta como siempre.
Si lleva arma la guarda, se levanta si estaba agachada y se arrima. Mientras trepa no atiende a nada más.

| Altura del borde | Movimiento |
|---|---|
| 45–110 cm (hasta la cintura) | Levanta la muleta de lado, la deja arriba, se vuelve de espaldas, se sienta en el borde y gira la pierna; coge la muleta, la arrastra adentro y queda rodilla en tierra |
| 111–205 cm | Alarga la muleta y la sube (saltito si no llega), agarra el canto (otro saltito por encima de 180), se iza empujando con el pie, mete el codo, rueda sobre la cadera arrastrando la muleta y recoge la rodilla |

Al final recoge la muleta con el gesto de rodilla a tierra y se pone en pie.

- **Marcar un borde**: etiqueta de actor `Trepable`. Además pide cara de frente (hasta 50°), arriba plano,
  150 cm de fondo libre y hueco para ponerse en pie.
- La muleta nunca se mueve sola ni entra en la pared: se queda donde la suelta y solo la mueve la mano
  que la agarra (lo comprueba `Vesna.Trepar`).
- `Vesna/VesnaClimb`: posturas de paso por código en el espacio del borde. `Vesna/VesnaClimbComponent`:
  busca el borde, la arrima y mueve el cuerpo.
- Captura: `-VesnaShots -VesnaTrepar` (con `-VesnaCerca`, las manos). Crea los bloques al vuelo.
  Vídeo local: `Saved/vesna-trepar.mp4`.
- Todavía no hay bordes marcados en ningún nivel. Sin probar: el mando.

### Recibir daño
**Aprobado en vídeo** (2026-12-05). Reacción por código encima de la postura que tuviera, con
los apoyos quietos; detalle en `design/encuentro-hondoval.md`.

- `VesnaGait` (`Struck`, `ApplyHurt`): aguanta la postura base y se encoge hacia el lado
  contrario al golpe; con espada, la hoja se abre hacia fuera para que la cabeza no caiga sobre ella.
- `VesnaAttack` (`ApplyReload`) y `VesnaCombat` (`Stun`): recarga cortada y repetida.

### Caer
**Aprobada en vídeo** (2026-12-05), al segundo intento: la primera versión se rechazó porque
los brazos quedaban retorcidos o se metían en el cuerpo. Detalle en `design/encuentro-hondoval.md`.

- Un brazo que ya no sujeta nada se describe con `FVesnaLimpArm`: hacia dónde caen codo y
  muñeca desde el hombro real y a qué altura quedan. La mano sigue al antebrazo.
- Al volver a resolver un brazo ya doblado hay que partir de los huesos sin doblar, o el
  giro del hombro se acumula.
- La malla de las mangas se abre por el hombro si el brazo se cruza mucho por delante con
  el tronco tumbado.
- Revisar los brazos ampliados y desde varios ángulos (`-VesnaVuelta`), no solo la distancia
  entre la muleta y el cuerpo: así se escapó la primera versión.

### Dashboard (`docs/`)
Dejar reflejado todo lo hecho y añadir vistas previas de cómo se va viendo. Ojo:
`.mp4`, `.png` y `.jpg` van por Git LFS (`.gitattributes`) y GitHub Pages no sirve
ficheros LFS; usar un formato fuera de LFS (p. ej. `.webp` o `.gif`) o resolverlo.

## Mejorable
- Codo derecho al correr: ajustado (menos rebote de cadera y vuelco del tronco, la
  contera pasa por fuera en vez de subir, mango algo más cerca), **aprobado**
  (2026-12-04). En llano el doblez máximo baja de 93° a 75° y el puño ya casi no
  se queda corto del mango (6,3 → 1,5 cm).
- Sacar y guardar el arma: gesto propio de ~1 s (`VesnaGait::DrawPhases`),
  **aprobado** como está (2026-12-05). Controles: `1` espada y `2` ballesta (cruceta
  izquierda/derecha); `Q` guarda o saca la última. La derecha pasa la muleta
  delante, la izquierda la sube a la axila y la derecha coge el arma de la espalda.
  Cambiar de arma devuelve una y saca la otra. No corre hasta recuperar la muleta.
- Armas (elegidas por el usuario): espada corta gastada de hierro mellado y ballesta
  pequeña de una mano, colgada ahora del costado derecho de la mochila. Cada una es
  una malla rígida que va en la espalda (`VesnaGait::Sheath`) o en la mano.
- A los 18 (huertos) no puede sacar armas.
- No hay animación de salto, ataque ni giro en el sitio.
- Mejoras del gesto pedidas tras aprobarlo (2026-12-05):
  - Brazo derecho antinatural al sacar y guardar la espada; revisar también la ballesta.
    **Rehecho y aprobado** (2026-12-05): posturas de paso propias de cada arma
    (`DrawArm` en `VesnaAnimInstance.cpp`), empuñadura de la espada girada 60° en
    su vaina y ballesta inclinada 30° hacia atrás en la espalda.
  - La espada no sale entera a lo largo de la vaina: desliza un tramo, gira por
    delante y puede atravesarla un instante.
    Sacarla recta pide ~58 cm y el brazo llega a ~30: hay que cambiar la vaina o la
    espada. El usuario eligió (2026-12-05) la **vaina abierta por un canto**: desliza
    28 cm, se inclina 18° y sale por el lado. **Aprobado** (2026-12-05).
  - La muleta se levanta del suelo unas décimas en el cambio de mano.
    **Corregido y aprobado** (2026-12-05): la contera pasa arrastrando por delante.
- Ataque y disparo: proponer cómo serán y que el usuario lo decida antes de construirlos.
- Sin probar a mano por el usuario: teclas `1`, `2` y `Q` (las capturas llaman a las
  funciones directamente).

## Técnica
- Compilar con el editor abierto: añadir `-NoHotReload -NoHotReloadFromIDE` a
  `Build.sh` y reiniciar el editor después.
- Unreal MCP: abrir el editor con `-ModelContextProtocolStartServer` **antes** de
  iniciar la sesión de Claude Code.
