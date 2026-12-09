// XVNeck.h — lógula del mástil (diapasón) en pantalla.
// Sin JUCE y sin tiempo real: sólo matemática de posiciones y escalas,
// testeable en CI como el resto del DSP. La UI vive en PluginEditor.h.
//
// Convenciones:
//  - Cuerda 0 = la más grave (Mi grave en Mi estándar).
//  - Traste 0 = cuerda al aire (se marca junto al traste).
//  - La afinación "Cromático" (0 cuerdas) muestra el mástil en Mi estándar.
#pragma once

#include <array>
#include <cstdint>

#include "XVBassTuner.h"

namespace xvdsp
{
inline constexpr int kNeckMaxFret    = 20;
inline constexpr int kNeckMaxStrings = 5;   // máx. de kTunings (5 cuerdas)
inline constexpr int kNeckMaxMarks   = kNeckMaxStrings * (kNeckMaxFret + 1);

struct NeckMark
{
    int string = 0;
    int fret   = 0;
};

struct NeckMarkList
{
    std::array<NeckMark, kNeckMaxMarks> marks {};
    int count = 0;

    void add (int s, int f) noexcept
    {
        if (count < kNeckMaxMarks)
            marks[static_cast<size_t> (count++)] = { s, f };
    }
};

/** Afinación a mostrar: la elegida; la cromática (0 cuerdas) cae en Mi estándar. */
inline const TuningPreset& effectiveTuning (int tuningIndex) noexcept
{
    const int idx = (tuningIndex >= 0 && tuningIndex < kNumTunings) ? tuningIndex : 0;
    const auto& t = kTunings[idx];
    return t.numStrings > 0 ? t : kTunings[0];
}

/** Clase de pitch0..11 (acepta negativos). */
inline int pitchClassOf (int midi) noexcept
{
    return ((midi % 12) + 12) % 12;
}

/**
 * Unísonos: posiciones con la nota EXACTA (mismo midi) en cada cuerda
 * de la afinación, trastes 0..maxFret.
 */
inline NeckMarkList exactNotePositions (int midi, const TuningPreset& tuning,
                                        int maxFret = kNeckMaxFret) noexcept
{
    NeckMarkList out;
    for (int s = 0; s < tuning.numStrings; ++s)
    {
        const int f = midi - tuning.targetMidi[s];
        if (f >= 0 && f <= maxFret)
            out.add (s, f);
    }
    return out;
}

/** Todas las posiciones cuya nota pertenece a la clase de pitch pedida. */
inline NeckMarkList pitchClassPositions (int pitchClass, const TuningPreset& tuning,
                                         int maxFret = kNeckMaxFret) noexcept
{
    NeckMarkList out;
    const int target = pitchClassOf (pitchClass);
    for (int s = 0; s < tuning.numStrings; ++s)
        for (int f = 0; f <= maxFret; ++f)
            if (pitchClassOf (tuning.targetMidi[s] + f) == target)
                out.add (s, f);
    return out;
}

// ---------------------------------------------------------------------------
// Escalas: máscara de 12 bits (bit i = clase de pitch i). La raíz rota la
// máscara para sugerirlas "desde la nota que estás tocando".
// ---------------------------------------------------------------------------
struct ScaleDef
{
    const char* id;
    const char* name;
    std::uint16_t mask;
};

inline constexpr ScaleDef kNeckScales[] = {
    { "mayor",      "Mayor",         static_cast<std::uint16_t> ((1u<<0)|(1u<<2)|(1u<<4)|(1u<<5)|(1u<<7)|(1u<<9)|(1u<<11)) }, // 2741
    { "menor",      "Menor",         static_cast<std::uint16_t> ((1u<<0)|(1u<<2)|(1u<<3)|(1u<<5)|(1u<<7)|(1u<<8)|(1u<<10)) },
    { "menor_arm",  "Menor armónica",static_cast<std::uint16_t> ((1u<<0)|(1u<<2)|(1u<<3)|(1u<<5)|(1u<<7)|(1u<<8)|(1u<<11)) },
    { "pent_men",   "Pent. menor",   static_cast<std::uint16_t> ((1u<<0)|(1u<<3)|(1u<<5)|(1u<<7)|(1u<<10)) },
    { "pent_may",   "Pent. mayor",   static_cast<std::uint16_t> ((1u<<0)|(1u<<2)|(1u<<4)|(1u<<7)|(1u<<9)) },
    { "blues",      "Blues",         static_cast<std::uint16_t> ((1u<<0)|(1u<<3)|(1u<<5)|(1u<<6)|(1u<<7)|(1u<<10)) },
};

inline constexpr int kNumNeckScales =
    static_cast<int> (sizeof (kNeckScales) / sizeof (kNeckScales[0]));

/** Máscara de la escala rotada para que la raíz sea rootPc. */
inline std::uint16_t rotatedScaleMask (int rootPc, const ScaleDef& s) noexcept
{
    const int r = pitchClassOf (rootPc);
    std::uint16_t out = 0;
    for (int pc = 0; pc < 12; ++pc)
        if ((s.mask & (1u << pc)) != 0)
            out = static_cast<std::uint16_t> (out | (1u << pitchClassOf (pc + r)));
    return out;
}

/** ¿La clase de pitch pc pertenece a la escala s con raíz rootPc? */
inline bool inScale (int pc, int rootPc, const ScaleDef& s) noexcept
{
    return (rotatedScaleMask (rootPc, s) & (1u << pitchClassOf (pc))) != 0;
}

} // namespace xvdsp
