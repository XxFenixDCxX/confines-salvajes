# Confines Salvajes — Contexto del proyecto

> Este fichero lo lee Claude Code automáticamente al abrir el repo, en
> cualquier máquina (Mac o Windows). Mantenlo actualizado: es la
> memoria persistente del proyecto entre sesiones y entre dispositivos.

## Qué es esto
- **Motor**: Unreal Engine [versión] — misma versión en todas las máquinas, no actualizar sin avisar/anotar aquí.
- **Género / premisa**: RPG de acción/aventura narrativo. Mundo dominado por monstruos, dividido en distritos controlados a distancia por la Ciudadela. Vesna, mercader tullida del distrito más pobre, recopila un bestiario mientras descubre que los monstruos son una herramienta de control, no una plaga natural. Ver `design/historia.md` para el documento completo.
- **Plataformas objetivo**: Windows (confirmado). [resto por confirmar]
- **Desarrollo**: principalmente en MacBook Air M1; sincronizado vía GitHub + Git LFS con una torre Windows para builds/pruebas en esa plataforma.
- **Estilo/género de juego**: 3D estilizado/low-poly, tercera persona, por zonas (un nivel por distrito, no mundo abierto continuo). Punto de partida: el Third Person Template de Unreal. Mecánica central: Vesna no puede correr con un arma en la mano, pero sí con el bastón/muletas que fabricó ella misma (modo combate vs. modo movimiento). Ver `design/referencias-3d.md` para candidatos de assets 3D (personaje, bestiario, entornos).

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
