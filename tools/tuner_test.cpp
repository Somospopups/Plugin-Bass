// Banco de pruebas del afinador XV (XVBassTuner.h — sin JUCE, standalone).
// Genera señales sintéticas de bajo con offset de cents conocido y verifica
// precisión, detección de nota, ausencia de saltos de octava y latencia.
//
// Compilar:  g++ -O2 -std=c++17 -o tuner_test tools/tuner_test.cpp
// Ejecutar:  ./tuner_test
#include "../Source/DSP/XVBassTuner.h"

#include <cstdio>
#include <cmath>
#include <vector>
#include <string>
#include <random>
#include <algorithm>

namespace {

constexpr double kSampleRate = 48000.0;
constexpr double kUiHz       = 45.0;   // Frecuencia del timer del editor

struct CaseResult {
    std::string name;
    bool   pass        = false;
    int    detectedNote = -1;   // MIDI esperado vs obtenido ( -1 = sin señal )
    int    expectedNote = -1;
    float  medianCents  = 999.f;
    float  maxAbsCents  = 0.f;
    int    framesToLock = -1;   // frames de UI hasta primer acierto de nota
    std::string detail;
};

// Nota MIDI -> frecuencia
float midiToHz (int m, float a4 = 440.f) {
    return a4 * std::pow (2.0f, (m - 69) / 12.0f);
}

// Señal de bajo sintética: fundamental + armónicos con envolvente de ataque/pluck
std::vector<float> makeBassNote (float hz, double seconds, float centsOffset,
                                 bool harmonicDominant, unsigned seed)
{
    const int n = static_cast<int> (seconds * kSampleRate);
    std::vector<float> buf (n);
    const double f0 = hz * std::pow (2.0, centsOffset / 1200.0);
    std::mt19937 rng (seed);
    std::uniform_real_distribution<float> noise (-1.0f, 1.0f);

    // Envoltura de pluck: ataque de6 ms + caída exponencial
    const double decay = std::exp (-1.0 / (1.6 * seconds));
    double env = 0.0;

    // Amplitudes relativas de armónicos
    double a1 = harmonicDominant ? 0.35 : 1.00;  // fundamental
    double a2 = harmonicDominant ? 1.00 : 0.55;  // 2º
    double a3 = harmonicDominant ? 0.70 : 0.28;  // 3º
    double a4 = harmonicDominant ? 0.40 : 0.14;  // 4º

    for (int i = 0; i < n; ++i) {
        const double t = i / kSampleRate;
        // Ataque + decay
        const double attack = std::min (1.0, t / 0.006);
        env = attack * (env * decay + (1.0 - decay) * 1.0);
        const double e = attack * std::exp (-t / (1.8 * seconds + 0.05));

        double s = a1 * std::sin (2.0 * M_PI * f0 * t)
                 + a2 * std::sin (2.0 * M_PI * 2.0 * f0 * t)
                 + a3 * std::sin (2.0 * M_PI * 3.0 * f0 * t)
                 + a4 * std::sin (2.0 * M_PI * 4.0 * f0 * t);

        // Ruido de púa en los primeros30 ms (transitorio brillante)
        double pick = 0.0;
        if (t < 0.03) {
            const double pe = std::exp (-t / 0.010);
            pick = pe * 0.55 * noise (rng);
        }
        // Ruido de fondo tenue (-56 dBFS aprox.)
        const double bg = 0.0015 * noise (rng);

        buf[i] = static_cast<float> (e * s * 0.5 + pick * e + bg);
    }
    return buf;
}

std::vector<float> makeSilence (double seconds) {
    return std::vector<float> (static_cast<int> (seconds * kSampleRate), 0.0f);
}

// Corre el afinador sobre la señal devolviendo lecturas a cadencia de UI (45 Hz)
std::vector<xvdsp::TunerReading> runTuner (const std::vector<float>& sig,
                                            xvdsp::XVBassTuner& tuner,
                                            int* framesUntilFirstCorrect = nullptr,
                                            int expectedNote = -1)
{
    std::vector<xvdsp::TunerReading> readings;
    const int block = 240;                          // 5 ms
    const int uiEvery = static_cast<int> (kSampleRate / kUiHz / block) * block; // múltiplo de block
    int sinceUi = 0;
    int frame = 0;
    bool firstHit = false;

    for (size_t i = 0; i + block <= sig.size(); i += block) {
        tuner.pushSamples (sig.data() + i, block);
        sinceUi += block;
        if (sinceUi >= uiEvery) {
            sinceUi = 0;
            auto r = tuner.analyze();
            ++frame;
            if (! firstHit && framesUntilFirstCorrect && expectedNote >= 0
                && r.hasSignal && r.midiNote == expectedNote) {
                *framesUntilFirstCorrect = frame;
                firstHit = true;
            }
            readings.push_back (r);
        }
    }
    return readings;
}

float median (std::vector<float> v) {
    if (v.empty()) return 999.f;
    std::sort (v.begin(), v.end());
    return v[v.size() / 2];
}

CaseResult testCase (const std::string& name,
                     const std::vector<float>& sig,
                     int expectedNote,
                     float maxAbsCentsTolerance,
                     bool expectSignal = true,
                     float expectedCents = 0.0f)
{
    xvdsp::XVBassTuner tuner;
    tuner.prepare (kSampleRate);

    int framesToLock = -1;
    auto readings = runTuner (sig, tuner, &framesToLock, expectedNote);

    CaseResult res;
    res.name = name;
    res.expectedNote = expectedNote;

    // Medir en la segunda mitad de la señal (ya asentado)
    static const char* kEs[12] = {"Do","Do#","Re","Mib","Mi","Fa","Fa#","Sol","Lab","La","Sib","Si"};
    std::vector<float> centsTail;
    int noteHits = 0, noteFrames = 0;
    int wrongOctave = 0, wrongEs = 0;
    for (size_t i = readings.size() / 2; i < readings.size(); ++i) {
        const auto& r = readings[i];
        if (! r.hasSignal) continue;
        ++noteFrames;
        if (r.midiNote == expectedNote) {
            ++noteHits;
            centsTail.push_back (r.cents);
            const char* wantEs = kEs[((expectedNote % 12) + 12) % 12];
            if (std::string (r.noteNameEs) != wantEs)
                ++wrongEs;   // nombre en solfeo incorrecto
        } else if (std::abs (r.midiNote - expectedNote) == 12) {
            ++wrongOctave;   // salto de octava
        }
    }

    if (! expectSignal) {
        // Debe quedarse sin señal tras el hold (~10 frames)
        bool allIdle = true;
        for (size_t i = readings.size() > 30 ? readings.size() - 30 : 0; i < readings.size(); ++i)
            if (readings[i].hasSignal) { allIdle = false; break; }
        res.pass = allIdle;
        res.detail = allIdle ? "silencio detectado" : "senal no se corto";
        return res;
    }

    if (noteFrames == 0) {
        res.pass = false;
        res.detail = "sin lectura con senal";
        return res;
    }

    res.medianCents = median (centsTail);
    for (float c : centsTail)
        res.maxAbsCents = std::max (res.maxAbsCents, std::fabs (c - expectedCents));
    res.framesToLock = framesToLock;

    const float noteRatio = static_cast<float> (noteHits) / noteFrames;
    const bool noteOk = noteRatio >= 0.90f && wrongOctave == 0 && wrongEs == 0;
    const bool centsOk = res.maxAbsCents <= maxAbsCentsTolerance;
    res.pass = noteOk && centsOk;

    char buf[256];
    std::snprintf (buf, sizeof (buf),
                   "nota ok=%.0f%% octava_err=%d solfeo_err=%d cents mediana=%+.2f (esp %+.0f) desvio_max=%.2f lock=%d frames",
                   noteRatio * 100.f, wrongOctave, wrongEs, res.medianCents, expectedCents,
                   res.maxAbsCents, framesToLock);
    res.detail = buf;
    return res;
}

} // namespace

