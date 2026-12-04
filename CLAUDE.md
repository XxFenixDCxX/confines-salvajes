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
- El juego arranca en ventana (`-game`, Metal SM5). Controles de la mecánica probados jugando (2026-12-04). **Pendiente**: abrir el editor completo y probar el empaquetado.
- En M1 no hay Nanite ni Virtual Shadow Maps (requieren M2+). Xcode 26.4 es incompatible con UE.

## Mecánica central (prototipo)
- `Source/ConfinesSalvajes/Vesna/VesnaStanceComponent`: modo movimiento (muleta, puede correr) y modo combate (arma, solo anda). Velocidades editables en el componente.
- Controles: `Q` / botón superior del mando cambia de modo; mantener `Shift izq.` / pulsar stick izquierdo para correr.
- El arma es un bloque provisional. La muleta (`/Game/Vesna/Props/SM_MuletaVesna`) está importada desde el OBJ de `design/assets/` (escalado a cm y con UVs temporales); su posición en la mano se calculó con la pose de reposo y se comprobó en pantalla (en Z va escalada a 0.88 para llegar al suelo); **Pendiente**: animaciones propias (andar/correr con muleta, combate con arma); ahora se usan las del maniquí y los objetos solo van pegados a la mano.
- Test: `Automation RunTests ConfinesSalvajes`.

## Unreal MCP
- Plugins `ModelContextProtocol` y `AllToolsets` activados; `.mcp.json` generado por el editor (`http://127.0.0.1:8000/mcp`). El editor tiene que estar abierto antes de iniciar la sesión de Claude Code.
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
