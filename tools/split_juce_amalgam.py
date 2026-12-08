#!/usr/bin/env python3
"""Parte los amalgamados de JUCE (juce_gui_basics.cpp, juce_audio_processors.cpp)
en varios .cpp para poder compilarlos en una maquina con poca RAM.

Reglas:
- El preambulo comun (licencia + header del modulo + headers) va en TODAS las partes.
- El bloque #if de plataforma (nativos linux/mac/windows) va SOLO en la parte 1.
- Los includes .cpp de nivel superior se distribuyen en N partes respetando
  bloques #if/#endif (nunca se corta un bloque condicional).
"""
import os
import re
import sys

CPP_INC = re.compile(r'^#include\s+".*\.cpp"')


def split_amalgam(src_path: str, n_parts: int, platform_block: bool):
    with open(src_path, newline='') as f:
        text = f.read().replace('\r\n', '\n')
    lines = text.splitlines(keepends=True)

    impl_start = next(i for i, l in enumerate(lines) if CPP_INC.match(l))

    if platform_block:
        plat_start = max(i for i in range(impl_start) if lines[i].startswith('#if'))
        header = lines[:plat_start]
        platform = lines[plat_start:impl_start]
        body_start = impl_start
    else:
        header = lines[:impl_start]
        platform = []
        body_start = impl_start

    # Unidades: cada include .cpp de nivel 0 inicia una unidad; los bloques
    # condicionales quedan completos dentro de la unidad donde empezan.
    units = []
    cur = []
    depth = 0
    for l in lines[body_start:]:
        if depth == 0 and CPP_INC.match(l) and not l[0].isspace() and cur:
            units.append(cur)
            cur = []
        cur.append(l)
        s = l.strip()
        if re.match(r'#(if|ifdef|ifndef)\b', s):
            depth += 1
        elif re.match(r'#endif\b', s):
            depth -= 1
    if cur:
        units.append(cur)

    # Distribucion equilibrada por cantidad de lineas
    target = sum(len(u) for u in units) / n_parts
    buckets = [[]]
    sizes = [0]
    for u in units:
        if sizes[-1] >= target and len(buckets) < n_parts:
            buckets.append([])
            sizes.append(0)
        buckets[-1].append(u)
        sizes[-1] += len(u)

    base = os.path.splitext(src_path)[0]
    out_paths = []
    for idx, bucket in enumerate(buckets, start=1):
        part = list(header)
        if idx == 1:
            part += list(platform)
        for u in bucket:
            part += u
        out = f"{base}_xvpart{idx}.cpp"
        new = ''.join(part)
        try:  # no reescribir si no cambió: preserva el mtime para el cache del .o
            with open(out, newline='\n') as f:
                if f.read() == new:
                    out_paths.append(out)
                    print(f"  {os.path.basename(out)}: sin cambios")
                    continue
        except FileNotFoundError:
            pass
        with open(out, 'w', newline='\n') as f:
            f.writelines(part)
        out_paths.append(out)
        print(f"  {os.path.basename(out)}: {len(part)} lineas ({len(bucket)} unidades)")
    return out_paths


if __name__ == '__main__':
    juce_root = os.environ.get('JUCE_DIR') or os.path.expanduser('~/JUCE/8.0.4')
    juce = os.path.join(juce_root, 'modules')
    print('Partiendo juce_gui_basics.cpp en 4...')
    split_amalgam(os.path.join(juce, 'juce_gui_basics/juce_gui_basics.cpp'),
                  4, platform_block=True)
    print('Partiendo juce_audio_processors.cpp en 2...')
    split_amalgam(os.path.join(juce, 'juce_audio_processors/juce_audio_processors.cpp'),
                  2, platform_block=False)
