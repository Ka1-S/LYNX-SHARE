#include "engine/AiSettings.h"

#include "engine/RemoteFileSecurity.h"
#include "engine/SafeJson.h"
#include "engine/SafeWrite.h"
#include "platform/Paths.h"

#include <map>
#include <mutex>
#include <optional>

#if JUCE_WINDOWS
 #include <wincrypt.h>
 #include <dpapi.h>
#endif

namespace lynx::ai
{
const char* const pricesDate = "2026-12-28";

juce::File settingsFile() { return platform::settingsFile ("ai-assistant.json"); }
juce::File secretFile() { return platform::settingsFile ("control/ai-assistant-secret.bin"); }

namespace
{
std::mutex settingsLock;
std::optional<Settings> settingsCache;
std::map<juce::String, bool> keyCache;

Settings readSettings()
{
    Settings s;
    const auto file = settingsFile();
    if (! file.existsAsFile() || file.getSize() > 65536)
        return s;
    const auto json = safejson::parse (file.loadFileAsString());
    if (! json.isObject())
        return s;
    const auto text = [&json] (const char* key, juce::String& out, int max) {
        if (json[key].isString())
            out = json[key].toString().substring (0, max);
    };
    text ("provider", s.provider, 16);
    if (s.provider != "anthropic" && s.provider != "openai")
        s.provider = "anthropic";
    text ("model", s.model, 128);
    text ("openAiEndpoint", s.openAiEndpoint, 512);
    text ("openAiModel", s.openAiModel, 128);
    if (json.hasProperty ("tokenCap"))
        s.tokenCap = juce::jlimit<juce::int64> (10000, 1000000000, (juce::int64) json["tokenCap"]);
    if (json.hasProperty ("capOn"))
        s.capOn = (bool) json["capOn"];
    if (json.hasProperty ("fallbacks"))
        s.fallbacks = (bool) json["fallbacks"];
    if (s.model.isEmpty())
        s.model = "claude-opus-5-6";
    return s;
}
} // namespace

Settings loadSettings()
{
    const std::lock_guard<std::mutex> g (settingsLock);
    if (! settingsCache)
        settingsCache = readSettings();
    return *settingsCache;
}

bool saveSettings (const Settings& s)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("provider", s.provider);
    o->setProperty ("model", s.model);
    o->setProperty ("openAiEndpoint", s.openAiEndpoint);
    o->setProperty ("openAiModel", s.openAiModel);
    o->setProperty ("tokenCap", s.tokenCap);
    o->setProperty ("capOn", s.capOn);
    o->setProperty ("fallbacks", s.fallbacks);
    {
        const std::lock_guard<std::mutex> g (settingsLock);
        settingsCache = s;
    }
    juce::String error;
    return safewrite::writeText (settingsFile(), juce::JSON::toString (juce::var (o), false), error);
}

namespace
{
constexpr const char* tagProtected = "dpapi1:";
constexpr const char* tagPlain = "plain1:";

#if JUCE_WINDOWS
const char entropyText[] = "LYNX SHARE AI assistant key";
bool protect (const juce::MemoryBlock& in, juce::MemoryBlock& out)
{
    DATA_BLOB input { (DWORD) in.getSize(), (BYTE*) in.getData() }, entropy { (DWORD) sizeof (entropyText), (BYTE*) entropyText }, output {};
    if (! CryptProtectData (&input, L"LYNX SHARE", &entropy, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &output))
        return false;
    out.replaceAll (output.pbData, output.cbData);
    SecureZeroMemory (output.pbData, output.cbData);
    LocalFree (output.pbData);
    return true;
}
bool unprotect (const juce::MemoryBlock& in, juce::MemoryBlock& out)
{
    DATA_BLOB input { (DWORD) in.getSize(), (BYTE*) in.getData() }, entropy { (DWORD) sizeof (entropyText), (BYTE*) entropyText }, output {};
    if (! CryptUnprotectData (&input, nullptr, &entropy, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &output))
        return false;
    out.replaceAll (output.pbData, output.cbData);
    SecureZeroMemory (output.pbData, output.cbData);
    LocalFree (output.pbData);
    return true;
}
#endif

// all keys: {"anthropic": "...", "openai": "..."}; void when there is no (readable, private) file
juce::var loadAll()
{
    const auto file = secretFile();
    if (! file.existsAsFile() || file.getSize() > 65536)
        return {};
    try
    {
        remote_files::checkPrivateFile (file);
    }
    catch (...)
    {
        return {}; // (not private: not used)
    }
    const auto text = file.loadFileAsString().trim();
    juce::MemoryBlock blob;
    juce::String json;
    if (text.startsWith (tagProtected))
    {
#if JUCE_WINDOWS
        juce::MemoryBlock plain;
        if (! blob.fromBase64Encoding (text.fromFirstOccurrenceOf (tagProtected, false, false)) || ! unprotect (blob, plain))
            return {};
        json = plain.toString();
#else
        return {};
#endif
    }
    else if (text.startsWith (tagPlain))
    {
        if (! blob.fromBase64Encoding (text.fromFirstOccurrenceOf (tagPlain, false, false)))
            return {};
        json = blob.toString();
    }
    const auto all = safejson::parse (json);
    return all.isObject() ? all : juce::var();
}
} // namespace

