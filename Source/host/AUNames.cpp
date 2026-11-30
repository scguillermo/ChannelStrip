// Archivo aislado a propósito: los headers de AudioToolbox definen tipos globales
// (Point, Rect...) que no deben mezclarse con el resto del código de la interfaz.
#include "AUNames.h"

#if JUCE_MAC
 #include <AudioToolbox/AudioToolbox.h>
#endif

juce::String auComponentFullName ([[maybe_unused]] const juce::String& identifier)
{
   #if JUCE_MAC
    // Formato de JUCE: "AudioUnit:Effects/aufx,SUBT,MANU"
    auto codes = juce::StringArray::fromTokens (identifier.fromLastOccurrenceOf ("/", false, false), ",", "");
    if (codes.size() != 3)
        return {};

    auto toOSType = [] (const juce::String& s)
    {
        UInt32 v = 0;
        for (int i = 0; i < 4; ++i)
            v = (v << 8) | (UInt32) (uint8_t) (i < s.length() ? (char) s[i] : ' ');
        return (OSType) v;
    };

    AudioComponentDescription desc {};
    desc.componentType         = toOSType (codes[0]);
    desc.componentSubType      = toOSType (codes[1]);
    desc.componentManufacturer = toOSType (codes[2]);

    if (AudioComponent comp = AudioComponentFindNext (nullptr, &desc))
    {
        CFStringRef cfName = nullptr;
        if (AudioComponentCopyName (comp, &cfName) == noErr && cfName != nullptr)
        {
            auto result = juce::String::fromCFString (cfName);
            CFRelease (cfName);
            return result;
        }
    }
   #endif
    return {};
}
