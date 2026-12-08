#!/usr/bin/env bash
# Genera capturas reales de la tarjeta del afinador compilando el codigo de pintura
# de JUCE sin ventana (offscreen). No requiere display ni el proyecto completo.
#
# Compila TUs de a una (con .o persistentes) y parte los amalgamados gigantes de
# JUCE en fragmentos para poder correr en una maquina con poca RAM.
#
#   ./tools/render_tuner_screenshots.sh
set -euo pipefail
cd "$(dirname "$0")/.."

# Dependencias extraidas en modo usuario: X11 extras + GL
export CPLUS_INCLUDE_PATH="$HOME/local/usr/include${CPLUS_INCLUDE_PATH:+:$CPLUS_INCLUDE_PATH}"
export C_INCLUDE_PATH="$HOME/local/usr/include${C_INCLUDE_PATH:+:$C_INCLUDE_PATH}"
export LIBRARY_PATH="$HOME/local/usr/lib/x86_64-linux-gnu${LIBRARY_PATH:+:$LIBRARY_PATH}"
export PKG_CONFIG_PATH="$HOME/local/usr/lib/x86_64-linux-gnu/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"

export JUCE_DIR="${JUCE_DIR:-$HOME/JUCE/8.0.4}"
JUCE_MOD="$JUCE_DIR/modules"
OUT="${XV_SHOTS_DIR:-build_shots}"
mkdir -p "$OUT"

echo "== 0/4 Partiendo amalgamados de JUCE =="
python3 tools/split_juce_amalgam.py

echo "== 1/4 BinaryData (8 graficos del pedal) =="
ABS_OUT="$(cd "$OUT" && pwd)"
for png in pedal_base_active pedal_base_bypass knob_pointer_filmstrip_128 \
           cab_switch_0_bass cab_switch_1_punk cab_switch_2_clean \
           footswitch_0_up footswitch_1_down; do
  [ -f "$OUT/$png.o" ] || (cd Resources && ld -r -b binary "$png.png" -o "$ABS_OUT/$png.o")
done