juce::String loadKey (const juce::String& provider)
{
    const auto all = loadAll();
    return all[juce::Identifier (provider)].toString().substring (0, 4096);
}

bool hasKey (const juce::String& provider) { return loadKey (provider).isNotEmpty(); }

bool hasKeyCached (const juce::String& provider)
{
    const auto found = keyCache.find (provider);
    if (found != keyCache.end())
        return found->second;
    return keyCache[provider] = hasKey (provider);
}

void forgetKeyCache() { keyCache.clear(); }

bool storeKey (const juce::String& provider, const juce::String& key, juce::String& error)
{
    keyCache.clear();
    auto all = loadAll();
    if (! all.isObject())
        all = juce::var (new juce::DynamicObject());
    if (key.trim().isEmpty())
        all.getDynamicObject()->removeProperty (juce::Identifier (provider));
    else
        all.getDynamicObject()->setProperty (juce::Identifier (provider), key.trim());
    const auto file = secretFile();
    if (all.getDynamicObject()->getProperties().isEmpty())
    {
        if (file.exists() && ! file.deleteFile())
        {
            error = "could not remove " + file.getFullPathName();
            return false;
        }
        return true;
    }
    const auto json = juce::JSON::toString (all, true);
    juce::MemoryBlock plain (json.toRawUTF8(), json.getNumBytesAsUTF8());
    juce::String text;
#if JUCE_WINDOWS
    juce::MemoryBlock sealed;
    if (! protect (plain, sealed))
    {
        error = "Windows could not encrypt the key (DPAPI)";
        return false;
    }
    text = juce::String (tagProtected) + sealed.toBase64Encoding();
#else
    text = juce::String (tagPlain) + plain.toBase64Encoding();
#endif
    plain.fillWith (0);
    try
    {
        remote_files::writeDiscovery (file, text);
    }
    catch (const std::exception& e)
    {
        error = e.what();
        return false;
    }
    return true;
}

const std::vector<ModelChoice>& anthropicModels()
{
    static const std::vector<ModelChoice> models { { "claude-opus-5-6", "Claude Opus 5.6" },
                                                   { "claude-sonnet-5-6", "Claude Sonnet 5.6" },
                                                   { "claude-haiku-5-5", "Claude Haiku 5.5" } };
    return models;
}

double estimateDollars (const juce::String& model, juce::int64 input, juce::int64 cacheWrite, juce::int64 cacheRead, juce::int64 output)
{
    // platform.claude.com/docs/en/about-claude/pricing, read 2026-12-28: base input, 5-minute cache write, cache hit, output
    struct Price { double in, write, read, out; };
    Price p {};
    if (model == "claude-opus-5-6") p = { 4.0, 5.0, 0.20, 20.0 };
    else if (model == "claude-sonnet-5-6") p = { 2.0, 2.50, 0.10, 10.0 };
    else if (model == "claude-haiku-5-5")
        p = input + cacheWrite + cacheRead > 100000 ? Price { 0.50, 0.625, 0.05, 2.50 } : Price { 0.10, 0.125, 0.01, 0.50 }; // (prompts over 100,000 tokens)
    else
        return -1.0;
    return ((double) input * p.in + (double) cacheWrite * p.write + (double) cacheRead * p.read + (double) output * p.out) / 1.0e6;
}

juce::String anthropicBaseUrl()
{
    if (platform::testMode())
    {
        const auto over = juce::SystemStats::getEnvironmentVariable ("LYNX_AI_BASE_URL", {});
        if (over.startsWith ("http://127.0.0.1:") || over.startsWith ("http://localhost:"))
            return over.trimCharactersAtEnd ("/");
    }
    return "https://api.anthropic.com";
}

bool endpointAllowed (const juce::String& url)
{
    const juce::URL u (url);
    if (url.startsWithIgnoreCase ("https://") && u.getDomain().isNotEmpty())
        return true;
    if (url.startsWithIgnoreCase ("http://"))
    {
        const auto host = u.getDomain().toLowerCase();
        return host == "localhost" || host == "127.0.0.1" || host == "[::1]" || host == "::1";
    }
    return false;
}
} // namespace lynx::ai
