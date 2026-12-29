// Round 197c: cloud copies, the encryption on the user's computer (core/CloudCrypto.h). The server half has its own tests
// (server/tests/test_cloud.py); the app's clicks are in tests/round/cloud197c.sh.
#include "core/CloudCrypto.h"
#include "core/CloudPending.h"
#include "core/SettingsTransfer.h"

TEST (cloud197c_codes_are_random_and_forgiving)
{
    using namespace lynx::cloudcrypto;
    const auto a = newCode(), b = newCode();
    CHECK (isId (a) && isId (b) && a != b);
    const auto shown = formatCode (a);
    CHECK (shown.size() == 6 + 26 + 4 && shown.rfind ("LYNXC-", 0) == 0);
    CHECK (parseCode (shown) == a);
    // typed in lower case, without the prefix, with spaces, 0 for O and 1 for I
    std::string typed;
    for (const char c : a)
        typed += c == 'o' ? '0' : c == 'i' ? '1' : c;
    CHECK (parseCode ("  " + typed.substr (0, 13) + " " + typed.substr (13) + "\n") == a);
    CHECK (! parseCode (a.substr (1)).has_value());
    CHECK (! parseCode (a + "x").has_value());
    CHECK (! parseCode (a.substr (1) + "!").has_value());
    CHECK (formatCode ("short").empty());
}

TEST (cloud197c_same_code_same_account_on_another_computer)
{
    using namespace lynx::cloudcrypto;
    const auto code = newCode();
    Account one, two, other;
    derive (code, one);
    derive (code, two);
    derive (newCode(), other);
    CHECK (isId (one.id) && one.token.size() == 64 && one.token.find_first_not_of ("0123456789abcdef") == std::string::npos);
    CHECK (one.id == two.id && one.token == two.token && one.dataKey == two.dataKey && one.projectKey == two.projectKey);
    CHECK (one.id != other.id && one.token != other.token && one.dataKey != other.dataKey);
    // what is sent (id, token) shares no bytes' worth of text with the keys
    CHECK (one.token != lynx::livecrypto::toHex (one.dataKey) && one.token != lynx::livecrypto::toHex (one.projectKey));
    // project ids: stable per path, different per path and per account, and valid server ids
    const auto p = projectId (one, "/home/x/Songs/My song.lynx");
    CHECK (isId (p) && p == projectId (two, "/home/x/Songs/My song.lynx"));
    CHECK (p != projectId (one, "/home/x/Songs/My song 2.lynx") && p != projectId (other, "/home/x/Songs/My song.lynx"));
}

TEST (cloud197c_seal_open_and_every_refusal)
{
    using namespace lynx::cloudcrypto;
    Account a, b;
    const auto code = newCode();
    derive (code, a);
    derive (newCode(), b);
    const auto project = newId(), copy = newId();
    std::vector<std::uint8_t> plain (5000);
    for (std::size_t i = 0; i < plain.size(); ++i)
        plain[i] = (std::uint8_t) (i * 31 + 7);
    const auto sealed = seal (a, project, copy, "body", plain);
    CHECK (sealed.size() == plain.size() + overhead);
    CHECK (sealed[0] == 'L' && sealed[1] == 'Y' && sealed[2] == 'C' && sealed[3] == '1'); // (what the server checks)
    CHECK (open (a, project, copy, "body", sealed) == plain);
    CHECK (seal (a, project, copy, "body", plain) != sealed); // a fresh nonce every time
    CHECK (! open (b, project, copy, "body", sealed).has_value());           // another recovery code
    CHECK (! open (a, newId(), copy, "body", sealed).has_value());           // handed out as another project's
    CHECK (! open (a, project, newId(), "body", sealed).has_value());        // ... or another copy
    CHECK (! open (a, project, copy, "meta", sealed).has_value());           // ... or the other part
    for (const std::size_t at : { (std::size_t) 5, (std::size_t) 30, (std::size_t) 50, sealed.size() - 1 })
    {
        auto changed = sealed;
        changed[at] ^= 1;
        CHECK (! open (a, project, copy, "body", changed).has_value());
    }
    CHECK (! open (a, project, copy, "body", std::vector<std::uint8_t> (sealed.begin(), sealed.begin() + 20)).has_value());
    CHECK (open (a, project, copy, "meta", seal (a, project, copy, "meta", {})) == std::vector<std::uint8_t> {});
    // nothing of the plain text shows in the sealed bytes
    const std::string text = "SECRET-PROJECT-NAME";
    const auto s2 = seal (a, project, copy, "meta", std::vector<std::uint8_t> (text.begin(), text.end()));
    CHECK (std::string (s2.begin(), s2.end()).find ("SECRET") == std::string::npos);
}