if [ ! -f "$OUT/BinaryData.cpp" ]; then
cat > "$OUT/BinaryData.cpp" <<'EOF'
// Wrapper de los objetos binarios generados por `ld -b binary`
#include "BinaryData.h"   // resuelto via -I syntax_shim
extern "C" {
#define DECL(sym) \
    extern const unsigned char _binary_##sym##_start[]; \
    extern const unsigned char _binary_##sym##_end[];
DECL(pedal_base_active_png)
DECL(pedal_base_bypass_png)
DECL(knob_pointer_filmstrip_128_png)
DECL(cab_switch_0_bass_png)
DECL(cab_switch_1_punk_png)
DECL(cab_switch_2_clean_png)
DECL(footswitch_0_up_png)
DECL(footswitch_1_down_png)
#undef DECL
}
namespace BinaryData {
#define DEF(sym) \
    const char* sym = reinterpret_cast<const char*> (_binary_##sym##_start); \
    const int sym##Size = static_cast<int> (_binary_##sym##_end - _binary_##sym##_start);
DEF(pedal_base_active_png)
DEF(pedal_base_bypass_png)
DEF(knob_pointer_filmstrip_128_png)
DEF(cab_switch_0_bass_png)
DEF(cab_switch_1_punk_png)
DEF(cab_switch_2_clean_png)
DEF(footswitch_0_up_png)
DEF(footswitch_1_down_png)
#undef DEF
}
EOF
fi

# SheenBidi (biblioteca Unicode embebida en juce_graphics): sus .c se compilan aparte
SB_SRC="$JUCE_MOD/juce_graphics/unicode/sheenbidi/Source"
for c in "$SB_SRC"/*.c; do
  base=$(basename "$c" .c)
  [ -f "$OUT/sb_$base.o" ] || gcc -O0 -g0 -w -I "$JUCE_MOD" -c "$c" -o "$OUT/sb_$base.o"
done

CXXFLAGS=(-O0 -g0 -std=c++17 -w -pthread
  -I syntax_shim -I "$JUCE_MOD" -ISource
  -DJUCE_WEB_BROWSER=0 -DJUCE_USE_CURL=0 -DJUCE_VST3_CAN_REPLACE_VST2=0
  -DJUCE_DISPLAY_SPLASH_SCREEN=0 -DJUCE_STANDALONE_APPLICATION=0
  -DJUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1
  -DJucePlugin_Name='"XV Bass Pedal"'
  -DJUCE_MODULE_AVAILABLE_juce_core=1
  -DJUCE_MODULE_AVAILABLE_juce_data_structures=1
  -DJUCE_MODULE_AVAILABLE_juce_events=1
  -DJUCE_MODULE_AVAILABLE_juce_graphics=1
  -DJUCE_MODULE_AVAILABLE_juce_gui_basics=1
  -DJUCE_MODULE_AVAILABLE_juce_audio_basics=1
  -DJUCE_MODULE_AVAILABLE_juce_audio_processors=1
)
CXXFLAGS+=($(pkg-config --cflags freetype2 fontconfig))

echo "== 2/4 Compilando TUs (una a una, .o persistentes) =="
compile() { # <src> <obj> — recompila si falta, o si src o su .h hermano son más nuevos
  local src="$1" obj="$OUT/$2" dep="${1%.cpp}.h"
  if [ -f "$obj" ] && [ "$obj" -nt "$src" ] && { [ ! -f "$dep" ] || [ "$obj" -nt "$dep" ]; }; then
    echo "  = $2"; return
  fi
  echo "  c++ $1"
  g++ "${CXXFLAGS[@]}" -c "$1" -o "$obj"
}

compile tools/tuner_screenshot.cpp       tuner_screenshot.o
compile Source/PluginProcessor.cpp       PluginProcessor.o
compile Source/PluginEditor.cpp          PluginEditor.o
compile "$OUT/BinaryData.cpp"            BinaryData.o
compile "$JUCE_MOD/juce_core/juce_core.cpp"                                   juce_core.o
compile "$JUCE_MOD/juce_core/juce_core_CompilationTime.cpp"                   juce_compilation_time.o
compile "$JUCE_MOD/juce_data_structures/juce_data_structures.cpp"             juce_data_structures.o
compile "$JUCE_MOD/juce_events/juce_events.cpp"                               juce_events.o
compile "$JUCE_MOD/juce_graphics/juce_graphics.cpp"                           juce_graphics.o
compile "$JUCE_MOD/juce_gui_basics/juce_gui_basics_xvpart1.cpp"              gb1.o
compile "$JUCE_MOD/juce_gui_basics/juce_gui_basics_xvpart2.cpp"              gb2.o
compile "$JUCE_MOD/juce_gui_basics/juce_gui_basics_xvpart3.cpp"              gb3.o
compile "$JUCE_MOD/juce_gui_basics/juce_gui_basics_xvpart4.cpp"              gb4.o
compile "$JUCE_MOD/juce_audio_basics/juce_audio_basics.cpp"                   juce_audio_basics.o
compile "$JUCE_MOD/juce_audio_processors/juce_audio_processors_xvpart1.cpp"  ap1.o
compile "$JUCE_MOD/juce_audio_processors/juce_audio_processors_xvpart2.cpp"  ap2.o

echo "== 3/4 Linkeando =="
# --allow-multiple-definition: los fragmentos de JUCE comparten algunos simbolos
# definidos en headers (el proyecto usa el mismo flag en sus builds MinGW).
g++ "$OUT"/*.o -o "$OUT/tuner_screenshot" -pthread -no-pie \
  -Wl,--allow-multiple-definition \
  $(pkg-config --libs freetype2 fontconfig harfbuzz) \
  -L"$HOME/local/usr/lib/x86_64-linux-gnu" \
  -lX11 -lXext -lXrandr -lXcursor -lXinerama -lXfixes \
  -ldl -lrt

echo "== 4/4 Renderizando =="
"$OUT/tuner_screenshot" intune "$OUT/tuner_afinado.png"
"$OUT/tuner_screenshot" flat  "$OUT/tuner_desafinado.png"
"$OUT/tuner_screenshot" wrong "$OUT/tuner_cuerda_erronea.png"
"$OUT/tuner_screenshot" menu  "$OUT/tuner_menu_affinaciones.png"
echo "Listo: $OUT/tuner_afinado.png, $OUT/tuner_desafinado.png, $OUT/tuner_cuerda_erronea.png y $OUT/tuner_menu_affinaciones.png"
