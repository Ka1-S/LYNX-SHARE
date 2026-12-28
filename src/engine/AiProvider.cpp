#include "engine/AiProvider.h"

#include "engine/SafeJson.h"
#include "ui/I18n.h"

namespace lynx::ai
{
void SseParser::feed (const char* data, size_t size, const std::function<void (const juce::String&, const juce::String&)>& onEvent)
{
    pending.append (data, size);
    size_t start = 0;
    for (;;)
    {
        const auto end = pending.find ('\n', start);
        if (end == std::string::npos)
            break;
        auto line = pending.substr (start, end - start);
        start = end + 1;
        if (! line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.empty())
        {
            if (hasData)
                onEvent (event.isEmpty() ? juce::String ("message") : event, dataLines);
            event = {};
            dataLines = {};
            hasData = false;
            continue;
        }
        if (line[0] == ':')
            continue; // a comment
        const auto colon = line.find (':');
        const auto field = line.substr (0, colon);
        auto value = colon == std::string::npos ? std::string() : line.substr (colon + 1);
        if (! value.empty() && value[0] == ' ')
            value.erase (0, 1);
        if (field == "event")
            event = juce::String::fromUTF8 (value.c_str(), (int) value.size());
        else if (field == "data")
        {
            if (hasData)
                dataLines << "\n";
            dataLines << juce::String::fromUTF8 (value.c_str(), (int) value.size());
            hasData = true;
        }
    }
    pending.erase (0, start);
    if (pending.size() > (8u << 20))
        pending.clear(); // (a line of more than 8 MB is not an event stream)
}

juce::String describeHttpError (int status, const juce::String& body, juce::String& type)
{
    const auto json = safejson::parse (body);
    auto message = json["error"]["message"].toString();
    type = json["error"]["type"].toString();
    if (message.isEmpty() && json["error"].isString())
        message = json["error"].toString();
    if (message.isEmpty())
        message = body.substring (0, 200).trim();
    message = message.substring (0, 300);
    const auto with = [&message] (const juce::String& text) { return message.isEmpty() ? text : text + " " + message; };
    switch (status)
    {
        case 401: return with (tr ("The API key was refused (401). Check it in Settings > AI assistant."));
        case 402: return with (tr ("Your API account has a billing problem (402)."));
        case 403: return with (tr ("This API key may not do this (403)."));
        case 404: return with (tr ("Not found (404). Check the model name."));
        case 413: return tr ("The conversation is too large to send (413). Start a new conversation.");
        case 429: return with (tr ("Too many requests, or the account's usage limit was reached (429)."));
        case 400: return with (tr ("The request was refused (400)."));
        case 500: case 502: case 503: case 504: case 529:
            return with (tr ("The AI service is busy or had a problem ({0}). Try again in a moment.", { juce::String (status) }));
        default: break;
    }
    return with ("HTTP " + juce::String (status) + ".");
}
} // namespace lynx::ai
