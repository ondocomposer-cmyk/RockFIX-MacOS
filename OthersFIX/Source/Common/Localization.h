#pragma once

#include <juce_core/juce_core.h>

#define OTHERSFIX_STR(s) juce::String::fromUTF8(reinterpret_cast<const char*>(u8##s))

namespace AsanovSound
{

enum class Language
{
    Russian = 0,
    English = 1
};

class Localization
{
public:
    static Language getCurrentLanguage() noexcept
    {
        return currentLang;
    }

    static void setLanguage(Language lang) noexcept
    {
        currentLang = lang;
    }

    static bool isRussian() noexcept
    {
        return currentLang == Language::Russian;
    }

    static bool isEnglish() noexcept
    {
        return currentLang == Language::English;
    }

    // Helper translation string picker
    static juce::String get(const juce::String& ruText, const juce::String& enText)
    {
        return (currentLang == Language::Russian) ? ruText : enText;
    }

private:
    static inline Language currentLang { Language::Russian };
};

} // namespace AsanovSound
