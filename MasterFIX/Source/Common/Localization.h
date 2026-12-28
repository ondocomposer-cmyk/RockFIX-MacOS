#pragma once
#include <juce_core/juce_core.h>
#include "InterPluginLearnHub.h"

#define MASTERFIX_STR(s) juce::String::fromUTF8(reinterpret_cast<const char*>(u8##s))

namespace AsanovSound
{

#ifndef ASANOV_LOCALIZATION_DEFINED
#define ASANOV_LOCALIZATION_DEFINED

enum class Language : int
{
    Russian = 0,
    English = 1
};

class Localization
{
public:
    static Language getLanguage() noexcept
    {
        return static_cast<Language>(InterPluginLearnHub::getInstance().getLanguage());
    }

    static void setLanguage(Language lang) noexcept
    {
        InterPluginLearnHub::getInstance().setLanguage(static_cast<int>(lang));
    }

    static bool isRussian() noexcept { return getLanguage() == Language::Russian; }
    static bool isEnglish() noexcept { return getLanguage() == Language::English; }

    static juce::String tr(const char8_t* ruUtf8, const char* en)
    {
        return isEnglish() ? juce::String(en) : juce::String::fromUTF8(reinterpret_cast<const char*>(ruUtf8));
    }

    static juce::String tr(const char* ruUtf8, const char* en)
    {
        return isEnglish() ? juce::String(en) : juce::String::fromUTF8(ruUtf8);
    }

    static juce::String tr(const juce::String& ru, const juce::String& en)
    {
        return isEnglish() ? en : ru;
    }
};

inline juce::String loc(const char8_t* ruUtf8, const char* en)
{
    return Localization::tr(ruUtf8, en);
}

inline juce::String loc(const char* ruUtf8, const char* en)
{
    return Localization::tr(ruUtf8, en);
}

#endif // ASANOV_LOCALIZATION_DEFINED

} // namespace AsanovSound