int main ()
{
    std::vector<CaseResult> results;

    struct Note { const char* label; int midi; };
    const Note openStrings[] = {
        {"B0 (5a cuerda)",   23},
        {"D1 (Drop D)",      26},
        {"E1 (4a cuerda)",   28},
        {"A1 (3a cuerda)",   33},
        {"D2 (2a cuerda)",   38},
        {"G2 (1a cuerda)",   43},
    };

    // 1) Cuerdas al aire, afinadas exactas (0 cents)
    for (const auto& n : openStrings) {
        const float hz = midiToHz (n.midi);
        auto sig = makeBassNote (hz, 1.6, 0.0f, false, n.midi);
        results.push_back (testCase (std::string ("al aire ") + n.label + " @0ct", sig, n.midi, 2.5f));
    }

    // 2) Desafinadas a propósito: +25 y -25 cents (el afinador debe reportar ESE offset)
    {
        auto up = makeBassNote (midiToHz (33), 1.4, +25.0f, false, 101);
        results.push_back (testCase ("A1 +25 cents", up, 33, 3.5f, true, +25.0f));
        auto dn = makeBassNote (midiToHz (28), 1.4, -25.0f, false, 102);
        results.push_back (testCase ("E1 -25 cents", dn, 28, 3.5f, true, -25.0f));
        auto up2 = makeBassNote (midiToHz (43), 1.4, +8.0f, false, 103);
        results.push_back (testCase ("G2 +8 cents (fino)", up2, 43, 2.0f, true, +8.0f));
    }

    // 3) Armónico dominante (2º y 3º mas fuertes que la fundamental) —
    //    el clasico caso que provoca saltos de octava
    {
        auto sig = makeBassNote (midiToHz (28), 1.6, 0.0f, true, 201);
        results.push_back (testCase ("E1 armominante (octava)", sig, 28, 3.0f));
        auto sig2 = makeBassNote (midiToHz (43), 1.6, 0.0f, true, 202);
        results.push_back (testCase ("G2 armominante (octava)", sig2, 43, 3.0f));
    }

    // 4) Notas agudas y graves limite del rango (27-540 Hz)
    {
        auto hi = makeBassNote (midiToHz (52), 1.2, 0.0f, false, 301); // G3 196 Hz
        results.push_back (testCase ("G3 (limite agudo)", hi, 52, 3.0f));
        auto lo = makeBassNote (midiToHz (21), 1.8, 0.0f, false, 302); // A0 55 Hz
        results.push_back (testCase ("A0 (55 Hz, grave)", lo, 21, 3.5f));
    }

    // 5) Silencio: debe cortar la lectura
    {
        auto sil = makeSilence (1.0);
        results.push_back (testCase ("silencio -> sin senal", sil, -1, 0.f, false));
    }

    // ---------------- Guia de afinacion (computeTuningGuide) ----------------
    {
        struct GCase { const char* name; float exact; int tuning; bool wantTarget;
                       int wantString; int wantMidi; float wantOffset; int wantSemi; bool wantInTune; };
        const GCase gcases[] = {
            { "EADG: A1+5ct   -> 3a A1 (+5ct)",   33.05f, 0, true, 3, 33,   5.0f, 0, false },
            { "EADG: E1 exacto -> 4a E1 (0ct)",     28.0f, 0, true, 4, 28,   0.0f, 0, true  },
            { "EADG: F1 (sobra 1 tono) -> aflojar1",29.0f, 0, true, 4, 28, 100.0f, 1, false },
            { "EADG: Eb1 (falta 1 tono) -> subir1", 27.0f, 0, true, 4, 28,-100.0f, 1, false },
            { "EADG: G1 -> mas cerca de A1",        31.0f, 0, true, 3, 33,-200.0f, 2, false },
            { "DropD: E1 -> bajar 2 a D1",          28.0f, 1, true, 4, 26, 200.0f, 2, false },
            { "DropD: D1 exacto -> 4a D1",          26.0f, 1, true, 4, 26,   0.0f, 0, true  },
            { "Si5a: B0 exacto -> 5a B0",           23.0f, 4, true, 5, 23,   0.0f, 0, true  },
            { "Cromatico: sin objetivo",            30.7f, 5, false,0, 31, -30.0f, 0, false },
        };
        constexpr int kN = (int) (sizeof (gcases) / sizeof (gcases[0]));
        int gfails = 0;
        for (const auto& c : gcases)
        {
            const auto g = xvdsp::computeTuningGuide (c.exact, c.tuning);
            const bool ok = g.hasTarget == c.wantTarget
                         && (! c.wantTarget || (g.stringNumber == c.wantString
                                              && g.targetMidi == c.wantMidi
                                              && std::fabs (g.offsetCents - c.wantOffset) < 0.6f
                                              && g.semitonesAway == c.wantSemi
                                              && g.inTune == c.wantInTune));
            if (! ok) ++gfails;
            std::printf (" [%s] %-40s off=%+.0fct semi=%d%s\n", ok ? " OK " : "FAIL", c.name,
                         g.offsetCents, g.semitonesAway,
                         g.hasTarget ? (std::string (" str") + std::to_string (g.stringNumber)).c_str()
                                     : " (crom)");
        }
        CaseResult gr;
        gr.name = "guia de afinacion (" + std::to_string (kN - gfails) + "/" + std::to_string (kN) + ")";
        gr.pass = (gfails == 0);
        gr.detail = gr.pass ? "todas las rutas objetivo ok" : "guias incorrectas";
        results.push_back (gr);
    }

    // Resumen
    int fails = 0;
    std::printf ("\n================ XV Bass Tuner — Tests ================\n");
    for (const auto& r : results) {
        std::printf (" [%s] %-34s %s\n", r.pass ? " OK " : "FAIL", r.name.c_str(), r.detail.c_str());
        if (! r.pass) ++fails;
    }
    std::printf ("-------------------------------------------------------\n");
    std::printf (" %d/%d tests OK\n", (int) results.size() - fails, (int) results.size());
    return fails == 0 ? 0 : 1;
}
