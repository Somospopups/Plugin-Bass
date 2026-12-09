# 📦 Protocolo para entregar cambios con `PUBLICAR.bat`

Este documento expone cómo debe trabajar cualquier IA o agente que modifique
este repositorio para el propietario. El propietario **no programa, no usa
terminal y no resuelve conflictos**: la IA hace todo el trabajo técnico y
entrega un ZIP que se publica con doble clic.

> **Comportamiento elegido por el propietario:** preparar el BAT directamente.
> No pedir aprobación previa ni mostrar preview, salvo que lo solicite
> expresamente.

## 1. Regla de seguridad

- Nunca pedir ni usar tokens, contraseñas, cookies o claves pegadas en el chat.
- Si aparece un token en una conversación, indicar que se revoque y no usarlo.
- El BAT usa `git push` y deja que Git Credential Manager abra el inicio de
  sesión oficial de GitHub.
- No guardar credenciales en el ZIP, el bundle, los commits ni el repositorio.

## 2. Antes de modificar

1. Trabajar siempre desde el último `origin/main`:

```bash
git fetch origin main
git status          # tiene que estar limpio
git log --oneline origin/main..HEAD   # no debe haber commits sin publicar
```

2. No reescribir, revertir ni mezclar cambios recientes que no pertenezcan a
   la tarea.
3. Si se retoma una tarea anterior con commits locales sin publicar, primero
   entregar/ publicar esa (o avisar) antes de arrancar otra.

## 3. Versionado obligatorio — el corazón del aviso automático

Cada publicación incrementa la versión **exactamente una vez**, con la
herramienta, de modo que coincidan los dos lugares que la usan:

```bash
python3 tools/bump_version.py 1.8.0 --notes "Que trae la version nueva"
```

- `Source/PluginProcessor.h` → `kPluginVersion` (la que lleva el binario).
- `xv_updates.json` → `pluginVersion` (la que ven los plugins ya instalados).

Por qué importa: los plugins con la versión vieja comparan
`manifiesto > local` y, si hay diferencia, **muestran la tarjeta
"Nueva versión disponible" al abrir el editor** (con los `updateNotes`) y
ofrecen "Actualizar ahora" (descarga el instalador de la Release) o
"Más tarde" (se recuerda hasta que salga una versión más nueva). El workflow
`build_plugins.yml` etiqueta la Release como `v<pluginVersion>` y sube los
instaladores ahí. Si los dos números no coinciden, o no se incrementa nada,
el aviso nunca aparece.

- La guarda **Guardia de version** en `build_plugins.yml` falla el publish
  si `kPluginVersion != xv_updates.json.pluginVersion`.
- Si cambian los presets, incrementar además `--presets-rev N` (o a mano en
  `xv_updates.json`); es el canal de sync de presets, independiente de la
  versión.
- Actualizar también el `updateNotes` para que la tarjeta describa el cambio.

## 4. Verificaciones antes de entregar

```bash
# Tests del afinador (sin JUCE) — es lo mismo que corre check_linux.yml
g++ -O2 -std=c++17 -Wall -Wextra -o /tmp/tuner_test tools/tuner_test.cpp && /tmp/tuner_test

# Sintaxis de los TUs principales (JUCE instalado en /tmp/JUCE8 o ~/JUCE/8.0.4)
for f in Source/PluginProcessor.cpp Source/PluginEditor.cpp; do
  g++ -fsyntax-only -std=c++17 -w -I syntax_shim -I "${JUCE_DIR:-$HOME/JUCE/8.0.4}/modules" \
      $(pkg-config --cflags freetype2 fontconfig) \
      -DJUCE_WEB_BROWSER=0 -DJUCE_USE_CURL=0 -DJUCE_VST3_CAN_REPLACE_VST2=0 \
      -DJUCE_DISPLAY_SPLASH_SCREEN=0 -DJUCE_STANDALONE_APPLICATION=0 \
      -DJucePlugin_Name='"XV Bass Pedal"' "$f" && echo "OK: $f"
done

# Los workflows siguen parseando
python3 -c "import yaml; yaml.safe_load(open('.github/workflows/build_plugins.yml')); yaml.safe_load(open('.github/workflows/check_linux.yml')); print('YAML OK')"
```

No preparar el ZIP si falla algo.

Si el CI de GitHub falla en un build, los pasos "Publicar errores ..."
vuelcan las lineas de error a `::error::` (annotations) y al step summary
— se pueden leer por la API publica de check-runs sin iniciar sesion.

## 5. Commit limpio

La identidad del repo ya está configurada (no cambiarla). Un commit por
unidad lógica, estilo convencional:

```bash
git add <archivos de la tarea>
git commit -m "tipo(area): descripcion breve"
```

La tarea completa puede ser2-3 commits (p. ej. `docs:...`, `feat:...`,
`chore(release): vX.Y.Z`). Los commits de una tarea van todos juntos en el
mismo bundle.

