// Banco de pruebas del mástil XV (XVNeck.h — sin JUCE, standalone).
// Verifica unísonos, octavas, tope de trastes, afinaciones (incluida la de
// 5 cuerdas y la cromática) y las máscaras de escalas con raíz rotada.
//
// Compilar:  g++ -O2 -std=c++17 -Wall -Wextra -o neck_test tools/neck_test.cpp
// Ejecutar:  ./neck_test
#include "../Source/DSP/XVNeck.h"
#include "../Source/DSP/XVPhotoNeck.h"

#include <cstdio>

static int g_ok = 0, g_total = 0;

static void check (bool cond, const char* what)
{
    ++g_total;
    if (cond) { ++g_ok; }
    else      { std::printf("FALLO: %s\n", what); }
}

template <size_t N>
static bool sameMarks (const xvdsp::NeckMarkList& l, const int (&expect)[N][2], int n)
{
    if (l.count != n || (size_t) n > N) return false;
    for (int i = 0; i < n; ++i)
        if (l.marks[(size_t) i].string != expect[i][0] || l.marks[(size_t) i].fret != expect[i][1])
            return false;
    return true;
}

int main()
{
    using namespace xvdsp;
    const auto& std4 = kTunings[0];   // E1 A1 D2 G2 = 28 33 38 43
    const auto& dropD = kTunings[1];  // D1 A1 D2 G2 = 26 33 38 43
    const auto& bstd5 = kTunings[4];  // B0 E1 A1 D2 G2 = 23 28 33 38 43

    std::printf("-- unisonos --\n");

    {   // E2 (40): traste12 en E,7 en A,2 en D
        const int e[6][2] = { {0,12}, {1,7}, {2,2} };
        check (sameMarks (exactNotePositions (40, std4), e, 3), "E2 unisonos en Mi estandar");
    }
    {   // E1 (28) al aire: sólo cuerda0 traste0
        const int e[6][2] = { {0,0} };
        check (sameMarks (exactNotePositions (28, std4), e, 1), "E1 al aire");
    }
    {   // Drop D: D1 (26) al aire en la cuerda grave
        const int e[6][2] = { {0,0} };
        check (sameMarks (exactNotePositions (26, dropD), e, 1), "D1 al aire en Drop D");
    }
    {   // D2 (38) en Drop D: traste12 cuerda0,5 cuerda1,0 cuerda2
        const int e[6][2] = { {0,12}, {1,5}, {2,0} };
        check (sameMarks (exactNotePositions (38, dropD), e, 3), "D2 unisonos en Drop D");
    }
    {   // 5 cuerdas: B0 (23) al aire
        const int e[6][2] = { {0,0} };
        check (sameMarks (exactNotePositions (23, bstd5), e, 1), "B0 al aire en Si estandar");
    }
    {   // B2 (47) en Si estandar: trastes19,14,9,4 (la cuerda G no llega)
        const int e[6][2] = { {1,19}, {2,14}, {3,9}, {4,4} };
        check (sameMarks (exactNotePositions (47, bstd5), e, 4), "B2 unisonos en5 cuerdas");
    }

    std::printf("-- octavas / tope de trastes --\n");

    check (pitchClassOf (0) == 0 && pitchClassOf (12) == 0 && pitchClassOf (-3) == 9
           && pitchClassOf (61) == 1, "pitchClassOf mod12");
    check (exactNotePositions (40, std4, /*maxFret*/ 11).count == 2,
           "tope maxFret excluye traste12");
    {   // Clase Do (0) en Mi estándar0-20: E:8,20 A:3,15 D:10 G:5,17 =7
        const int e[7][2] = { {0,8}, {0,20}, {1,3}, {1,15}, {2,10}, {3,5}, {3,17} };
        check (sameMarks (pitchClassPositions (0, std4), e, 7), "clase Do completa0-20");
    }
    {   // Con tope en traste12 quedan: E:8 A:3 D:10 G:5 =4
        const int e[6][2] = { {0,8}, {1,3}, {2,10}, {3,5} };
        check (sameMarks (pitchClassPositions (0, std4, 12), e, 4), "clase Do con tope12");
    }

    std::printf("-- escalas --\n");

    const auto& mayor = kNeckScales[0];
    const auto& pentMen = kNeckScales[3];
    const auto& blues = kNeckScales[5];

    check (kNumNeckScales == 6, "seis escalas en la tabla");
    {   // Do mayor: C D E F G A B
        const bool in[12] = { true,false,true,false,true,true,false,true,false,true,false,true };
        bool ok = true;
        for (int pc = 0; pc < 12; ++pc)
            ok = ok && (inScale (pc, 0, mayor) == in[pc]);
        check (ok, "Do mayor completo");
    }
    {   // La mayor (raiz9): A B C# D E F# G# -> pcs9,11,1,2,4,6,8
        check (inScale (9, 9, mayor) && inScale (11, 9, mayor) && inScale (1, 9, mayor)
               && inScale (2, 9, mayor) && ! inScale (0, 9, mayor) && ! inScale (3, 9, mayor),
               "La mayor con raiz rotada");
    }
    {   // La pentatonica menor (raiz9): A C D E G -> pcs9,0,2,4,7
        check (inScale (9, 9, pentMen) && inScale (0, 9, pentMen) && inScale (2, 9, pentMen)
               && inScale (4, 9, pentMen) && inScale (7, 9, pentMen)
               && ! inScale (1, 9, pentMen) && ! inScale (5, 9, pentMen),
               "La pentatonica menor");
    }
    {   // Blues en Do: C Eb F F# G Bb ->0,3,5,6,7,10
        check (inScale (0, 0, blues) && inScale (3, 0, blues) && inScale (6, 0, blues)
               && inScale (10, 0, blues) && ! inScale (8, 0, blues) && ! inScale (1, 0, blues),
               "Blues en Do");
        // Blues en La (raiz9): pcs9,0,2,3,7,10 -> el3 (C) pertenece
        check (inScale (3, 9, blues) && ! inScale (5, 9, blues), "Blues en La con raiz rotada");
    }

    std::printf("-- afinaciones --\n");

    check (effectiveTuning (5).numStrings == 4 && effectiveTuning (5).targetMidi[0] == 28,
           "cromatica muestra Mi estandar");
    check (effectiveTuning (-1).numStrings == 4, "indice invalido cae en Mi estandar");
    check (effectiveTuning (4).numStrings == 5, "Si estandar conserva5 cuerdas");

    std::printf("-- foto del bajo (panel Bass) --\n");

    for (const auto* g : { &kPhotoNeckSquier, &kPhotoNeckSterling, &kPhotoNeckJapan })
    {
        const bool isSquier = (g == &kPhotoNeckSquier);
        const char* who = isSquier ? "Squier" : "Sterling";

        char buf[96];
        auto named = [&] (const char* what)
        {
            std::snprintf (buf, sizeof (buf), "%s: %s", who, what);
            return buf;
        };

        check (g->nutFrac > 0.70f && g->nutFrac < 0.95f, named ("nut en el tercio derecho"));
        check (g->scaleFrac > 0.60f && g->scaleFrac < 0.90f, named ("escala coherente con la foto"));
        check (std::fabs (photoWireFrac (*g, 12) - (g->nutFrac - g->scaleFrac * 0.5f)) < 1.0e-5f,
               named ("f12 = nut - escala/2"));

        bool dec = true;
        float prev = 2.0f;
        for (int f = 1; f <= 20; ++f)
        {
            const float w = photoWireFrac (*g, f);
            if (w >= prev) dec = false;
            prev = w;
        }
        check (dec, named ("alambres decrecientes hacia el cuerpo"));

        bool between = true;
        for (int f = 1; f <= 17; ++f)
        {
            const float c = photoFretCenterFrac (*g, f);
            if (! (photoWireFrac (*g, f) < c && c < photoWireFrac (*g, f - 1)))
                between = false;
        }
        check (between, named ("centro de espacio entre alambres"));
        check (photoFretCenterFrac (*g, 0) == g->nutFrac, named ("traste0 sobre el nut"));

        bool spacesDec = true;
        for (int f = 2; f <= 15; ++f)
        {
            const float a = photoWireFrac (*g, f - 1) - photoWireFrac (*g, f);
            const float b = photoWireFrac (*g, f) - photoWireFrac (*g, f + 1);
            if (! (a > b)) spacesDec = false;
        }
        check (spacesDec, named ("espacios de traste decrecientes"));

        bool asc = true;
        float py = 0.0f;
        for (int s = 0; s < 4; ++s)
        {
            const float y = photoStringFrac (*g, s);
            if (y <= py || y <= 0.0f || y >= 1.0f) asc = false;
            py = y;
        }
        check (asc, named ("cuerdas1..4 ascendentes dentro de la foto"));
        check (photoStringFrac (*g, -3) == g->stringFrac[0]
               && photoStringFrac (*g, 99) == g->stringFrac[3],
               named ("indices de cuerda recortados al rango"));
    }

    std::printf("------------------------------------------------\n");
    std::printf(" %d/%d tests OK\n", g_ok, g_total);
    return g_ok == g_total ? 0 : 1;
}
