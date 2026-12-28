#pragma once

// Round 197d (in-app AI assistant): its settings and the person's API keys.
//  - Settings: ai-assistant.json in the settings folder, written only when the person changes something in
//    Settings > AI assistant; kept out of Settings > Export (core/SettingsTransfer.h: an endpoint may be a private address).
//  - Keys: control/ai-assistant-secret.bin (the Remote API's owner-only folder; engine/RemoteFileSecurity.h): on Windows
//    encrypted for this Windows account with DPAPI (CryptProtectData), elsewhere a file only this account can read.
//    Never in a project, a log, a crash report or Settings > Export ("secret" in its name).

#include <juce_core/juce_core.h>

namespace lynx::ai
{
struct Settings
{
    juce::String provider = "anthropic";        // "anthropic" or "openai"
    juce::String model = "claude-opus-5-6";     // Anthropic model id
    juce::String openAiEndpoint;                // OpenAI-compatible: base URL (".../v1")
    juce::String openAiModel;                   // OpenAI-compatible: model name
    juce::int64 tokenCap = 2000000;             // per session (input + cache write + cache read + output)
    bool capOn = true;
    bool fallbacks = true;                      // Anthropic's server-side fallback after a refusal
};

Settings loadSettings(); // (kept after the first read; saveSettings updates it)
bool saveSettings (const Settings&);
juce::File settingsFile();

// the key for a provider ("anthropic" / "openai"), empty when none
juce::String loadKey (const juce::String& provider);
// stores (or with an empty key removes) a provider's key; false + error when it could not be written
bool storeKey (const juce::String& provider, const juce::String& key, juce::String& error);
bool hasKey (const juce::String& provider);
// hasKey, read once and kept until storeKey / forgetKeyCache (the panel asks many times a second); message thread
bool hasKeyCached (const juce::String& provider);
void forgetKeyCache();
juce::File secretFile();

// The Anthropic models offered in Settings (verified ids, 28 Dec 2026)
struct ModelChoice
{
    const char* id;
    const char* label;
};
const std::vector<ModelChoice>& anthropicModels();

// A dollar estimate for a model's usage, from Anthropic's published prices read on pricesDate (USD per million tokens);
// -1 for a model without a price here
double estimateDollars (const juce::String& model, juce::int64 input, juce::int64 cacheWrite, juce::int64 cacheRead, juce::int64 output);
extern const char* const pricesDate;

// The Anthropic base URL: https://api.anthropic.com, or LYNX_AI_BASE_URL with LYNX_TEST_MODE=1 (tests' fake server)
juce::String anthropicBaseUrl();
// Whether an OpenAI-compatible endpoint is allowed: https, or http only to this computer (localhost / 127.0.0.1 / ::1)
bool endpointAllowed (const juce::String& url);
} // namespace lynx::ai
