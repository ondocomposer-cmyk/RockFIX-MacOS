#pragma once
#include <juce_core/juce_core.h>

namespace AsanovSound
{

/**
 * @brief Thread-safe and locale-independent parser for DAW track names.
 *
 * Implements strict hierarchical routing (buses -> narrow sub-roles -> generic instruments)
 * with full dual-language support (English & Russian UTF-8).
 */
class TrackNameAutoRouter
{
public:
    struct DrumRoutingResult
    {
        bool matched = false;
        int targetSlot = -1;       // 0: Kick, 1: Snare, 2: Toms, 3: HiHat, 4: Overheads, 5: Room, 6: DrumBus
        int targetCymbal = 0;      // 0: ALL, 1: CRASH L, 2: CRASH R, 3: RIDE, 4: CHINA/SPLASH
        juce::String moduleNameRus;
        juce::String moduleNameEng;
    };

    struct GuitarRoutingResult
    {
        bool matched = false;
        int targetMode = -1;       // 0: Bass, 1: AcGtr, 2: RhyDist, 3: CleanCrunch, 4: LeadCleanCrunch, 5: LeadDist, 6: AcBus, 7: DistBus
        juce::String moduleNameRus;
        juce::String moduleNameEng;
    };

    struct VocalRoutingResult
    {
        bool matched = false;
        int targetMode = -1;       // 0: Aggressive, 1: Melodic, 2: Backing
        juce::String moduleNameRus;
        juce::String moduleNameEng;
    };

    struct OthersRoutingResult
    {
        bool matched = false;
        int targetPreset = -1;     // 0: Piano, 1: Organ, 2: Strings, 3: Synth Pad, 4: Synth Lead
        juce::String moduleNameRus;
        juce::String moduleNameEng;
    };

    //==============================================================================
    // Token & substring matching helpers
    //==============================================================================

    static bool containsSub(const juce::String& text, const juce::String& sub) noexcept
    {
        return text.contains(sub);
    }

    static bool containsToken(const juce::String& text, const juce::String& token) noexcept
    {
        int pos = 0;
        const int tokLen = token.length();
        const int textLen = text.length();

        while ((pos = text.indexOf(pos, token)) != -1)
        {
            bool validBefore = (pos == 0);
            if (!validBefore)
            {
                juce::juce_wchar prev = text[pos - 1];
                if (!juce::CharacterFunctions::isLetterOrDigit(prev))
                    validBefore = true;
            }

            int nextPos = pos + tokLen;
            bool validAfter = (nextPos >= textLen);
            if (!validAfter)
            {
                juce::juce_wchar next = text[nextPos];
                if (!juce::CharacterFunctions::isLetterOrDigit(next))
                    validAfter = true;
            }

            if (validBefore && validAfter)
                return true;

            pos += tokLen;
        }
        return false;
    }

    static bool isGenericDawTrackName(const juce::String& rawName) noexcept
    {
        juce::String s = rawName.toLowerCase().trim();
        if (s.isEmpty())
            return true;

        // Check patterns: audio 1, track 1, track_1, inst 1, midi 1, дорожка 1, аудио 1, трек 1
        juce::String base = s;
        while (base.isNotEmpty() && (base.endsWithChar(' ') || base.endsWithChar('_') || base.endsWithChar('-')
               || juce::CharacterFunctions::isDigit(base.getLastCharacter())))
        {
            base = base.dropLastCharacters(1).trim();
        }

        if (base.isEmpty())
            return true;

        if (base == "audio" || base == "track" || base == "inst" || base == "instrument" || base == "midi"
            || base == juce::String::fromUTF8("аудио") || base == juce::String::fromUTF8("трек")
            || base == juce::String::fromUTF8("дорожка"))
        {
            return true;
        }

        return false;
    }

