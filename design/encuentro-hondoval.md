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

## 2. El Hurgador (esquema, sin aprobar en detalle)
- Casi nunca se ve entero: hocico ciego y dos brazos largos articulados con garfio.
- Madriguera: aro de tierra apisonada en forma de lágrima, con surcos hacia dentro.
- Oculto → nota piel desnuda → asoma y tantea → agarra el tobillo → arrastra. Los golpes
  le hacen soltar pero no lo matan: solo muere quemado desde dentro.
- Animación por código. De packs descargados, como mucho la malla.

Por decidir (recomendación primero):
- Vesna va calzada: se descalza a propósito para hacerlo salir / un golpe le rompe la
  polaina / rescata a alguien descalzo.
- Quemarlo: de rodillas mete un hato con brea ardiendo / virote incendiario.
- Si la arrastra dentro: cae / último forcejeo.
- Modelo: propio, por script en Blender / malla de Quaternius (habría que descargar el
  pack para elegirla; la web del autor dice CC0 y la ficha de Sketchfab marca CC BY).

## 3. Hondoval en bloques (esquema)
Nivel propio, por script: casa de Vesna → huertos con una madriguera vacía → linde con un
borde bajo y uno alto marcados `Trepable` → paso con surcos y salientes de refugio →
claro de la madriguera (encuentro y quema) → vuelta a la aldea.

## Prólogo: guion propuesto (sin aprobar ni construir)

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
necesitará modelo y carrera a dos piernas propios. Quién la salva está por decidir
(propuesta: su madre, con una hoz).
