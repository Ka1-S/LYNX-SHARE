// Round 197d: the AI assistant's pieces without a network: the server-sent-events framing, the error texts, and that
// Settings > Export never takes its files (core/SettingsTransfer.h). The user-like rows are tests/round/ai197d.sh.
#include "engine/AiProvider.h"
#include "core/SettingsTransfer.h"
#include <algorithm>
#include <cstdio>
#include <stdexcept>
#include <vector>

using namespace lynx;
namespace
{
int failures = 0;
void check (bool ok, const char* what)
{
    std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (! ok)
        ++failures;
}
} // namespace

int main()
{
    {
        ai::SseParser sse;
        std::vector<std::pair<juce::String, juce::String>> got;
        const auto take = [&got] (const juce::String& e, const juce::String& d) { got.push_back ({ e, d }); };
        const std::string stream = "event: message_start\r\ndata: {\"type\":\"message_start\"}\r\n\r\n: a comment\n\nevent: content_block_delta\ndata: {\"a\":\n"
                                   "data: 1}\n\nevent: ping\ndata: {\"type\": \"ping\"}\n\n";
        for (size_t i = 0; i < stream.size(); i += 7) // (pieces cut anywhere, as the network delivers them)
            sse.feed (stream.data() + i, std::min<size_t> (7, stream.size() - i), take);
        check (got.size() == 3, "three events (a comment is not one)");
        check (got.size() == 3 && got[0].first == "message_start" && got[0].second == "{\"type\":\"message_start\"}", "CRLF lines");
        check (got.size() == 3 && got[1].second == "{\"a\":\n1}", "two data lines join with a newline");
        check (got.size() == 3 && got[2].first == "ping", "the event name");
    }
    {
        juce::String type;
        const auto text = ai::describeHttpError (401, "{\"type\":\"error\",\"error\":{\"type\":\"authentication_error\",\"message\":\"invalid x-api-key\"}}", type);
        check (type == "authentication_error", "the error's type");
        check (text.contains ("refused (401)") && text.contains ("invalid x-api-key"), "401 says the key was refused, with the message");
        const auto busy = ai::describeHttpError (529, "{\"type\":\"error\",\"error\":{\"type\":\"overloaded_error\",\"message\":\"Overloaded\"}}", type);
        check (busy.contains ("529") && type == "overloaded_error", "529 overloaded");
        const auto openai = ai::describeHttpError (429, "{\"error\":{\"message\":\"Rate limit\",\"type\":\"requests\"}}", type);
        check (openai.contains ("429") && openai.contains ("Rate limit"), "an OpenAI-shaped error");
    }
    check (! settingstransfer::exportable ("ai-assistant.json", false), "Settings > Export leaves out ai-assistant.json");
    check (! settingstransfer::exportable ("ai-assistant-secret.bin", false), "... and ai-assistant-secret.bin");
    check (! settingstransfer::exportable ("control", true), "... and the control folder (the key file's folder)");
    std::printf ("%s\n", failures == 0 ? "aiassistant=OK" : "aiassistant=FAIL");
    return failures == 0 ? 0 : 1;
}
