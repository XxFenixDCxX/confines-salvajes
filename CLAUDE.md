# Confines Salvajes — Contexto del proyecto

> Este fichero lo lee Claude Code automáticamente al abrir el repo, en
> cualquier máquina (Mac o Windows). Mantenlo actualizado: es la
> memoria persistente del proyecto entre sesiones y entre dispositivos.

## Qué es esto
- **Motor**: Unreal Engine 5.8.4 — misma versión en todas las máquinas, no actualizar sin avisar/anotar aquí.
- **Género / premisa**: RPG de acción/aventura narrativo. Mundo dominado por monstruos, dividido en distritos controlados a distancia por la Ciudadela. Vesna, mercader tullida del distrito más pobre, recopila un bestiario mientras descubre que los monstruos son una herramienta de control, no una plaga natural. Ver `design/historia.md` para el documento completo.
- **Plataformas objetivo**: Windows (confirmado). [resto por confirmar]
- **Desarrollo**: principalmente en MacBook Air M1; sincronizado vía GitHub + Git LFS con una torre Windows para builds/pruebas en esa plataforma.
- **Estilo/género de juego**: 3D estilizado/low-poly, tercera persona, por zonas (un nivel por distrito, no mundo abierto continuo). Punto de partida: el Third Person Template de Unreal. Mecánica central: Vesna no puede correr con un arma en la mano, pero sí con el bastón/muletas que fabricó ella misma (modo combate vs. modo movimiento). Ver `design/referencias-3d.md` para candidatos de assets 3D (personaje, bestiario, entornos).

## Estado del entorno (2026-12-04)
- MacBook Air M1 16 GB, macOS 27.2, Xcode 27.2, Unreal Engine 5.8.4 (`/Users/Shared/Epic Games/UE_5.8`).
- `ConfinesSalvajes.uproject`: proyecto C++ creado desde el Third Person Template (incluye sus variantes Combat, Platforming y SideScrolling). El editor compila.
- En un Mac nuevo, antes de compilar: aceptar la licencia de Xcode, `sudo xcodebuild -runFirstLaunch` y `xcodebuild -downloadComponent MetalToolchain`.
- El juego arranca en ventana (`-game`, Metal SM5). Controles de la mecánica probados jugando (2026-12-04). El editor completo abre (2026-12-04). **Pendiente**: probar el empaquetado.
- En M1 no hay Nanite ni Virtual Shadow Maps (requieren M2+). Xcode 26.4 es incompatible con UE.

## Mecánica central (prototipo)
- `Source/ConfinesSalvajes/Vesna/VesnaStanceComponent`: modo movimiento (muleta, puede correr) y modo combate (arma, solo anda). Velocidades editables en el componente.
- Controles: `1` espada, `2` ballesta (cruceta izq./der.); `Q` / botón superior del mando guarda o saca la última arma; mantener `Shift izq.` / pulsar stick izquierdo para correr.
- Vesna: sin pierna derecha por encima de la rodilla. Su cuerpo es `/Game/Vesna/Modelo`, montado desde packs CC0 de Quaternius con `Tools/adaptar_vesna.py` e importado con `Tools/importar_vesna.py`.
- Animaciones **propias, calculadas por código** (sin secuencias ni AnimBP): `VesnaGait` decide dónde van pie, contera, cadera y brazos; `VesnaAnimInstance` coloca el esqueleto con IK. Nada de animaciones genéricas descargadas (las de Mixamo se probaron y se rechazaron).
- La muleta es **telescópica**: dos piezas rígidas en `/Game/Vesna/Props/Telescopica` (fuste y travesaño con vástago), sacadas del OBJ de `design/assets/` con `Tools/muleta_telescopica.py` e importadas con `Tools/importar_muleta.py`. El fuste va con la contera; el travesaño sigue a la mano (87 cm) o a la axila. Nunca se estiran.
- Modo arma: la muleta pasa bajo la axila izquierda (se alarga hasta ella) como apoyo, el arma en la derecha; no corre.
- Velocidades (cm/s): muleta andar 110, correr 380; arma andar 160; apuntando 70; agachada 55.
- Descalzarse: `B` (cruceta abajo del mando) se sienta y se quita la bota; con la misma tecla, cerca de donde la dejó, se la vuelve a poner.
- Agacharse: `C` (mando `B`) agacha o levanta; mantenido estando quieta, rodilla a tierra con la muleta tumbada al lado. Correr la levanta; agachada no salta.
- Ataque: clic izq. (`RT`) tajo, dos toques tajo y revés, mantener estocada; clic der. (`LT`) apunta la ballesta y clic izq. dispara; recarga sola, sin poder andar ni saltar.
- **Estado (2026-12-04)**: todas las animaciones (muleta: reposo, andar, correr; arma: reposo, andar) **aprobadas por el usuario**.
- **Modelo nuevo de Vesna** (Quaternius CC0, dos aspectos: huertos y mercader) importado en `/Game/Vesna/Modelo` y animándose en el juego, **aprobado**, igual que el ajuste del codo al correr. Gesto de sacar/guardar espada y ballesta **aprobado** como está (2026-12-05). Mejoras del gesto **aprobadas** (2026-12-05): brazo derecho, vaina abierta por un canto y muleta apoyada en el cambio de mano. También **aprobada** la muleta telescópica (2026-12-05). Teclas `1`, `2` y `Q` probadas a mano por el usuario, todo bien (2026-12-05). **Ataque y disparo** (espada: tajo, revés, estocada; ballesta: apuntar, disparo y recarga) **aprobados** en vídeo (2026-12-05). **Agacharse y rodilla a tierra** (con muleta, espada y ballesta; de rodillas apunta a dos manos) **aprobados** en vídeo (2026-12-05); **Trepar** (`Espacio` ante un borde de 45–205 cm de un actor con la etiqueta `Trepable`) **aprobado** en vídeo (2026-12-05); aún sin bordes marcados en los niveles. El usuario lo probó en el editor con bordes de prueba: todo perfecto (2026-12-05); mando sin probar. Reflejado en el dashboard con vistas previas `.webp`. Mecánicas básicas del personaje terminadas. Leer `design/vesna-modelo-y-animacion.md`.
- Los assets de Mixamo se borraron (2026-12-04). El trabajo de Vesna se subió y pasó a `main` desde `prototipo-inicial` (2026-12-05).
- Tests: `Automation RunTests ConfinesSalvajes` (`Vesna.Stance`, `Vesna.Marcha`, `Vesna.Ataque`, `Vesna.Trepar`, `Vesna.Vida`, `Vesna.Impacto`, `Vesna.Virote`, `Vesna.Golpe`, `Vesna.Caida`, `Vesna.Arrastre`, `Vesna.Bota`, `Vesna.Quema`, `Hurgador.Asomar`, `Hurgador.Lanzar`, `Hurgador.Arrastrar` y `Hurgador.Solido`; agacharse va dentro de las dos primeras).

