// =============================================================================
//  AUNames.h — nombre completo ("Fabricante: Plugin") de un Audio Unit a partir
//  del identificador de JUCE, sin instanciar el plugin. Solo hace algo en macOS.
// =============================================================================
#pragma once

#include <juce_core/juce_core.h>

juce::String auComponentFullName (const juce::String& juceIdentifier);
