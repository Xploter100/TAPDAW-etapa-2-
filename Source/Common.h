// TAPDAW - por TAPELAB
// Cabecera común: módulos de JUCE y constantes globales.
#pragma once

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <juce_graphics/juce_graphics.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <vector>

#include "Core/Constants.h"

namespace tap
{
    // Los textos con tildes o eñes pasan por aquí (el código fuente es UTF-8).
    inline juce::String tx (const char* utf8)
    {
        return juce::String::fromUTF8 (utf8);
    }
}
