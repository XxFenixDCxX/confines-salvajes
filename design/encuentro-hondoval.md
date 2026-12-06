# Primer encuentro en Hondoval

Etapa actual (cada tanda en rama nueva desde `main`), en este orden: vida y daño, el Hurgador y
Hondoval en bloques.

## 1. Vida y daño (diseño aprobado, 2026-12-05)

| | Valor |
|---|---|
| Vida de Vesna / del blanco | 100 / 100 |
| Tajo / revés / estocada | 25 / 20 / 40 |
| Virote | 35 |
| Invulnerabilidad de Vesna tras un golpe | 0,8 s |

Decidido: barra de vida pequeña que solo aparece al recibir daño; sin curación (la vida
vuelve en el punto de control); la espada se frena y rebota contra lo sólido; al caer,
reaparece en el último punto de control.

| Parte | Estado |
|---|---|
| Salud común, blanco de pruebas y `Lvl_Pruebas` | Hecho y **aprobado** (2026-12-05) |
| Impacto de la espada con rebote | Hecho y **aprobado en vídeo** (2026-12-05) |
| Virote: daño y quedarse clavado en cuerpos | Hecho y **aprobado en vídeo** (2026-12-05) |
| Vesna recibe daño (se encoge hacia el lado contrario, corta apuntar y recargar, no trepando) | Hecho y **aprobado en vídeo** (2026-12-05) |
| Vesna cae: le falla el apoyo, suelta el arma, la muleta vuelca sobre la contera | Hecho y **aprobado en vídeo** (2026-12-05) |

### Cómo funciona lo hecho
- `Combat/CSHealthComponent`: vida sobre el daño de Unreal (`ApplyPointDamage`).
- `Combat/CSTrainingDummy`: saco en un poste; se vence con el golpe, enseña la vida, se
  rompe y a los 3 s aparece uno entero. Un tope impide arrimarse más de lo que alcanza
  la espada en guardia.
- `Vesna/VesnaSword` y `UVesnaStanceComponent::TraceBlade`: si la hoja choca, busca
  dentro del fotograma el instante en que toca, deja ahí la pose antes de dibujarla,
  hace el daño (una vez por golpe) y rebota en 0,42 s. Sin chocar, los golpes no cambian.
- `Vesna/VesnaBolt`: da en lo mismo que la espada (lo que bloquea `ECC_Visibility`), hace
  35 de daño y se engancha a la pieza o al hueso alcanzado. Entra 6 cm (el hierro entero);
  de refilón se endereza hasta 50° de la perpendicular. Si el blanco cae encima, el suelo
  lo hunde; el blanco nuevo aparece sin virotes. Captura: `-VesnaShots -VesnaVirote`
  (`-VesnaCerca` para verlos de cerca). Vídeo local: `Saved/vesna-virote.mp4`.
- Nivel: `/Game/Pruebas/Lvl_Pruebas`, creado con `Tools/crear_nivel_pruebas.py`.
- Captura: `-VesnaShots -VesnaGolpe` en ese nivel; cámara con `-VesnaCerca`,
  `-VesnaFrente` o `-VesnaIzquierda`. Vídeos locales: `Saved/vesna-golpe*.mp4`.

### Vesna recibe daño
- Vida 100 en el personaje (`UCSHealthComponent`, `GraceTime` 0,8 s).
- La reacción dura 0,7 s: se para en seco y no anda, salta, trepa, ataca ni se agacha. Pie y
  contera no se mueven mientras aguanta; después los recoloca de uno en uno, por el aire.
  Agachada o de rodillas reacciona sin levantarse. En el aire baja primero el apoyo.
- Corta el tajo (rebota), el apuntar y la recarga. Si el virote no estaba puesto, la repite;
  si la cuerda ya estaba enganchada, solo coloca el virote. El que tenía en los dedos cae.
- Inmune durante toda la trepada, desde que se arrima al borde hasta que se pone en pie.
- `Combat/CSHealthBarComponent`: barra provisional abajo a la izquierda; aparece al recibir
  daño y se desvanece a los 3 s. El HUD se mejorará más adelante.
- `Combat/CSStrikingPost`: poste de pruebas que arma el brazo 0,9 s (en rojo), barre, quita
  20 y se detiene en el cuerpo. Está en `Lvl_Pruebas`. De rodillas, le da en la cabeza.
- Test `Vesna.Golpe`. Captura: `-VesnaShots -VesnaDano` (`-VesnaCerca`, `-VesnaCenital`,
  `-VesnaDelante`). Vídeo local: `Saved/vesna-dano.mp4`.
- Sin probar: golpe saltando o a medio sacar el arma, espada y virote contra el poste, mando.

### Vesna cae
- Con la vida a 0 se encoge, le cede la rodilla y queda tendida sobre la izquierda (lo de la
  espalda queda arriba). El pie aguanta plantado hasta que la cadera llega al suelo. En el
  aire, primero aterriza. No atiende a ningún control.