## 6. Bundle de una sola actualización

```bash
git bundle create /tmp/cambio.bundle HEAD ^origin/main
git bundle verify /tmp/cambio.bundle
```

El bundle contiene sólo los commits nuevos; su prerequisite es
`origin/main`. Nunca llevar credenciales adentro.

## 7. Estructura exacta de entrega

```text
Plugin-Bass-<tema>/
├── PUBLICAR.bat
├── cambio-<tema>.bundle
└── LEEME.txt
```

Zipeado como `Plugin-Bass-<tema>-PUBLICAR.zip` y entregado con
`present_file`. El `.bundle` tiene que quedar al lado del `.bat`.

## 8. Plantilla de `PUBLICAR.bat`

Mantener las comprobaciones y el manejo de errores. Sustituir `<tema>`:

```bat
@echo off
setlocal
chcp 65001 >nul
title Publicar Plugin-Bass
color 0A
echo.
echo  ==============================================
echo    PLUGIN-BASS - PUBLICAR
echo  ==============================================
echo.

where git >nul 2>nul
if errorlevel 1 (
  echo No encuentro Git. Se abrira la pagina oficial para instalarlo.
  start https://git-scm.com/download/win
  echo Instalalo con las opciones normales y despues volve a abrir este archivo.
  pause
  exit /b 1
)

set "TMPDIR=%TEMP%\plugin-bass-publicar"
if exist "%TMPDIR%" rmdir /s /q "%TMPDIR%"

echo [1/4] Descargando el repo actual...
git clone https://github.com/Somospopups/Plugin-Bass.git "%TMPDIR%"
if errorlevel 1 goto :error

cd /d "%TMPDIR%"
echo [2/4] Aplicando la actualizacion...
git fetch "%~dp0cambio-<tema>.bundle" HEAD
if errorlevel 1 goto :error

git merge-base --is-ancestor FETCH_HEAD origin/main
if not errorlevel 1 (
  echo.
  echo Esta actualizacion YA estaba publicada. No hay nada que hacer.
  rmdir /s /q "%TMPDIR%" >nul 2>nul
  pause
  exit /b 0
)

git -c user.name="Arena Agent" -c user.email="arena-agent@users.noreply.github.com" cherry-pick origin/main..FETCH_HEAD
if errorlevel 1 (
  git cherry-pick --abort >nul 2>nul
  echo.
  echo El repo cambio desde que se preparo esta actualizacion.
  echo No se publico nada. Pedi a la IA que prepare una version nueva.
  pause
  exit /b 1
)

echo [3/4] Publicando en GitHub...
git push origin main
if errorlevel 1 goto :error

echo [4/4] Listo.
echo.
echo Los cambios fueron publicados correctamente.
echo En GitHub corre el CI (build_plugins.yml): compila y publica
echo la Release vX.Y.Z con los instaladores.
rmdir /s /q "%TMPDIR%" >nul 2>nul
pause
exit /b 0

:error
echo.
echo No se pudo completar la publicacion. No se perdio ningun archivo.
echo Mostrale este mensaje a la IA para que lo resuelva.
pause
exit /b 1
```

## 9. Ensayo obligatorio antes de entregar

Reproducir en Linux lo que hace el BAT (sin el `push`):

```bash
rm -rf /tmp/pubtest
git clone -q https://github.com/Somospopups/Plugin-Bass.git /tmp/pubtest
cd /tmp/pubtest
git fetch -q <ruta>/cambio-<tema>.bundle HEAD
git -c user.name="Arena Agent" -c user.email="arena-agent@users.noreply.github.com" \
    cherry-pick origin/main..FETCH_HEAD
git diff --quiet HEAD <tu-main-local> && echo "ARBOL IDENTICAL"
```

Si el árbol no queda idéntico, no entregar el ZIP.

## 10. Qué hace el propietario

1. Descargar el ZIP.
2. Extraerlo.
3. Hacer doble clic en `PUBLICAR.bat`.
4. Confirmar la cuenta si GitHub abre el navegador.
5. Esperar el mensaje de publicación correcta.

No pedirle que abra una terminal ni edite archivos.

## 11. Si el BAT encuentra un conflicto

- El BAT aborta el cherry-pick y no publica nada.
- La IA vuelve a bajar `origin/main`, reaplica la tarea y genera otro ZIP.
- Nunca indicar al propietario que resuelva el conflicto manualmente.

## 12. Frase que el propietario puede usar con otra IA

> Revisá primero `PUBLICAR_CAMBIOS.md`. Hacé el cambio completo, ejecutá
> todos los chequeos, corré `tools/bump_version.py` si hay versión nueva y
> entregame un ZIP con `PUBLICAR.bat`; yo no voy a editar código ni ejecutar
> comandos manualmente.
