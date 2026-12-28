#include "core/ContextKey.h" // round 194t
#include <unordered_set>
#include "ui/I18n.h"
#include "ui/I18nEntry.h"
#include "engine/SafeText.h"
#include "engine/SafeWrite.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <memory>
#include <string>
#include <unordered_map>

#include "core/Inflate.h"
#include "core/KeyText.h"
#include "engine/PluginHost.h"
#include "ui/I18nData.h"
#include "ui/I18nEnglish.h"
#include "ui/I18nLocale.h"
#if LYNX_DOWNLOADER
 #include "ui/I18nDownloader.h" // round 190xa: the downloader's texts, in its own tables (absent from builds without it)
#endif

namespace lynx
{
namespace
{
juce::String& currentId()
{
    static juce::String id { "en" };
    return id;
}

juce::File settingsFile()
{
    return PluginHost::settingsFolder().getChildFile ("language.txt");
}

bool isKnown (const juce::String& id)
{
    for (const auto& l : i18n::languages())
        if (id == l.id)
            return true;
    return false;
}

// Round 190ri (paint gate): juce::LocalisedStrings finds a key by a linear search through its table, on every tr() — some
// in paint code. The current table's keys in a hash map (the same keys, the same texts: LocalisedStrings is made with
// case-sensitive keys and keeps the last of a repeated key, as the map is filled from it); juce::translate itself still
// has the table for any direct caller.
struct StringHash
{
    std::size_t operator() (const juce::String& s) const noexcept { return s.hash(); }
};
using TextMap = std::unordered_map<juce::String, juce::String, StringHash>;

std::atomic<unsigned>& textGeneration() // (bumped when the language's texts change: the per-thread caches start again)
{
    static std::atomic<unsigned> generation { 0 };
    return generation;
}

std::shared_ptr<const TextMap>& textMapSlot()
{
    static std::shared_ptr<const TextMap> map;
    return map;
}

std::shared_ptr<const TextMap> textMap()
{
    return std::atomic_load (&textMapSlot());
}

// Issue #393 (round 190uv): the key names of a text for the platform (macOS: ⌘ / ⌥ / Apple's chords; core/KeyText.h). Only
// texts whose English names a modifier change; Windows and Linux keep the text as written.
juce::String withPlatformKeys (const juce::String& english, const juce::String& shown)
{
    if (keytext::displayOs() != modmap::Os::mac || ! (english.contains ("Ctrl") || english.contains ("Alt") || english.contains ("Shift+")))
        return shown;
    return lynx::utf8text::toJuce (keytext::platformText (english.toStdString(), shown.toStdString(), modmap::Os::mac));
}

juce::String translated (const juce::String& english)
{
    if (const auto map = textMap())
    {
        const auto it = map->find (english);
        return withPlatformKeys (english, it != map->end() ? it->second : english);
    }
    return withPlatformKeys (english, english); // (no table: English as written)
}
} // namespace

juce::String tr (const juce::String& english)
{
    return translated (english);
}

std::optional<juce::String> trEntry (const juce::String& english)
{
    if (const auto map = textMap())
        if (const auto it = map->find (english); it != map->end())
            return withPlatformKeys (english, it->second);
    return std::nullopt;
}

// Round 194t (core/ContextKey.h): LYNX's own context keys, the "@..." keys of the reference table (pt-BR holds every key
// the code marks for translation); read once, on the first untranslated "@" key
static bool ownContextKey (std::string_view key)
{
    static const std::unordered_set<std::string> keys = [] {
        std::unordered_set<std::string> found;
        const auto text = i18n::tableText ("pt-BR");
        juce::StringArray lines;
        lines.addLines (text);
        for (const auto& line : lines)
            if (line.startsWith ("\"@"))
                found.insert (line.substring (1).upToFirstOccurrenceOf ("\" = \"", false, false).toStdString());
        return found;
    }();
    return keys.count (std::string (key)) > 0;
}

juce::String tr (const char* englishUtf8)
{
    // Nearly every call passes a string literal: its text, per thread, by its address (checked against a copy of the key,
    // so a reused buffer cannot give another text), without the UTF-8 conversion and the lookup of every call
    struct Cache
    {
        unsigned generation = ~0u;
        std::unordered_map<const char*, std::pair<std::string, juce::String>> texts;
    };
    if (englishUtf8 == nullptr) // (some callers pass a null text: an empty one, as juce::String::fromUTF8 gave)
        return {};
    thread_local Cache cache;
    const auto generation = textGeneration().load (std::memory_order_acquire);
    if (cache.generation != generation || cache.texts.size() > 60000)
    {
        cache.texts.clear();
        cache.generation = generation;
    }
    if (const auto it = cache.texts.find (englishUtf8); it != cache.texts.end() && std::strcmp (it->second.first.c_str(), englishUtf8) == 0)
        return it->second.second;
    auto text = translated (juce::String::fromUTF8 (englishUtf8));
    // QUEUE-0.1.37 Q46b (round 194t): one of LYNX's own context keys ("@gain: Trim") untranslated shows its text without the
    // context, as trc() does (a layout caption reaches here through tr() too); a name from outside that merely looks like
    // one ("@home: mix") shows as written (core/ContextKey.h)
    if (englishUtf8[0] == '@' && text == juce::String::fromUTF8 (englishUtf8))
        text = juce::String::fromUTF8 (contextkey::shownUntranslated (englishUtf8, ownContextKey).c_str());
    cache.texts.insert_or_assign (englishUtf8, std::pair<std::string, juce::String> { std::string (englishUtf8), text });
    return text;
}

juce::String trc (const char* contextAndEnglishUtf8)
{
    const auto key = juce::String::fromUTF8 (contextAndEnglishUtf8);
    const auto text = translated (key);
    if (text != key || ! key.startsWithChar ('@'))
        return text;
    return key.fromFirstOccurrenceOf (": ", false, false);
}

juce::String tr (const char* englishUtf8, std::initializer_list<juce::String> args)
{
    auto text = tr (englishUtf8);
    int i = 0;
    for (const auto& a : args)
        text = text.replace ("{" + juce::String (i++) + "}", a);
    return text;
}

juce::String trKeys (const char* englishUtf8, std::initializer_list<juce::String> keyTexts)
{
    std::vector<std::string> list;
    for (const auto& k : keyTexts)
        list.push_back (k.toStdString());
    return lynx::utf8text::toJuce (keytext::fillKeys (tr (englishUtf8).toStdString(), list));
}

namespace i18n
{
const std::vector<Language>& languages()
{
    // English first, then alphabetical by English name; each language in its own name (UTF-8)
    static const std::vector<Language> list {
        { "en", "English" },
        { "zh-Hans", "\xe7\xae\x80\xe4\xbd\x93\xe4\xb8\xad\xe6\x96\x87" },             // 简体中文
        { "zh-Hant", "\xe7\xb9\x81\xe9\xab\x94\xe4\xb8\xad\xe6\x96\x87" },             // 繁體中文
        { "nl", "Nederlands" },
        { "fr", "Fran\xc3\xa7" "ais" },
        { "de", "Deutsch" },
        { "id", "Bahasa Indonesia" },
        { "it", "Italiano" },
        { "ja", "\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e" },                                 // 日本語
        { "ko", "\xed\x95\x9c\xea\xb5\xad\xec\x96\xb4" },                                 // 한국어
        { "pl", "Polski" },
        { "pt-BR", "Portugu\xc3\xaas (Brasil)" },
        { "ru", "\xd0\xa0\xd1\x83\xd1\x81\xd1\x81\xd0\xba\xd0\xb8\xd0\xb9" },        // Русский
        { "es", "Espa\xc3\xb1ol" },
        { "tr", "T\xc3\xbcrk\xc3\xa7" "e" },
    };
    // only the languages whose table is embedded (a table lands together with its entry)
    static const std::vector<Language> available = [] {
        std::vector<Language> out;
        for (const auto& l : list)
            if (juce::String (l.id) == "en" || hasTable (l.id))
                out.push_back (l);
        return out;
    }();
    return available;
}

bool isNewTranslation (const juce::String& id)
{
    return id != "en" && id != "pt-BR";
}

juce::String fromLocale (const juce::String& localeName)
{
    std::vector<std::string> ids;
    for (const auto& l : languages())
        ids.emplace_back (l.id);
    return juce::String (languageForLocale (localeName.toStdString(), ids));
}

juce::String osDefault()
{
    // Windows: the display language ("de-DE", "zh-TW"); macOS: the first preferred language ("zh-Hans-CN");
    // Linux: LANGUAGE / LC_ALL / LC_MESSAGES / LANG ("ja_JP.UTF-8")
   #if JUCE_LINUX || JUCE_BSD
    for (const char* var : { "LANGUAGE", "LC_ALL", "LC_MESSAGES", "LANG" })
        if (const auto value = juce::SystemStats::getEnvironmentVariable (var, {}); value.isNotEmpty() && value != "C" && value != "POSIX")
        {
            // LANGUAGE may be a list ("de:en"): its first entry
            const auto id = fromLocale (value);
            return id.isNotEmpty() ? id : juce::String ("en");
        }
   #endif
    for (const auto& name : { juce::SystemStats::getDisplayLanguage(),
                              juce::SystemStats::getUserLanguage() + "-" + juce::SystemStats::getUserRegion() })
        if (const auto id = fromLocale (name); id.isNotEmpty())
            return id;
    return "en";
}

juce::String current()
{
    return currentId();
}

juce::String saved()
{
    const auto id = safewrite::loadTextLatest (settingsFile()).trim();
    return isKnown (id) ? id : juce::String ("en");
}

void save (const juce::String& id)
{
    if (isKnown (id))
        safewrite::saveSetting (settingsFile(), id);
}

bool hasTable (const juce::String& id)
{
    for (const auto& t : data::tables)
        if (id == t.id)
            return true;
    return false;
}

juce::String tableText (const juce::String& id)
{
    for (const auto& t : data::tables)
        if (id == t.id)
            if (const auto text = inflateZlib (t.zlib, t.zlibSize, false, t.textSize + 16); text && text->size() == t.textSize)
                return juce::String::fromUTF8 ((const char*) text->data(), (int) text->size());
    return {};
}

void initialise (const juce::StringArray& args)
{
    auto id = saved();
    const auto flag = args.indexOf ("--lang");

    if (flag >= 0 && isKnown (args[flag + 1].unquoted()))
        id = args[flag + 1].unquoted();
    else if (! safewrite::existsLatest (settingsFile()) && ! PluginHost::settingsFolder().getChildFile ("setup-done.txt").existsAsFile()
             && juce::SystemStats::getEnvironmentVariable ("LYNX_TEST_MODE", {}) != "1"
             && ! std::any_of (args.begin(), args.end(), [] (const juce::String& a) { return a.startsWith ("--"); }))
    {
        // the very first start of the app (no language chosen, setup wizard never finished): the OS language when
        // LYNX has it; the wizard's Language box starts there and the choice is kept
        id = osDefault();
        save (id);
    }

    apply (id);
}

void setKeyTextOs (modmap::Os os)
{
    keytext::setDisplayOs (os);
    textGeneration().fetch_add (1, std::memory_order_release); // (tr()'s caches start again)
}

void apply (const juce::String& id)
{
    currentId() = id;
    // English has no translation table; its display table (resources/i18n/en/display.txt) changes what a few keys show
    auto table = id == "en" ? juce::String::fromUTF8 (data::englishDisplay) : tableText (id);
   #if LYNX_DOWNLOADER
    // round 190xa: the downloader's own table joins the language's (resources/i18n/downloader/<id>.txt)
    if (id != "en")
        for (const auto& t : data::downloaderTables)
            if (id == t.id)
                if (const auto text = inflateZlib (t.zlib, t.zlibSize, false, t.textSize + 16); text && text->size() == t.textSize)
                    table << "\n" << juce::String::fromUTF8 ((const char*) text->data(), (int) text->size());
   #endif
    auto* strings = table.isEmpty() ? nullptr : new juce::LocalisedStrings (table, false);
    std::shared_ptr<const TextMap> map;
    if (strings != nullptr)
    {
        auto fresh = std::make_shared<TextMap>();
        const auto& pairs = strings->getMappings();
        fresh->reserve ((std::size_t) pairs.size());
        for (int i = 0; i < pairs.size(); ++i)
            (*fresh)[pairs.getAllKeys()[i]] = pairs.getAllValues()[i];
        map = std::move (fresh);
    }
    std::atomic_store (&textMapSlot(), map);
    textGeneration().fetch_add (1, std::memory_order_release);
    juce::LocalisedStrings::setCurrentMappings (strings);
}
// Round 190ss: the English key of a text shown in the current language (the current table read backwards; the first key
// when two translate alike). Built on first use and again after the language's texts changed. Message thread.
juce::String english (const juce::String& shown)
{
    static unsigned builtFor = ~0u;
    static std::unordered_map<juce::String, juce::String, StringHash> reverse;
    const auto generation = textGeneration().load (std::memory_order_acquire);
    if (builtFor != generation)
    {
        reverse.clear();
        if (const auto map = textMap())
            for (const auto& [key, value] : *map)
                if (value != key)
                {
                    reverse.emplace (value, key);
                    // (issue #393: on macOS a text naming keys is shown with the Mac's names)
                    if (const auto shown = withPlatformKeys (key, value); shown != value)
                        reverse.emplace (shown, key);
                }
        builtFor = generation;
    }
    const auto it = reverse.find (shown);
    return it != reverse.end() ? it->second : shown;
}
} // namespace i18n
} // namespace lynx
