#include "core/ChoiceText.h"

// Round 190zz-A (190zv decision O5): a native editor's choice reads the same on its menu button and in its list, as a whole
// phrase in its context: Timeprism's Resolution "High" is the quality sense (ru "Высокое", not "Верх" = "top"); a choice
// without a context key or list entry shows the word's plain translation; with no translation, the English word
TEST (choicetext190zz_choices_in_their_context)
{
    using namespace i18ntest;
    const std::vector<std::string> resolution { "Low", "Mid", "High", "Ultra" };
    const std::string list = "Low|Mid|High|Ultra";
    struct Case
    {
        const char* lang;
        const char* high;  // Resolution's "High" (quality)
        const char* word;  // the word "High" alone (an EQ's band: treble / top)
    };
    for (const auto& c : { Case { "ru", "Высокое", "Верх" }, Case { "de", "Hoch", "Höhen" }, Case { "pt-BR", "Alta", "Agudos" } })
    {
        std::vector<std::string> unused;
        const auto table = parseTable (readFile (std::string ("resources/i18n/") + c.lang + ".txt"), unused);
        const auto find = [&table] (const std::string& key) -> std::optional<std::string> {
            const auto it = table.find (key);
            return it != table.end() ? std::optional<std::string> (it->second) : std::nullopt;
        };
        // the context key, then the list: both give the quality sense
        CHECK (lynx::choicetext::shown (find, "Resolution", list, resolution, 2) == c.high);
        CHECK (lynx::choicetext::shown (find, "Resolution", "", resolution, 2) == c.high); // (the context key alone)
        CHECK (lynx::choicetext::shown (find, "", list, resolution, 2) == c.high);          // (the list alone)
        CHECK (table.count ("@Resolution: High") == 1 && table.at ("@Resolution: High") == c.high);
        // no context key, no list: the plain word
        CHECK (lynx::choicetext::shown (find, "EQ band", "", resolution, 2) == c.word);
        CHECK (lynx::choicetext::shown (find, "Some parameter", "No|Such|List|Here", { "No", "Such", "List", "Off" }, 3) == table.at ("Off"));
        // nothing in the table: English
        CHECK (lynx::choicetext::shown (find, "Some parameter", "", { "Zyxwv" }, 0) == "Zyxwv");
        // Distructor's chorus mode (a list without TR_NOOP): its own list entry
        CHECK (lynx::choicetext::shown (find, "M1 Chorus mode", "Wide|Mono|Stereo", { "Wide", "Mono", "Stereo" }, 0) == table.at ("Wide|Mono|Stereo").substr (0, table.at ("Wide|Mono|Stereo").find ('|')));
    }
    CHECK (lynx::choicetext::shown ([] (const std::string&) { return std::optional<std::string>(); }, "x", "a|b", { "a", "b" }, 5).empty());
}
