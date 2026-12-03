# Confines Salvajes — Contexto del proyecto

> Este fichero lo lee Claude Code automáticamente al abrir el repo, en
> cualquier máquina (Mac o Windows). Mantenlo actualizado: es la
> memoria persistente del proyecto entre sesiones y entre dispositivos.

## Qué es esto
- **Motor**: Unreal Engine [versión] — misma versión en todas las máquinas, no actualizar sin avisar/anotar aquí.
- **Género / premisa**: [pendiente — rellenar]
- **Plataformas objetivo**: Windows (confirmado). [resto por confirmar]
- **Desarrollo**: principalmente en MacBook Air M1; sincronizado vía GitHub + Git LFS con una torre Windows para builds/pruebas en esa plataforma.

## Estructura del repo
```
/                   raíz del proyecto Unreal (Content/, Config/, Source/, *.uproject)
/docs               dashboard estático de seguimiento (se publica con GitHub Pages)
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
