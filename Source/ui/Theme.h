// =============================================================================
//  Theme.h — colores y tipografía. Los colores base cambian con el tema
//  elegido (preferencia global); los acentos de cada sección se mantienen
//  para que el usuario reconozca siempre cada módulo.
// =============================================================================
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace Theme
{
    // Base (dependen del tema)
    inline juce::Colour background  { 0xff0d0f12 };
    inline juce::Colour header      { 0xff13151a };
    inline juce::Colour panelTop    { 0xff1c1f25 };
    inline juce::Colour panelBottom { 0xff16181d };
    inline juce::Colour panelEdge   { 0xff2a2e36 };
    inline juce::Colour display     { 0xff090a0d };
    inline juce::Colour grid        { 0xff1b1e25 };
    inline juce::Colour control     { 0xff22262d };
    inline juce::Colour controlHi   { 0xff2d323b };
    inline juce::Colour track       { 0xff252930 };
    inline juce::Colour knobTop     { 0xff3d424c };
    inline juce::Colour knobBottom  { 0xff1b1e23 };
    inline juce::Colour text        { 0xffe7eaef };
    inline juce::Colour textDim     { 0xff8e949f };
    inline juce::Colour textFaint   { 0xff5b616c };
    inline juce::Colour onAccent    { 0xff0d0f12 };   // texto sobre botones encendidos

    // Acentos por sección
    inline juce::Colour preamp { 0xffe9a43e };
    inline juce::Colour eq     { 0xff3cc8d0 };
    inline juce::Colour comp   { 0xffef6c5c };
    inline juce::Colour sat    { 0xffb27df1 };
    inline juce::Colour output { 0xffd2d7df };
    inline juce::Colour insert { 0xff5c9df6 };
    inline juce::Colour gate   { 0xff7fd37a };
    inline juce::Colour trans  { 0xfff0d050 };
    inline juce::Colour limit  { 0xfff08ab0 };
    inline juce::Colour macro  { 0xff9aa7ff };

    // Estados
    inline juce::Colour danger { 0xffe5484d };
    inline juce::Colour good   { 0xff3fcf8e };
    inline juce::Colour warn   { 0xffe8c44b };

    inline int current = 0;

    inline juce::StringArray names()
    {
        return { "Oscuro", "Grafito", "Medianoche", "Claro", "Alto contraste" };
    }

    inline void apply (int index)
    {
        current = juce::jlimit (0, 4, index);
        auto set = [] (std::initializer_list<juce::uint32> c)
        {
            juce::Colour* targets[] = { &background, &header, &panelTop, &panelBottom, &panelEdge, &display, &grid,
                                        &control, &controlHi, &track, &knobTop, &knobBottom, &text, &textDim, &textFaint, &onAccent };
            size_t i = 0;
            for (auto v : c) *targets[i++] = juce::Colour (v);
        };

        switch (current)
        {
            case 1:  set ({ 0xff1a1c20, 0xff202328, 0xff2a2d33, 0xff24272c, 0xff3a3e46, 0xff141518, 0xff2a2d33,
                            0xff31353c, 0xff3c414a, 0xff363a41, 0xff50565f, 0xff2a2d33, 0xffeef0f3, 0xff9ea4ae, 0xff6b717c, 0xff1a1c20 }); break;
            case 2:  set ({ 0xff0a0e17, 0xff0f1420, 0xff141b2a, 0xff101623, 0xff24304a, 0xff070a11, 0xff172036,
                            0xff1a2336, 0xff243049, 0xff1e2840, 0xff35405a, 0xff151c2b, 0xffe4ebf7, 0xff8592ad, 0xff56617a, 0xff0a0e17 }); break;
            case 3:  set ({ 0xffe6e8ec, 0xfff3f4f6, 0xfffafbfc, 0xffeef0f3, 0xffc9cdd4, 0xffffffff, 0xffe3e6ea,
                            0xffe9ecf0, 0xffdde1e7, 0xffd5d9df, 0xfff7f8fa, 0xffc7ccd3, 0xff1c2026, 0xff59606b, 0xff8a919c, 0xffffffff }); break;
            case 4:  set ({ 0xff000000, 0xff000000, 0xff0a0a0a, 0xff050505, 0xff8a8a8a, 0xff000000, 0xff333333,
                            0xff161616, 0xff2a2a2a, 0xff3a3a3a, 0xff5a5a5a, 0xff1a1a1a, 0xffffffff, 0xffe0e0e0, 0xffb0b0b0, 0xff000000 }); break;
            default: set ({ 0xff0d0f12, 0xff13151a, 0xff1c1f25, 0xff16181d, 0xff2a2e36, 0xff090a0d, 0xff1b1e25,
                            0xff22262d, 0xff2d323b, 0xff252930, 0xff3d424c, 0xff1b1e23, 0xffe7eaef, 0xff8e949f, 0xff5b616c, 0xff0d0f12 }); break;
        }

        // El tema claro usa acentos algo más oscuros para mantener el contraste.
        const bool light = current == 3;
        preamp = juce::Colour (light ? 0xffc77d12 : 0xffe9a43e);
        eq     = juce::Colour (light ? 0xff0f97a0 : 0xff3cc8d0);
        comp   = juce::Colour (light ? 0xffd2483a : 0xffef6c5c);
        sat    = juce::Colour (light ? 0xff8b52d1 : 0xffb27df1);
        output = juce::Colour (light ? 0xff4a5160 : 0xffd2d7df);
        insert = juce::Colour (light ? 0xff2f75d6 : 0xff5c9df6);
        gate   = juce::Colour (light ? 0xff3e9b3a : 0xff7fd37a);
        trans  = juce::Colour (light ? 0xffb58d00 : 0xfff0d050);
        limit  = juce::Colour (light ? 0xffd04c86 : 0xfff08ab0);
        macro  = juce::Colour (light ? 0xff5563d9 : 0xff9aa7ff);
    }

    inline juce::Font font (float height, bool bold = false)
    {
        return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
    }
}