## Etapa actual: primer encuentro en Hondoval
- Orden: vida y daño → el Hurgador → Hondoval en bloques. Leer `design/encuentro-hondoval.md`.
- **Aprobado** (2026-12-05): diseño de vida y daño; salud (`Combat/CSHealthComponent`), blanco de pruebas y nivel `/Game/Pruebas/Lvl_Pruebas` (`Tools/crear_nivel_pruebas.py`); la espada hace daño y rebota al chocar.
- **Aprobado en vídeo** (2026-12-05): el virote hace 35 de daño y se queda clavado moviéndose con lo que alcanza.
- **Aprobado en vídeo** (2026-12-05): Vesna recibe daño (vida 100, invulnerable 0,8 s, se encoge al lado contrario sin mover los apoyos, corta tajo, apuntar y recargar, inmune trepando), barra de vida provisional y poste que golpea en `Lvl_Pruebas`.
- **Aprobado en vídeo** (2026-12-05): Vesna cae al quedarse sin vida (siempre sobre la izquierda, suelta el arma, la muleta vuelca sobre la contera), fundido y reaparición en el último punto de control (`Combat/CSCheckpoint`; aún sin poner en ningún nivel).
- **Decidido** (2026-12-05): diseño del Hurgador, de Hondoval y guion del prólogo (se construye después del nivel); ver `design/encuentro-hondoval.md`.
- **Aprobado en renders** (2026-12-05): modelo de la madriguera y del Hurgador (`Tools/modelar_hurgador.py`, piezas rígidas).
- **Aprobado en vídeo** (2026-12-05): el Hurgador oculto, temblor, asomar y tantear (`Hurgador/CSHurgador`, nota la etiqueta `PielDesnuda`; test `Hurgador.Asomar`; aún sin agarre, colisión ni nivel).
- **Aprobado en vídeo** (2026-12-05): el Hurgador oye ruidos fuertes (`Combat/CSNoise`: correr, caer, armas; andar y agachada no suenan) y lanza el garfio con 0,8 s de aviso (test `Hurgador.Lanzar`).
- **Decidido** (2026-12-05): al agarrarla, Vesna no suelta la muleta y golpea el brazo con lo que lleve (espada: tres tajos; ballesta: un virote; si no, la muleta).
- **Aprobado en vídeo** (2026-12-05): agarre y arrastre (`Vesna/VesnaDrag`; tres golpes o un virote la libran; si no, se la traga y reaparece; tests `Hurgador.Arrastrar` y `Vesna.Arrastre`).
- **Aprobado en vídeo** (2026-12-05): el agarre quita vida (15 al enganchar y 5 por tirón; sin vida deja de defenderse, se la traga y reaparece).
- **Aprobado en renders y vídeo** (2026-12-05): descalzarse (`Vesna/VesnaBoot` y `VesnaBootComponent`; pie descalzo y bota suelta; la bota se queda en el suelo donde se la quitó; test `Vesna.Bota`).
- Compilar de vez en cuando con `-DisableAdaptiveUnity`: así salen los choques de nombres entre `.cpp` que la compilación normal esconde.
- **Aprobado** (2026-12-06): la boca de la madriguera no se pisa ni se salta (cerco invisible a 36 cm del contorno) y el Hurgador asomado es sólido: para a Vesna, la espada rebota y el virote se clava en su malla (`CSHurgador`, test `Hurgador.Solido`).
- **Decidido** (2026-12-06): diseño de la quema; ver `design/encuentro-hondoval.md`.
- **Aprobado en renders** (2026-12-06): modelos de la quema (hato con brea, cabo, pedernal, eslabón, brasas, llamas, chispa y humo; `Tools/modelar_quema.py` e `importar_quema.py`).
- **Aprobado en vídeo** (2026-12-06): el gesto de la quema (`Vesna/VesnaBurn` y `VesnaBurnComponent`; tecla `E` / botón izquierdo del mando junto a la boca, con el Hurgador escondido y herido; aviso «E» en pantalla; test `Vesna.Quema`). Tras librarse a golpes él queda herido 12 s (`FHurgadorMind::IsWounded`). El hato cuelga de la mochila y se gasta al usarlo; sin probar con mando.
- **Aprobado en vídeo** (2026-12-06): la muerte del Hurgador (`FHurgadorMind` estados `Burning`/`Burnt`: silencio 1 s, revienta ardiendo, se agita hacia los surcos, se desploma carbonizado; material `M_Hurgador_Carbon`, `Tools/crear_carbon_hurgador.py`; test `Hurgador.Quemado`). Arreglado el gris de la bota al descalzarse (la bota suelta y las texturas del pie se precargan).
- **Hecho** (2026-12-06, con permiso del usuario): `Lvl_Pruebas` lleva un Hurgador en (-700, 200) y un punto de control (`Tools/crear_nivel_pruebas.py`). Para quemarlo: quitarse la bota (`B`), dejar que la agarre, librarse a golpes y pulsar `E` junto a la boca.
- Siguiente: probar todo seguido a mano en `Lvl_Pruebas`; sonido (sistema mínimo + sonidos de relleno CC0); después Hondoval en bloques.