- Brazos: el de arriba, a lo largo del costado con la mano vencida sobre la cadera; el de
  abajo, estirado por el suelo hacia delante, palma arriba. Echado por delante del pecho,
  el hombro de la malla se abre: se descartó.
- Suelta el arma que llevara (cae y queda tumbada, sin resbalar) y la muleta, que vuelca
  sobre la contera y se apoya en lo que encuentre. Si ya estaba tumbada, no se mueve.
- Si no cabe, gira al caer (de 30° en 30°) buscando sitio libre de paredes, con suelo y sin
  tumbarse sobre la muleta.
- Fundido a los 2,9 s y reaparición a los 4 s en el último punto de control: vida entera,
  muleta en la mano, ballesta cargada.
- `Vesna/VesnaFall` (pose), `Vesna/VesnaFallComponent` (soltar, girar, fundido) y
  `Combat/CSCheckpoint` (volumen; todavía no hay ninguno puesto: se reaparece en la salida).
- Test `Vesna.Caida`. Captura: `-VesnaShots -VesnaCaida` en `Lvl_Pruebas` (`-VesnaCerca`,
  `-VesnaLado`, `-VesnaBajo`, `-VesnaCenital`, `-VesnaVuelta` rodea el torso, `-VesnaCorta`
  solo las dos primeras). Vídeos locales: `Saved/vesna-caida*.mp4`.
- Sin probar: pendientes, escaleras y cornisas, caer a medio sacar el arma o a medio tajo,
  mando.

### Conocido, sin corregir
- El revés solo sale si el tajo no choca: al rebotar se corta el combo.
- Apuntando pegada al blanco, la parte delantera de la ballesta se mete en el saco (la
  postura de apuntar no recoge el brazo; es de esperar lo mismo contra muros, sin capturar).
- No hay mira, y con la cámara del juego Vesna puede tapar lo que apunta.
- El blanco roto deja su tope invisible los 3 s que tarda en aparecer otro.
- Por las medidas, andando pegada a un muro la punta de la espada en guardia puede
  meterse en él (anterior a esta etapa; sin capturar).

## 2. El Hurgador (propuesta aprobada, 2026-12-05)
- Casi nunca se ve entero: hocico ciego y dos brazos articulados de ~2,5 m con garfio.
- Madriguera: aro de tierra apisonada en lágrima (~2,2 x 1,4 m) con surcos de 3 m hacia dentro.
- Ciclo: oculto → nota piel desnuda (tiembla la tierra) → asoma y tantea → lanza el garfio
  (aviso de 0,8 s, se puede esquivar) → arrastra. Unos 4 s para golpear el brazo y que
  suelte. Los golpes no lo matan: solo muere quemado desde dentro.
- Vesna va calzada: **se descalza a propósito** para hacerlo salir (pie descalzo, bota como
  pieza suelta y animación de quitársela). **Se la vuelve a poner con la misma tecla**
  (decidido, 2026-12-05): cuando quiera, mientras no la tenga enganchada.
- Para quemarlo, **de rodillas mete un hato con brea ardiendo**.
- Si la arrastra dentro, **cae y reaparece**.
- Modelo **propio, por script en Blender**. Animación por código (hay que animar a Vesna
  arrastrada y levantándose).
- Orden: primero el Hurgador en `Lvl_Pruebas`, aprobado por partes en vídeo; después el nivel.
- **Oído** (decidido, 2026-12-05), para que no sea pasivo: descalza la localiza fácil y va a por
  ella; calzada, si hace mucho ruido cerca, sale y también la atrapa.
- **Agarre** (decidido, 2026-12-05): Vesna no suelta la muleta; golpea el brazo con lo que lleve
  (espada: tres tajos; ballesta cargada: un virote; solo muleta: con la muleta) y se levanta
  apoyándose en ella.

### Modelo (aprobado en renders, 2026-12-05)
- `Tools/modelar_hurgador.py` (Blender) genera la madriguera y siete piezas rígidas: brazo y
  antebrazo (1,05 m cada uno), garfio, pinza, cuello (0,34 m, se repite), cabeza y mandíbula.
  Cada una con el origen en su articulación, alargada hacia +X y el lomo hacia +Z.
- Cabeza sin ojos, con escudos en el lomo y el morro rodeado de dedos carnosos.
- La boca de la madriguera es una superficie oscura a ras de suelo: no se agujerea el terreno.
- Renders locales en `Saved/hurgador-*.png`.

### Asomar y tantear (aprobado en vídeo, 2026-12-05)
- `Source/ConfinesSalvajes/Hurgador`: `FHurgadorMind` decide estados y posturas; `ACSHurgador`
  coloca las piezas. Test `ConfinesSalvajes.Hurgador.Asomar`.