    //==============================================================================
    // DrumFIX Parser
    //==============================================================================
    static DrumRoutingResult detectDrumSlot(const juce::String& rawName) noexcept
    {
        DrumRoutingResult res;
        if (isGenericDawTrackName(rawName))
            return res;

        juce::String s = rawName.toLowerCase().trim();

        // 1. DRUM BUS (FIRST!)
        if (containsSub(s, "drum bus") || containsSub(s, "drumbus") || containsSub(s, "drums bus")
            || containsSub(s, "kit bus") || containsSub(s, "all drums") || containsSub(s, "drum group") || containsSub(s, "drums group")
            || s == "drums" || s == "drum" || s == juce::String::fromUTF8("барабаны") || s == juce::String::fromUTF8("ударные")
            || containsSub(s, "drums_bus") || containsSub(s, "drum_bus")
            || containsSub(s, juce::String::fromUTF8("драм бас")) || containsSub(s, juce::String::fromUTF8("драмбас"))
            || containsSub(s, juce::String::fromUTF8("драмбус")) || containsSub(s, juce::String::fromUTF8("шина удар"))
            || containsSub(s, juce::String::fromUTF8("шина бараб")) || containsSub(s, juce::String::fromUTF8("группа бараб"))
            || containsSub(s, juce::String::fromUTF8("ударные шина")) || containsSub(s, juce::String::fromUTF8("барабаны шина"))
            || containsSub(s, juce::String::fromUTF8("группа удар")))
        {
            res.matched = true;
            res.targetSlot = 6; // DrumBus
            res.moduleNameRus = juce::String::fromUTF8("ШИНА УДАРНЫХ");
            res.moduleNameEng = "DRUM BUS";
            return res;
        }

        // 2. KICK
        if (containsSub(s, "kick") || containsSub(s, "kik") || containsToken(s, "bd")
            || containsSub(s, "bass drum") || containsSub(s, "bassdrum") || containsSub(s, "sub kick")
            || containsSub(s, juce::String::fromUTF8("бочка")) || containsSub(s, juce::String::fromUTF8("кик"))
            || containsSub(s, juce::String::fromUTF8("бас-барабан")) || containsSub(s, juce::String::fromUTF8("бас барабан")))
        {
            res.matched = true;
            res.targetSlot = 0; // Kick
            res.moduleNameRus = juce::String::fromUTF8("БОЧКА");
            res.moduleNameEng = "KICK";
            return res;
        }

        // 3. SNARE
        if (containsSub(s, "snare") || containsSub(s, "snr") || containsToken(s, "sd") || containsSub(s, "rimshot")
            || containsSub(s, juce::String::fromUTF8("малый")) || containsSub(s, juce::String::fromUTF8("рабочий"))
            || containsSub(s, juce::String::fromUTF8("снейр")) || containsSub(s, juce::String::fromUTF8("снэйр"))
            || containsSub(s, juce::String::fromUTF8("снэр")) || containsSub(s, juce::String::fromUTF8("ведущий")))
        {
            res.matched = true;
            res.targetSlot = 1; // Snare
            res.moduleNameRus = juce::String::fromUTF8("МАЛЫЙ");
            res.moduleNameEng = "SNARE";
            return res;
        }

        // 4. HI-HAT
        if (containsSub(s, "hi-hat") || containsSub(s, "hihat") || containsSub(s, "hi hat")
            || containsSub(s, "hat") || containsToken(s, "hh")
            || containsSub(s, juce::String::fromUTF8("хэт")) || containsSub(s, juce::String::fromUTF8("хет"))
            || containsSub(s, juce::String::fromUTF8("хай-хэт")) || containsSub(s, juce::String::fromUTF8("хайхэт"))
            || containsSub(s, juce::String::fromUTF8("хай хэт")))
        {
            res.matched = true;
            res.targetSlot = 3; // HiHat
            res.moduleNameRus = juce::String::fromUTF8("ХЭТ");
            res.moduleNameEng = "HI-HAT";
            return res;
        }

        // 5. TOMS
        if (containsSub(s, "tom") || containsSub(s, "rack") || containsSub(s, "floor")
            || containsSub(s, juce::String::fromUTF8("том")) || containsSub(s, juce::String::fromUTF8("напольн"))
            || containsSub(s, juce::String::fromUTF8("альт")))
        {
            res.matched = true;
            res.targetSlot = 2; // Toms
            res.moduleNameRus = juce::String::fromUTF8("ТОМЫ");
            res.moduleNameEng = "TOMS";
            return res;
        }

        // 6. ROOM
        if (containsSub(s, "room") || containsSub(s, "amb") || containsSub(s, "ambient") || containsSub(s, "hall")
            || containsSub(s, juce::String::fromUTF8("рум")) || containsSub(s, juce::String::fromUTF8("комната"))
            || containsSub(s, juce::String::fromUTF8("зал")) || containsSub(s, juce::String::fromUTF8("эмбиенс")))
        {
            res.matched = true;
            res.targetSlot = 5; // Room
            res.moduleNameRus = juce::String::fromUTF8("РУМ");
            res.moduleNameEng = "ROOM";
            return res;
        }

        // 7. OVERHEADS & SPECIFIC CYMBALS
        bool isCrashL = containsSub(s, "crash l") || containsSub(s, "crash_l") || containsSub(s, "crash-l")
                     || containsSub(s, "left crash") || containsSub(s, "crash left") || containsSub(s, "crash 1") || containsSub(s, "crash1")
                     || containsSub(s, juce::String::fromUTF8("крэш л")) || containsSub(s, juce::String::fromUTF8("креш л"))
                     || containsSub(s, juce::String::fromUTF8("крэш 1")) || containsSub(s, juce::String::fromUTF8("креш 1"));

        bool isCrashR = containsSub(s, "crash r") || containsSub(s, "crash_r") || containsSub(s, "crash-r")
                     || containsSub(s, "right crash") || containsSub(s, "crash right") || containsSub(s, "crash 2") || containsSub(s, "crash2")
                     || containsSub(s, juce::String::fromUTF8("крэш п")) || containsSub(s, juce::String::fromUTF8("креш п"))
                     || containsSub(s, juce::String::fromUTF8("крэш r")) || containsSub(s, juce::String::fromUTF8("креш r"))
                     || containsSub(s, juce::String::fromUTF8("крэш 2")) || containsSub(s, juce::String::fromUTF8("креш 2"));

        bool isRide = containsSub(s, "ride") || containsSub(s, juce::String::fromUTF8("райд"));

        bool isChinaSplash = containsSub(s, "china") || containsSub(s, "splash")
                          || containsSub(s, juce::String::fromUTF8("чайна")) || containsSub(s, juce::String::fromUTF8("сплэш"))
                          || containsSub(s, juce::String::fromUTF8("сплеш"));

        bool isGeneralOver = containsToken(s, "oh") || containsSub(s, "over") || containsSub(s, "overhead")
                          || containsSub(s, "cymb") || containsSub(s, "cymbal") || containsSub(s, "crash")
                          || containsSub(s, juce::String::fromUTF8("оверхед")) || containsSub(s, juce::String::fromUTF8("овер"))
                          || containsSub(s, juce::String::fromUTF8("железо")) || containsSub(s, juce::String::fromUTF8("тарелк"))
                          || containsSub(s, juce::String::fromUTF8("крэш")) || containsSub(s, juce::String::fromUTF8("креш"));

        if (isCrashL)
        {
            res.matched = true;
            res.targetSlot = 4; // Overheads
            res.targetCymbal = 1; // CRASH L
            res.moduleNameRus = juce::String::fromUTF8("ОВЕРХЕДЫ (КРЭШ Л)");
            res.moduleNameEng = "OVERHEADS (CRASH L)";
            return res;
        }
        if (isCrashR)
        {
            res.matched = true;
            res.targetSlot = 4; // Overheads
            res.targetCymbal = 2; // CRASH R
            res.moduleNameRus = juce::String::fromUTF8("ОВЕРХЕДЫ (КРЭШ П)");
            res.moduleNameEng = "OVERHEADS (CRASH R)";
            return res;
        }
        if (isRide)
        {
            res.matched = true;
            res.targetSlot = 4; // Overheads
            res.targetCymbal = 3; // RIDE
            res.moduleNameRus = juce::String::fromUTF8("ОВЕРХЕДЫ (РАЙД)");
            res.moduleNameEng = "OVERHEADS (RIDE)";
            return res;
        }
        if (isChinaSplash)
        {
            res.matched = true;
            res.targetSlot = 4; // Overheads
            res.targetCymbal = 4; // CHINA / SPLASH
            res.moduleNameRus = juce::String::fromUTF8("ОВЕРХЕДЫ (ЧАЙНА / СПЛЭШ)");
            res.moduleNameEng = "OVERHEADS (CHINA / SPLASH)";
            return res;
        }
        if (isGeneralOver)
        {
            res.matched = true;
            res.targetSlot = 4; // Overheads
            res.targetCymbal = 0; // ALL CYMBALS
            res.moduleNameRus = juce::String::fromUTF8("ОВЕРХЕДЫ");
            res.moduleNameEng = "OVERHEADS";
            return res;
        }

        return res;
    }

