// Renderiza la tarjeta del afinador XV con el codigo REAL de pintura (JUCE offscreen).
// Usa el afinador real con senales sinteticas, asi que la lectura mostrada es autentica.
//
//   ./tuner_screenshot [intune|flat|wrong|menu] [salida.png]
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <cmath>
#include <cstdio>
#include <vector>

static std::vector<float> makeNote (double hz, double seconds, double centsOffset)
{
    const double sr = 48000.0;
    const int n = static_cast<int> (seconds * sr);
    std::vector<float> buf (static_cast<size_t> (n));
    const double f = hz * std::pow (2.0, centsOffset / 1200.0);

    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr;
        const double env = std::min (1.0, t / 0.006) * std::exp (-t / (1.8 * seconds + 0.05));
        const double s = std::sin (2.0 * M_PI * f * t)
                       + 0.55 * std::sin (2.0 * M_PI * 2.0 * f * t)
                       + 0.28 * std::sin (2.0 * M_PI * 3.0 * f * t);
        buf[static_cast<size_t> (i)] = static_cast<float> (env * s * 0.5);
    }
    return buf;
}

int main (int argc, char** argv)
{
    const juce::String mode    = argc > 1 ? juce::String (argv[1]) : juce::String ("intune");
    const juce::String outPath = argc > 2 ? juce::String (argv[2]) : juce::String ("tuner_screenshot.png");

    XVBassPedalAudioProcessor proc;
    auto& tuner = proc.getTuner();
    tuner.prepare (48000.0);

    // "intune": E1 afinada; "flat": E1 -17 ct; "wrong": Eb1 (falta 1 semiton a E1)
    const bool wrong = (mode == "wrong");
    const double hz = wrong ? 38.891 : 41.203;
    const double centsOff = (mode == "flat") ? -17.0 : 0.4;
    auto sig = makeNote (hz, 1.2, centsOff);
    proc.setTuningIndex (0); // Mi estandar

    xvdsp::TunerReading r;
    const int block = 240;          // 5 ms
    int sinceUi = 0;
    for (size_t i = 0; i + block <= sig.size(); i += static_cast<size_t> (block))
    {
        tuner.pushSamples (sig.data() + i, block);
        sinceUi += block;
        if (sinceUi >= 1067)        // ~45 Hz como el timer del editor
        {
            sinceUi = 0;
            r = tuner.analyze();
        }
    }

    if (! r.hasSignal)
    {
        std::fprintf (stderr, "ERROR: el afinador no detecto la senal\n");
        return 2;
    }

    XVAppleTunerCard card (proc, {});
    const int W = 1020, H = 600;    // 2x de510x300 (tamano real de la tarjeta)
    card.setBounds (0, 0, W, H);
    card.updateReading (r);
    if (mode == "menu")
        card.setTuningMenuOpen (true);

    juce::Image img (juce::Image::ARGB, W, H, true);
    juce::Graphics g (img);

    // Mismo fondo del editor (PluginEditor.cpp:485)
    const juce::ColourGradient bg (juce::Colour (0xff191a20), W * 0.5f, H * 0.44f,
                                   juce::Colour (0xff09090c), 0.0f, static_cast<float> (H), true);
    g.setGradientFill (bg);
    g.fillAll();

    card.paint (g);

    const juce::File out = juce::File::getCurrentWorkingDirectory().getChildFile (outPath);
    out.deleteFile();
    juce::FileOutputStream fos (out);
    if (! fos.openedOk())
    {
        std::fprintf (stderr, "ERROR: no se pudo escribir %s\n", outPath.toRawUTF8());
        return 3;
    }
    juce::PNGImageFormat png;
    if (! png.writeImageToStream (img, fos))
        return 4;
    fos.flush();

    std::printf ("OK %-34s nota=%s%d  cents=%+.2f  freq=%.2f Hz\n",
                 outPath.toRawUTF8(), r.noteNameEs, r.octave, r.cents, r.freqHz);
    return 0;
}