- Nota a quien lleve la etiqueta `PielDesnuda` a menos de 5,5 m. Tiembla la tierra 1,4 s,
  asoma en 2,4 s (brazos y después cabeza) y tantea; 2,5 s sin rastro y se recoge en 1,8 s.
- Al tantear solo elige sitio para una mano cuando la levanta; posada no se desliza.
- Todavía no agarra, no choca con nada y no está puesto en ningún nivel.

### Oído y lanzamiento del garfio (aprobado en vídeo, 2026-12-05)
- Ruidos por `Combat/CSNoise`. Radios (editables en `UVesnaStanceComponent`): caer 5 m, correr
  4,5 m, golpe de espada o virote 4 m (suena donde pega), cuerda de la ballesta 3 m. Andar y
  agachada no suenan.
- La piel la sigue; un ruido solo da el sitio. Si los ruidos vienen seguidos, se adelanta a la
  trayectoria. Sigue pendiente 5,5 s.
- Lanzamiento: 0,8 s de aviso con el brazo en alto (desde 0,45 s ya no corrige), 0,24 s de
  vuelo y 0,9 s de recogida; 1,4 s entre uno y otro. Alcance: 55º a cada lado del frente, entre
  1,3 y 2,35 m del centro. Test `ConfinesSalvajes.Hurgador.Lanzar`.
- En vídeo solo se han visto los ruidos de correr y caer; los de las armas, sin probar en juego.
- El test no cuenta los surcos: algún garfio puede hundirse unos centímetros en sus crestas.

### Agarre y arrastre (aprobado en vídeo, 2026-12-05)
- `FHurgadorMind` (estados de arrastrar y soltar), `Vesna/VesnaDrag` (posturas) y
  `UVesnaDragComponent`. Tests `ConfinesSalvajes.Hurgador.Arrastrar` y `Vesna.Arrastre`.
- Engancha si el tobillo queda a menos de 30 cm del hueco del garfio. Arrastra 4,6 s a
  tirones y tarda 0,9 s en tragársela.
- Vesna golpea con el clic de atacar: tres golpes de espada o muleta, o un virote si la
  ballesta está cargada (se queda clavado en el antebrazo). Suelta, queda sordo 6 s.
- Si se la traga: fundido y reaparición en el último punto de control.
- **Daño** (aprobado en vídeo, 2026-12-05; para que escapar no salga gratis): 15 al engancharla y 5 en cada uno de los 4 tirones (editables en `ACSHurgador`).
  Sin vida deja de defenderse, se la lleva y reaparece.
- Conocido: la ballesta de la mochila puede hundirse unos centímetros en el suelo; al
  tragársela el tronco roza la punta de la boca; sigue sin colisión.

### Descalzarse (aprobado en renders y vídeo, 2026-12-05)
- `Vesna/VesnaBoot` (posturas), `UVesnaBootComponent`; test `ConfinesSalvajes.Vesna.Bota`.
- Tecla `B` (cruceta abajo del mando). Guarda el arma, se sienta, deja la muleta tumbada, suelta
  las tres hebillas, saca la bota y la deja de pie a su izquierda. Se levanta como tras el arrastre.
- La bota **se queda en el suelo**. Para calzarse hay que volver a menos de 2,5 m y pulsar: la
  rodea si hace falta, se coloca y repite el gesto al revés. Al reaparecer vuelve calzada.
- Descalza lleva la etiqueta `PielDesnuda` desde que la bota empieza a salir hasta que vuelve a entrar.
- Pide sitio libre para sentarse; si no lo hay, o la bota no está a mano, lo dice en pantalla.
- Un agarre o la caída cortan el gesto. Sentada cambiándose no se encoge al recibir daño, pero lo pierde.
- Conocido: al tirar, la pierna asoma un instante por el lado desabrochado; la bota suelta no
  choca; si la enganchan a mitad del gesto, la muleta saltaría a la mano.
- Sin probar: mando y la escena con el Hurgador y la bota real juntos (la etiqueta, solo en test).

### Boca y cuerpo sólidos (aprobado en vídeo, 2026-12-06)
- La boca la cierra un cerco invisible a 36 cm del contorno (el aro entero y sitio para la contera): ni se pisa ni se salta. No se sienta a descalzarse sobre ella y al caer procura no tenderse encima (esto, sin ver en juego).
- Asomado, brazos, cuello y cabeza paran a Vesna y, si se mueven contra ella, la apartan. El brazo que lanza no para a nadie desde el aviso hasta que suelta.
- Las armas chocan con la forma exacta de las piezas (colisión compleja en los assets; la pone `Tools/importar_hurgador.py`). No le quitan vida.
- Test `ConfinesSalvajes.Hurgador.Solido`. Captura: `-VesnaShots -VesnaSolido` (`-VesnaCenital`). Vídeos locales: `Saved/hurgador-solido.mp4` y `hurgador-cenital.mp4`.
- Sin comprobar: ballesta, espada en guardia y brazos de Vesna arrimada al máximo; mando.

