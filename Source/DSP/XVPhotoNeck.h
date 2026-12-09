// Geometría del bajo real (foto) para el panel "Bass" — sin JUCE, standalone.
//
// Los dos bajos del dueño se usan tal cual salieron de la foto: con sus
// cuerdas reales intactas del puente hasta cada clavija. Sobre la foto se
// dibujan encima las marcas (unísonos/octavas/escalas), así que hace falta
// saber dónde están el nut, los trastes y las cuerdas EN LA IMAGEN.
//
// Todo se guarda normalizado (fracción del ancho/alto de la foto recortada),
// así la geometría es independiente del tamaño con que se dibuje.
//
// Coordenadas calibradas sobre las fotos reales del repo (uploads):
//   - Squier Precision negra   (image-13.png,1836x512, recorte bbox total)
//   - Sterling surf green      (image-14.png, recorte (1,2)-(1485,640))
#pragma once

#include <array>
#include <cmath>

namespace xvdsp
{

struct PhotoNeckGeom
{
    float nutFrac;                     // x del nut / ancho de la foto
    float scaleFrac;                   // longitud de escala (nut -> puente) / ancho
    std::array<float, 4> stringFrac;   // y de cada cuerda / alto (0 = cuerda grave)
};

// Squier: nut en1485/1836, escala1359 px, cuerdas y =222,245,266,291 sobre512.
inline constexpr PhotoNeckGeom kPhotoNeckSquier {
    0.808824f, 0.740196f, {{ 0.433594f, 0.478516f, 0.519531f, 0.568359f }}
};

// Sterling (foto con cuerdas): nut en1290/1490 del recorte, escala1117 px,
// cuerdas y =291,311,330,348 sobre638.
inline constexpr PhotoNeckGeom kPhotoNeckSterling {
    0.865772f, 0.749664f, {{ 0.456113f, 0.487461f, 0.517241f, 0.545455f }}
};

// Squier Japan 1992 "Famous" (azul): nut en1468/1835, escala1350 px,
// cuerdas y =239,257,277,297 sobre512.
inline constexpr PhotoNeckGeom kPhotoNeckJapan {
    0.800000f, 0.735695f, {{ 0.466797f, 0.501953f, 0.541016f, 0.580078f }}
};

// x (fracción del ancho) del ALAMBRE del traste n (1..20). n<=0 -> nut.
// Fórmula física: distancia desde el nut = escala * (1 - 2^(-n/12)).
inline float photoWireFrac (const PhotoNeckGeom& g, int fret) noexcept
{
    if (fret <= 0)
        return g.nutFrac;
    return g.nutFrac - g.scaleFrac * (1.0f - std::pow (2.0f, -static_cast<float> (fret) / 12.0f));
}

// Centro del ESPACIO del traste f: f=0 -> sobre el nut (cuerda al aire);
// f>=1 -> punto medio entre el alambre f-1 y f.
inline float photoFretCenterFrac (const PhotoNeckGeom& g, int fret) noexcept
{
    if (fret <= 0)
        return g.nutFrac;
    return (photoWireFrac (g, fret) + photoWireFrac (g, fret - 1)) * 0.5f;
}

// y (fracción del alto) de la cuerda `string` (0 = grave ..3 = aguda).
// El índice se recorta al rango de la foto (los bajos son de4 cuerdas).
inline float photoStringFrac (const PhotoNeckGeom& g, int string) noexcept
{
    const int s = string < 0 ? 0 : (string > 3 ? 3 : string);
    return g.stringFrac[static_cast<size_t> (s)];
}

} // namespace xvdsp
