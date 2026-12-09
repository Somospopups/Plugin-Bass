// Shim de BinaryData para verificación de sintaxis (los símbolos reales los genera juce_add_binary_data).
#pragma once
namespace BinaryData
{
    extern const char* pedal_base_active_png;
    extern const int   pedal_base_active_pngSize;
    extern const char* pedal_base_bypass_png;
    extern const int   pedal_base_bypass_pngSize;
    extern const char* knob_pointer_filmstrip_128_png;
    extern const int   knob_pointer_filmstrip_128_pngSize;
    extern const char* cab_switch_0_bass_png;
    extern const int   cab_switch_0_bass_pngSize;
    extern const char* cab_switch_1_punk_png;
    extern const int   cab_switch_1_punk_pngSize;
    extern const char* cab_switch_2_clean_png;
    extern const int   cab_switch_2_clean_pngSize;
    extern const char* footswitch_0_up_png;
    extern const int   footswitch_0_up_pngSize;
    extern const char* footswitch_1_down_png;
    extern const int   footswitch_1_down_pngSize;
    extern const char* bass_squier_png;
    extern const int   bass_squier_pngSize;
    extern const char* bass_sterling_png;
    extern const int   bass_sterling_pngSize;
    extern const char* bass_japan_png;
    extern const int   bass_japan_pngSize;

    const char* getNamedResource (const char* resourceNameUTF8, int& dataSizeInBytes);
    int  getNamedResourceListSize();
    const char** getNamedResourceList();
}