    //==============================================================================
    // GuitarFIX Parser
    //==============================================================================
    static GuitarRoutingResult detectGuitarMode(const juce::String& rawName) noexcept
    {
        GuitarRoutingResult res;
        if (isGenericDawTrackName(rawName))
            return res;

        juce::String s = rawName.toLowerCase().trim();

        // 1. AC BUS (FIRST!)
        if (containsSub(s, "ac bus") || containsSub(s, "acbus") || containsSub(s, "acoustic bus")
            || containsSub(s, juce::String::fromUTF8("шина акуст")) || containsSub(s, juce::String::fromUTF8("акуст шина"))
            || containsSub(s, juce::String::fromUTF8("акустика шина")))
        {
            res.matched = true;
            res.targetMode = 6; // AcBus
            res.moduleNameRus = juce::String::fromUTF8("ШИНА АКУСТИКИ");
            res.moduleNameEng = "AC BUS";
            return res;
        }

        // 2. DIST BUS (SECOND!)
        if (containsSub(s, "dist bus") || containsSub(s, "distbus") || containsSub(s, "gtr bus")
            || containsSub(s, "guitar bus") || containsSub(s, "rhy bus")
            || containsSub(s, juce::String::fromUTF8("шина гитар")) || containsSub(s, juce::String::fromUTF8("гитарная шина"))
            || containsSub(s, juce::String::fromUTF8("гитары шина")) || containsSub(s, juce::String::fromUTF8("группа гитар")))
        {
            res.matched = true;
            res.targetMode = 7; // DistBus
            res.moduleNameRus = juce::String::fromUTF8("ШИНА ДИСТОРШН");
            res.moduleNameEng = "DIST BUS";
            return res;
        }

        // 3. BASS
        if (containsSub(s, "bass") || containsSub(s, "bas")
            || containsSub(s, juce::String::fromUTF8("бас")) || containsSub(s, juce::String::fromUTF8("басс"))
            || containsSub(s, juce::String::fromUTF8("басуха")))
        {
            res.matched = true;
            res.targetMode = 0; // Bass
            res.moduleNameRus = juce::String::fromUTF8("БАС-ГИТАРА");
            res.moduleNameEng = "BASS";
            return res;
        }

        // 4. AC GTR
        if (containsSub(s, "acoust") || containsSub(s, "nylon") || containsSub(s, "ac gtr")
            || containsSub(s, "ac_") || containsSub(s, "ac-")
            || containsSub(s, juce::String::fromUTF8("акуст")) || containsSub(s, juce::String::fromUTF8("нейлон"))
            || containsSub(s, juce::String::fromUTF8("чёс")) || containsSub(s, juce::String::fromUTF8("чес")))
        {
            res.matched = true;
            res.targetMode = 1; // AcGtr
            res.moduleNameRus = juce::String::fromUTF8("АКУСТИЧЕСКАЯ ГИТАРА");
            res.moduleNameEng = "AC GTR";
            return res;
        }

        // 5. LEAD DIST / LEAD CLEAN (BEFORE RHY DIST!)
        bool hasLeadWord = containsSub(s, "lead") || containsSub(s, "solo")
                        || containsSub(s, juce::String::fromUTF8("соло")) || containsSub(s, juce::String::fromUTF8("лид"));

        bool hasCleanWord = containsSub(s, "clean") || containsSub(s, "crunch") || containsToken(s, "arp")
                         || containsSub(s, juce::String::fromUTF8("чист")) || containsSub(s, juce::String::fromUTF8("клин"))
                         || containsSub(s, juce::String::fromUTF8("кранч")) || containsSub(s, juce::String::fromUTF8("перебор"))
                         || containsSub(s, juce::String::fromUTF8("арпедж"));

        if (hasLeadWord)
        {
            if (hasCleanWord)
            {
                res.matched = true;
                res.targetMode = 4; // LeadCleanCrunch
                res.moduleNameRus = juce::String::fromUTF8("ЛИД КЛИР / КРАНЧ");
                res.moduleNameEng = "LEAD CLEAN / CRUNCH";
                return res;
            }
            else
            {
                res.matched = true;
                res.targetMode = 5; // LeadDist
                res.moduleNameRus = juce::String::fromUTF8("ЛИД ДИСТОРШН");
                res.moduleNameEng = "LEAD DIST";
                return res;
            }
        }

        // 6. CLEAN / CRUNCH
        if (hasCleanWord)
        {
            res.matched = true;
            res.targetMode = 3; // CleanCrunch
            res.moduleNameRus = juce::String::fromUTF8("ЧИСТЫЙ / КРАНЧ");
            res.moduleNameEng = "CLEAN / CRUNCH";
            return res;
        }

        // 7. RHY DIST
        if (containsSub(s, "rhy") || containsSub(s, "rhythm") || containsSub(s, "dist")
            || containsSub(s, "heavy") || containsSub(s, "metal") || containsSub(s, "drive")
            || containsToken(s, "gtr") || containsSub(s, "guitar")
            || containsSub(s, juce::String::fromUTF8("ритм")) || containsSub(s, juce::String::fromUTF8("дист"))
            || containsSub(s, juce::String::fromUTF8("перегруз")) || containsSub(s, juce::String::fromUTF8("гитар"))
            || containsSub(s, juce::String::fromUTF8("рифф")) || containsSub(s, juce::String::fromUTF8("тяж")))
        {
            res.matched = true;
            res.targetMode = 2; // RhyDist
            res.moduleNameRus = juce::String::fromUTF8("РИТМ ДИСТОРШН");
            res.moduleNameEng = "RHY DIST";
            return res;
        }

        return res;
    }