TEST (cloud197c_recovery_code_file_stays_out_of_settings_export)
{
    // the settings file that holds the code (REVISIONS-0.1.36.md, "Settings-folder files")
    CHECK (! lynx::settingstransfer::exportable ("cloud-copies-secret.txt", false));
    CHECK (lynx::settingstransfer::exportable ("ui-options.txt", false)); // (the filter still lets ordinary settings through)
}

TEST (cloud197c_pending_list_is_capped_on_every_save)
{
    // 192d / coordinator: at most 200 waiting projects, the newest kept, on load and on every save
    using lynx::cloudpending::set;
    std::vector<std::string> list;
    for (int i = 0; i < 250; ++i)
        CHECK (set (list, "/p/" + std::to_string (i) + ".lynx", true));
    CHECK (list.size() == lynx::cloudpending::maxPending);
    CHECK (list.front() == "/p/50.lynx" && list.back() == "/p/249.lynx");
    CHECK (! set (list, std::string ("/p/249.lynx"), true));        // already waiting: unchanged
    CHECK (set (list, std::string ("/p/120.lynx"), false) && list.size() == 199);
    CHECK (! set (list, std::string ("/p/120.lynx"), false));       // not there any more
    std::vector<std::string> loaded (300, "x");
    lynx::cloudpending::cap (loaded);
    CHECK (loaded.size() == 200);
}

TEST (cloud197c_resend_at_start_asks_again)
{
    // the resend ~30 s after the start goes only when, at that moment, the switch is on, a code is kept and offline is off
    using lynx::cloudpending::resendNow;
    CHECK (resendNow (true, true, false));
    CHECK (! resendNow (false, true, false)); // switched off meanwhile
    CHECK (! resendNow (true, false, false)); // no code
    CHECK (! resendNow (true, true, true));   // offline mode on meanwhile
}

TEST (cloud197c_quit_refuses_or_cancels_every_request)
{
    // 192d / coordinator: a request that registers after the quit's cut began is refused at once, whatever its own stop
    // flag says; one registered before is cancelled by the cut
    struct FakeStream
    {
        int cancelled = 0;
        void cancel() { ++cancelled; }
    };
    lynx::cloudpending::CancelRegistry<FakeStream> registry;
    FakeStream before, after, ended;
    CHECK (registry.add (&before) && registry.add (&ended));
    registry.remove (&ended);
    CHECK (! registry.quitBegun());
    registry.quit();
    CHECK (registry.quitBegun());
    CHECK (before.cancelled == 1 && ended.cancelled == 0);
    CHECK (! registry.add (&after) && after.cancelled == 0); // (refused: it never connects)
    // a request racing the quit from another thread is either refused or cancelled, never left running
    for (int round = 0; round < 200; ++round)
    {
        lynx::cloudpending::CancelRegistry<FakeStream> r;
        FakeStream s;
        bool added = false;
        std::thread t ([&] { added = r.add (&s); });
        r.quit();
        t.join();
        CHECK (added ? s.cancelled == 1 : s.cancelled == 0); // (in before the cut: cancelled; after it: refused)
        CHECK (! r.add (&s));
    }
}