## Unreal MCP
- Plugins `ModelContextProtocol` y `AllToolsets` activados; `.mcp.json` generado por el editor (`http://127.0.0.1:8000/mcp`). El editor tiene que estar abierto antes de iniciar la sesión de Claude Code. El servidor **no arranca solo** (`bAutoStartServer` es `false` por defecto): abrir el editor con `-ModelContextProtocolStartServer` o ejecutar `ModelContextProtocol.StartServer` en su consola. Comprobado el 2026-12-04.
- Aviso del plugin: revisar la sección 6(e) de la EULA de Unreal (los datos enviados al LLM no deben usarse para entrenamiento).
- Plugin de Claude "Unreal Engine Skills" activado en la cuenta.

## Estructura del repo
```
/                   raíz del proyecto Unreal (Content/, Config/, Source/, *.uproject)
/docs               dashboard estático de seguimiento (se publica con GitHub Pages)
/design             documentos de diseño y lore (historia.md, bestiario, etc.)
/CLAUDE.md          este fichero
```

## Convenciones
- Nombrado de assets: [pendiente — define tu convención, ej. prefijos BP_, SM_, T_, M_...]
- Estilo de código C++/Blueprints: [pendiente]
- Commits: [pendiente — ej. conventional commits, o simplemente descriptivos en español]

## Roadmap (resumen — el detalle vive en /docs)
1. [ ] Prototipo jugable
2. [ ] Vertical slice
3. [ ] Contenido completo
4. [ ] Pulido / optimización
5. [ ] Build de release (Windows)

## Notas para Claude Code
- No commitear nunca `Binaries/`, `Intermediate/`, `Saved/`, `DerivedDataCache/` (ver `.gitignore`).
- Los assets binarios (`.uasset`, `.umap`, texturas, audio) van por Git LFS — comprobar que `git lfs install` está hecho antes de añadir ficheros nuevos de ese tipo.
- Antes de abrir el proyecto en una máquina nueva: `git pull` + confirmar que la versión de Unreal Engine instalada coincide con la de arriba.
- El dashboard en `/docs` es contenido estático (HTML/CSS/JS sin build step) — cualquier cambio ahí se publica solo al hacer push a `main`.