    //==============================================================================
    // VocalFIX Parser
    //==============================================================================
    static VocalRoutingResult detectVocalMode(const juce::String& rawName) noexcept
    {
        VocalRoutingResult res;
        if (isGenericDawTrackName(rawName))
            return res;

        juce::String s = rawName.toLowerCase().trim();

        // 1. BACKING / HARMONY (FIRST!)
        if (containsSub(s, "back") || containsSub(s, "bgv") || containsToken(s, "bv")
            || containsSub(s, "harm") || containsSub(s, "choir") || containsSub(s, "double")
            || containsToken(s, "dbl") || containsSub(s, "adlib")
            || containsSub(s, juce::String::fromUTF8("бэк")) || containsSub(s, juce::String::fromUTF8("бек"))
            || containsSub(s, juce::String::fromUTF8("подпев")) || containsSub(s, juce::String::fromUTF8("гармон"))
            || containsSub(s, juce::String::fromUTF8("хор")) || containsSub(s, juce::String::fromUTF8("дабл"))
            || containsSub(s, juce::String::fromUTF8("пачка")))
        {
            res.matched = true;
            res.targetMode = 2; // Backing
            res.moduleNameRus = juce::String::fromUTF8("БЭК-ВОКАЛ / ГАРМОНИИ");
            res.moduleNameEng = "BACKING / HARMONY";
            return res;
        }

        // 2. AGGRESSIVE
        if (containsSub(s, "scream") || containsSub(s, "growl") || containsSub(s, "shout")
            || containsSub(s, "aggr") || containsSub(s, "extreme") || containsSub(s, "fry")
            || containsSub(s, "false") || containsSub(s, "harsh")
            || containsSub(s, juce::String::fromUTF8("скрим")) || containsSub(s, juce::String::fromUTF8("гроул"))
            || containsSub(s, juce::String::fromUTF8("крик")) || containsSub(s, juce::String::fromUTF8("ор"))
            || containsSub(s, juce::String::fromUTF8("агресс")) || containsSub(s, juce::String::fromUTF8("экстрим"))
            || containsSub(s, juce::String::fromUTF8("харш")))
        {
            res.matched = true;
            res.targetMode = 0; // Aggressive
            res.moduleNameRus = juce::String::fromUTF8("АГРЕССИВНЫЙ ВОКАЛ");
            res.moduleNameEng = "AGGRESSIVE VOCAL";
            return res;
        }

        // 3. MELODIC
        if (containsSub(s, "lead") || containsSub(s, "main") || containsToken(s, "vox")
            || containsToken(s, "voc") || containsSub(s, "vocal") || containsSub(s, "sing")
            || containsSub(s, "melod")
            || containsSub(s, juce::String::fromUTF8("вокал")) || containsSub(s, juce::String::fromUTF8("голос"))
            || containsSub(s, juce::String::fromUTF8("основн")) || containsSub(s, juce::String::fromUTF8("соло")))
        {
            res.matched = true;
            res.targetMode = 1; // Melodic
            res.moduleNameRus = juce::String::fromUTF8("МЕЛОДИЧНЫЙ ВОКАЛ");
            res.moduleNameEng = "MELODIC VOCAL";
            return res;
        }

        return res;
    }