### La quema (diseño aprobado, 2026-12-06; gesto de Vesna aprobado en vídeo, 2026-12-06; muerte sin construir)
- Solo **después de librarse de un agarre**: él se esconde herido y queda 12 s sin atender a nada. Si ella empieza a tiempo, el gesto se completa; si tarda, vuelve a notarla y el hato no se gasta.
- Tecla **`E`** (botón izquierdo del mando), una pulsación, a menos de 1,5 m del aro. Ella se coloca sola en el borde, a un lado o por la parte redonda, nunca por los surcos. Vale calzada o descalza; si no se puede, un texto dice por qué.
- **Lleva un hato preparado** colgado de la mochila (trapos y astillas negros de brea, con un cabo). Desaparece al usarlo; al reaparecer lo recupera salvo que él ya haya muerto. Se enciende con **pedernal y eslabón**.
- Gesto (~6 s): guarda el arma, rodilla a tierra con la muleta tumbada, deja el hato junto a la boca, dos golpes de eslabón (prende al segundo), lo empuja por el cabo y cae dentro, recoge la muleta, se levanta y retrocede.
- Muerte (~6 s): un segundo de silencio, resplandor, humo y temblor; salen cabeza y brazos ardiendo, azotan hacia los surcos y se desploman sobre el aro. Quedan los restos chamuscados con un hilo de humo. No revive aunque ella reaparezca.
- Fuego, humo y chispas: piezas low-poly propias movidas por código, con luz que parpadea.
- Modelos **aprobados en renders** (2026-12-06): `Tools/modelar_quema.py` (renders en `Saved/Quema/`) e `importar_quema.py` (`/Game/Hurgador/Quema`). El hato cuelga del costado izquierdo de la mochila.
- Orden, aprobando cada paso: modelos (renders) → gesto (vídeo) → muerte (vídeo) → todo seguido en `Lvl_Pruebas`.
- **Gesto construido** (`Vesna/VesnaBurn.{h,cpp}` y `VesnaBurnComponent`): ~7,3 s tras llegar a su sitio (a 80 cm del contorno, y se adelanta 18 cm al arrodillarse). La muleta se tumba **hacia atrás**, no hacia delante (se metería en la boca). Empuja el hato **por el cabo** sobre el aro hasta que cae. Sale un aviso «E · Quemar la madriguera» abajo en el centro mientras se puede. Si la tiran o la agarran a mitad, el hato vuelve a la mochila. Gamepad sin probar.

## 3. Hondoval en bloques
Nivel propio, por script: casa de Vesna → huertos con una madriguera vacía → linde con un
borde bajo y uno alto marcados `Trepable` → paso con surcos y salientes de refugio →
claro de la madriguera (encuentro y quema) → vuelta a la aldea. Puntos de control
(`Combat/CSCheckpoint`) en los huertos y antes del claro. Aprobado (2026-12-05).

## Prólogo: guion aprobado (2026-12-05), sin construir
Se construye después del nivel.

| # | Plano | Qué pasa | Dur. |
|---|---|---|---|
| 1 | Detalle, interior | Unas botas pequeñas junto a la puerta; una voz adulta repite la advertencia | 4 s |
| 2 | Detalle | Pies descalzos cruzan el umbral | 3 s |
| 3 | General | La niña corre por los huertos, con las dos piernas | 5 s |
| 4 | Medio, a su altura | Se para ante el aro en lágrima; no se lo cree | 4 s |
| 5 | Detalle | Pone un pie en el surco | 3 s |
| 6 | Desde dentro del agujero | Su silueta contra el cielo; algo se mueve delante | 3 s |
| 7 | Detalle | El garfio se cierra en el tobillo derecho | 2 s |
| 8 | Lateral | Cae y es arrastrada, clavando los dedos en la tierra | 5 s |
| 9 | Subjetivo | Alguien llega corriendo desde las casas | 3 s |
| 10 | Primer plano | La sujetan por los brazos; tiran de los dos lados | 4 s |
| 11 | Sobre quien la salva | Mira el agujero, mira la herramienta, decide | 3 s |
| 12 | Cielo | El golpe se oye, no se ve | 3 s |
| 13 | Detalle | La pierna y el surco desaparecen bajo tierra | 4 s |
| 14 | Corte | Años después: una sola bota, atada hasta la rodilla | 4 s |

Exige al Hurgador: garfio capaz de agarrar un tobillo, arrastre a velocidad variable, soltar
el cuerpo y llevarse la pierna, y cámara posible desde dentro de la madriguera. La niña
necesitará modelo y carrera a dos piernas propios. La salva **su madre, con una hoz**.