    //==============================================================================
    // OthersFIX Parser
    //==============================================================================
    static OthersRoutingResult detectOthersPreset(const juce::String& rawName) noexcept
    {
        OthersRoutingResult res;
        if (isGenericDawTrackName(rawName))
            return res;

        juce::String s = rawName.toLowerCase().trim();

        // 1. PIANO
        if (containsSub(s, "piano") || containsToken(s, "pno") || containsSub(s, "grand")
            || containsSub(s, "upright") || containsSub(s, "rhodes") || containsSub(s, "wurli")
            || containsToken(s, "keys")
            || containsSub(s, juce::String::fromUTF8("пиан")) || containsSub(s, juce::String::fromUTF8("рояль"))
            || containsSub(s, juce::String::fromUTF8("фортепиан")) || containsSub(s, juce::String::fromUTF8("клавиш"))
            || containsSub(s, juce::String::fromUTF8("родес")))
        {
            res.matched = true;
            res.targetPreset = 0; // Piano
            res.moduleNameRus = juce::String::fromUTF8("ФОРТЕПИАНО");
            res.moduleNameEng = "PIANO";
            return res;
        }

        // 2. ORGAN
        if (containsSub(s, "organ") || containsSub(s, "hammond") || containsToken(s, "b3")
            || containsSub(s, juce::String::fromUTF8("орган")) || containsSub(s, juce::String::fromUTF8("хаммонд")))
        {
            res.matched = true;
            res.targetPreset = 1; // Organ
            res.moduleNameRus = juce::String::fromUTF8("ОРГАН");
            res.moduleNameEng = "ORGAN";
            return res;
        }

        // 3. STRINGS
        if (containsSub(s, "string") || containsToken(s, "str") || containsSub(s, "violin")
            || containsSub(s, "cello") || containsSub(s, "viola") || containsSub(s, "orch")
            || containsSub(s, juce::String::fromUTF8("струн")) || containsSub(s, juce::String::fromUTF8("скрипк"))
            || containsSub(s, juce::String::fromUTF8("виолончел")) || containsSub(s, juce::String::fromUTF8("оркестр")))
        {
            res.matched = true;
            res.targetPreset = 2; // Strings
            res.moduleNameRus = juce::String::fromUTF8("СТРУННЫЕ / ОРКЕСТР");
            res.moduleNameEng = "STRINGS / ORCHESTRA";
            return res;
        }

        // 4. SYNTH LEAD (BEFORE SYNTH PAD!)
        if (containsSub(s, "lead") || containsToken(s, "arp") || containsSub(s, "pluck")
            || containsSub(s, juce::String::fromUTF8("лид")) || containsSub(s, juce::String::fromUTF8("арп"))
            || containsSub(s, juce::String::fromUTF8("плак")) || containsSub(s, juce::String::fromUTF8("соло синт")))
        {
            res.matched = true;
            res.targetPreset = 4; // Synth Lead (Index 4!)
            res.moduleNameRus = juce::String::fromUTF8("СИНТ ЛИД");
            res.moduleNameEng = "SYNTH LEAD";
            return res;
        }

        // 5. SYNTH PAD
        if (containsSub(s, "pad") || containsSub(s, "synth") || containsSub(s, "atmos")
            || containsSub(s, "drone") || containsSub(s, "texture")
            || containsSub(s, juce::String::fromUTF8("пэд")) || containsSub(s, juce::String::fromUTF8("пед"))
            || containsSub(s, juce::String::fromUTF8("синт")) || containsSub(s, juce::String::fromUTF8("подложк"))
            || containsSub(s, juce::String::fromUTF8("атмосф")))
        {
            res.matched = true;
            res.targetPreset = 3; // Synth Pad (Index 3!)
            res.moduleNameRus = juce::String::fromUTF8("СИНТ ПЭД");
            res.moduleNameEng = "SYNTH PAD";
            return res;
        }

        return res;
    }
};

} // namespace AsanovSound
