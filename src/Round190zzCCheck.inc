    // Round 190zz-C (B10 remote / collaboration, LYNX's own): the OSC endpoint end to end over this computer's loopback
    // (a device waits until it is allowed, then faders / mute / tempo / channel pan / bundles land, outside the undo
    // history as a MIDI link's moves; malformed and oversized packets are dropped and counted; the rate limit; feedback
    // comes back), the phone remote's web server (the page, Host / Origin checks, pairing, wrong codes and the lock-out,
    // /state, /cmd), and the pictures of the new windows: "OSC and phone remote" (off and on), the Support window (once /
    // monthly, the thank-you state), the session chat (presence list, history, sending / read by, typing) and the saved
    // chats. Included in the app class of Main.cpp; --round190zzctest <report> [<shot prefix>] and --selftest "round190zzC".
    // Opens nothing on screen and leaves no modal behind; the settings it touches (osc.txt) are put back.
    juce::String zzcShots;
    void zzcSnap (juce::Component& c, const juce::String& name)
    {
        if (zzcShots.isEmpty() || c.getWidth() <= 0 || c.getHeight() <= 0)
            return;
        for (const auto scale : { 1.0f, 1.5f })
        {
            const auto im = c.createComponentSnapshot (c.getLocalBounds(), true, scale);
            const juce::File file (zzcShots + "-" + name + (scale > 1.2f ? "@150.png" : ".png"));
            file.getParentDirectory().createDirectory();
            file.deleteFile();
            juce::PNGImageFormat png;
            if (auto out = file.createOutputStream())
                png.writeImageToStream (im, *out);
        }
    }

    juce::String round190zzCCheck (juce::String& log, const juce::String& shots = {})
    {
        using namespace lynx;
        zzcShots = shots;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
#if JUCE_MAC
        // (as 190sv's: the selftest has no message pump on macOS, and juce::detail::dispatchNextMessageOnSystemQueue exists
        // only in JUCE's Linux and Windows message loops)
        log << "skipped on macOS (the selftest has no message pump there)\n";
        return result;
#else
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            while (juce::Time::getMillisecondCounter() < end)
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            }
        };
        const auto waitFor = [&settle] (const std::function<bool()>& done, int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            while (! done() && juce::Time::getMillisecondCounter() < end)
                settle (10);
            return done();
        };
        const auto nearly = [] (double a, double b) { return std::abs (a - b) < 0.001; };

        AudioEngine engine { false };
        engine.setSong (Song::makeDefault());
        const auto& song = engine.getSong();
        check ("the test song has a mixer and channels", song.mixer.size() >= 3 && ! song.channels.empty(),
               juce::String ((int) song.mixer.size()) + " tracks, " + juce::String ((int) song.channels.size()) + " channels");
        if (song.mixer.size() < 3 || song.channels.empty())
            return result;

        // ---- 1 OSC over the loopback ------------------------------------------------------------------------------------
        {
            juce::DatagramSocket device;
            const bool bound = device.bindToPort (0, "127.0.0.1");
            std::unique_ptr<RemoteOsc> server;
            int port = 0;
            juce::String error;
            for (int k = 0; k < 30 && bound && server == nullptr; ++k)
            {
                osc::Settings s;
                s.enabled = true;
                s.port = port = 20000 + juce::Random::getSystemRandom().nextInt (20000);
                s.replyPort = device.getBoundPort();
                server = RemoteOsc::create (engine, s, error);
            }
            check ("OSC listens on a free port of this computer only", bound && server != nullptr && ! server->listensOnNetwork(), error);
            if (server != nullptr)
            {
                const auto send = [&] (const std::vector<std::uint8_t>& bytes) { return device.write ("127.0.0.1", port, bytes.data(), (int) bytes.size()) == (int) bytes.size(); };
                const auto message = [] (const char* address, std::vector<osc::Arg> args = {}) { return osc::writeMessage ({ address, std::move (args) }); };
                const auto before = song.mixer[1].volume;
                send (message ("/lynx/mixer/1/volume", { osc::floatArg (0.3) }));
                settle (300);
                const auto waiting = server->waitingDevices();
                check ("a device that is not allowed changes nothing and waits", song.mixer[1].volume == before && waiting.size() == 1 && waiting[0].address == "127.0.0.1"
                                                                                    && server->stats().waiting == 1,
                       juce::String ((int) waiting.size()) + " waiting");
                server->allow ("127.0.0.1");
                send (message ("/lynx/mixer/1/volume", { osc::floatArg (0.3) }));
                const bool moved = waitFor ([&] { return nearly (song.mixer[1].volume, 0.3); }, 3000); // (before the detail text is made)
                check ("allowed: /lynx/mixer/1/volume 0.3 moves Insert 1's fader", moved,
                       juce::String (song.mixer[1].volume, 3));
                // a bundle (TouchOSC sends one per frame): tempo, a mute, a channel's pan
                std::vector<std::uint8_t> bundle { '#', 'b', 'u', 'n', 'd', 'l', 'e', 0, 0, 0, 0, 0, 0, 0, 0, 1 };
                for (const auto& part : { message ("/lynx/tempo", { osc::floatArg (133) }), message ("/lynx/mixer/2/mute", { osc::floatArg (1) }),
                                          message ("/lynx/channel/1/pan", { osc::floatArg (0.25) }) })
                {
                    osc::detail::put32 (bundle, (std::uint32_t) part.size());
                    bundle.insert (bundle.end(), part.begin(), part.end());
                }
                send (bundle);
                const bool bundled = waitFor ([&] { return nearly (song.bpm, 133.0) && song.mixer[2].muted && nearly (song.channels[0].pan, -0.5); }, 3000);
                check ("a bundle: tempo 133, Insert 2 muted, channel 1 panned left half", bundled,
                       juce::String (song.bpm) + " / " + juce::String ((int) song.mixer[2].muted) + " / " + juce::String (song.channels[0].pan, 3));
                check ("OSC moves stay out of the undo history (as a MIDI link's)", ! engine.canUndo());
                // garbage, a packet over the limit: dropped, counted, the endpoint goes on
                const auto stats0 = server->stats();
                send ({ 1, 2, 3, 4, 5, 6, 7, 8 });
                std::vector<std::uint8_t> big (osc::maxPacket + 400, 0);
                big[0] = '/';
                send (big);
                send (message ("/lynx/tempo/up"));
                const bool goesOn = waitFor ([&] { return nearly (song.bpm, 134.0); }, 3000);
                check ("malformed and oversized packets are dropped; the next one works",
                       goesOn && server->stats().malformed > stats0.malformed && server->stats().oversized > stats0.oversized,
                       juce::String (server->stats().malformed) + " malformed, " + juce::String (server->stats().oversized) + " oversized");
                // feedback: the tempo comes back to the device
                server->sendFeedbackNow();
                bool tempoBack = false;
                int received = 0;
                std::vector<std::uint8_t> buffer (osc::maxPacket + 1);
                for (int k = 0; k < 200 && ! tempoBack; ++k)
                {
                    if (device.waitUntilReady (true, 20) <= 0)
                        continue;
                    juce::String from;
                    int fromPort = 0;
                    const auto n = device.read (buffer.data(), (int) buffer.size(), false, from, fromPort);
                    std::vector<osc::Message> got;
                    if (n > 0 && osc::parsePacket (buffer.data(), (std::size_t) n, got))
                        for (const auto& m : got)
                        {
                            ++received;
                            tempoBack = tempoBack || (m.address == "/lynx/tempo" && ! m.args.empty() && nearly (m.args[0].number(), 134.0));
                        }
                }
                check ("feedback: the device gets the values back (/lynx/tempo 134)", tempoBack, juce::String (received) + " messages");
                // the rate limit: 1200 messages at once from one device
                const auto limited0 = server->stats().limited;
                for (int b = 0; b < 24; ++b)
                {
                    std::vector<std::uint8_t> many { '#', 'b', 'u', 'n', 'd', 'l', 'e', 0, 0, 0, 0, 0, 0, 0, 0, 1 };
                    for (int k = 0; k < 50; ++k)
                    {
                        const auto part = message ("/lynx/mixer/3/volume", { osc::floatArg (k / 100.0) });
                        osc::detail::put32 (many, (std::uint32_t) part.size());
                        many.insert (many.end(), part.begin(), part.end());
                    }
                    send (many);
                }
                const bool limited = waitFor ([&] { return server->stats().limited > limited0; }, 3000);
                check ("a flood from one device hits its rate limit", limited,
                       juce::String (server->stats().limited - limited0) + " packets limited");
                send (message ("/lynx/stop"));
                check ("/lynx/stop: not playing", waitFor ([&] { return ! engine.getTransport().playing.load(); }, 2000));
                server->forget ("127.0.0.1");
                const auto bpm = song.bpm;
                send (message ("/lynx/tempo/up"));
                settle (300);
                check ("a forgotten device changes nothing again", nearly (song.bpm, bpm));
            }
        }

        // ---- 2 the phone remote over the loopback ---------------------------------------------------------------------
        {
            std::unique_ptr<RemoteWeb> web;
            juce::String error;
            int port = 0;
            for (int k = 0; k < 30 && web == nullptr; ++k)
                web = RemoteWeb::create (engine, port = 20000 + juce::Random::getSystemRandom().nextInt (20000), false, error);
            check ("the phone remote listens on a free port of this computer only", web != nullptr && web->urls().size() == 1
                                                                                         && web->urls()[0].startsWith ("http://127.0.0.1:"), error);
            if (web != nullptr)
            {
                struct Answer
                {
                    int status = 0;
                    juce::String head, body;
                };
                const auto http = [&] (const juce::String& method, const juce::String& path, const juce::String& host, const juce::StringArray& headers = {},
                                       const juce::String& body = {}) {
                    Answer a;
                    juce::StreamingSocket s;
                    if (! s.connect ("127.0.0.1", port, 2000))
                        return a;
                    juce::String request = method + " " + path + " HTTP/1.1\r\nHost: " + host + "\r\n";
                    for (const auto& h : headers)
                        request << h << "\r\n";
                    if (method == "POST")
                        request << "Content-Type: application/x-www-form-urlencoded\r\nContent-Length: " << (int) body.getNumBytesAsUTF8() << "\r\n";
                    request << "\r\n" << body;
                    s.write (request.toRawUTF8(), (int) request.getNumBytesAsUTF8());
                    juce::MemoryOutputStream all;
                    for (int k = 0; k < 300; ++k)
                    {
                        if (s.waitUntilReady (true, 20) <= 0)
                            continue;
                        char chunk[4096];
                        const auto n = s.read (chunk, (int) sizeof (chunk), false);
                        if (n <= 0)
                            break;
                        all.write (chunk, (size_t) n);
                    }
                    const auto text = all.toString();
                    a.head = text.upToFirstOccurrenceOf ("\r\n\r\n", false, false);
                    a.body = text.fromFirstOccurrenceOf ("\r\n\r\n", false, false);
                    a.status = a.head.fromFirstOccurrenceOf (" ", false, false).getIntValue();
                    return a;
                };
                const auto me = "127.0.0.1:" + juce::String (port);
                const auto page = http ("GET", "/", me);
                check ("GET /: the page, with a strict content policy", page.status == 200 && page.body.contains ("LYNX SHARE") && page.body.contains ("/lynx/tempo/up")
                                                                            && page.head.contains ("Content-Security-Policy") && page.head.contains ("X-Frame-Options: DENY"),
                       juce::String (page.status) + ", " + juce::String (page.body.length()) + " chars");
                check ("a Host that is a name (DNS rebinding) is refused", http ("GET", "/", "evil.example:" + juce::String (port)).status == 403);
                check ("/state without pairing: 401", http ("GET", "/state", me).status == 401);
                const auto wrong = web->pairingCode() == "000000" ? juce::String ("000001") : juce::String ("000000");
                check ("a wrong code: 403", http ("POST", "/pair", me, {}, "code=" + wrong).status == 403);
                const auto paired = http ("POST", "/pair", me, {}, "code=" + web->pairingCode());
                const auto token = juce::JSON::parse (paired.body)["token"].toString();
                check ("the pairing code gives a token", paired.status == 200 && token.length() == 64 && web->pairedBrowsers() == 1, juce::String (paired.status));
                const auto state = http ("GET", "/state", me, { "X-Lynx-Token: " + token });
                const auto parsed = juce::JSON::parse (state.body);
                check ("/state: transport, tempo and the mixer", state.status == 200 && nearly ((double) parsed["bpm"], song.bpm) && parsed["mixer"].size() >= 3,
                       state.body.substring (0, 80));
                if (zzcShots.isNotEmpty()) // (the page and a /state answer, for a picture in a browser: the round's mock server serves them)
                {
                    juce::File (zzcShots + "-phone-page.html").replaceWithText (page.body);
                    juce::File (zzcShots + "-phone-state.json").replaceWithText (state.body);
                }
                const auto cmd = http ("POST", "/cmd", me, { "X-Lynx-Token: " + token }, "a=%2Flynx%2Fmixer%2F1%2Fvolume&v=0.66");
                const bool commanded = cmd.status == 202 && waitFor ([&] { return nearly (song.mixer[1].volume, 0.66); }, 3000);
                check ("/cmd moves Insert 1's fader", commanded,
                       juce::String (cmd.status) + " / " + juce::String (song.mixer[1].volume, 3));
                check ("/cmd from another page (Origin) is refused",
                       http ("POST", "/cmd", me, { "X-Lynx-Token: " + token, "Origin: http://evil.example" }, "a=%2Flynx%2Fplay").status == 403);
                check ("/cmd with an unknown address: 400", http ("POST", "/cmd", me, { "X-Lynx-Token: " + token }, "a=%2Flynx%2Fdelete").status == 400);
                check ("no file route: GET /etc/passwd is 404", http ("GET", "/etc/passwd", me, { "X-Lynx-Token: " + token }).status == 404);
                for (int k = 0; k < remoteweb::maxFailures; ++k)
                    http ("POST", "/pair", me, {}, "code=" + wrong);
                check ("5 wrong codes lock pairing (429, even for the right code)", http ("POST", "/pair", me, {}, "code=" + web->pairingCode()).status == 429);
                check ("a malformed request is refused", http ("BREW", "/", me).status == 400);
            }
        }

        // ---- 3 the windows (pictures with a prefix) --------------------------------------------------------------------
        {
            // "OSC and phone remote": off (the default) and on (both, this computer only, with a waiting and an allowed device)
            auto* previousEngine = remoteui::oscInstalledEngine();
            const auto file = platform::settingsFile ("osc.txt");
            const bool hadFile = file.existsAsFile();
            const auto oldText = file.loadFileAsString();
            remoteui::uninstallOsc();
            remoteui::installOsc (engine);
            {
                auto dialog = remoteui::makeOscDialog();
                check ("OSC and phone remote: off by default", ! remoteui::oscSettings().enabled && ! remoteui::oscSettings().web && ! remoteui::oscSettings().lan
                                                                 && remoteui::oscServer() == nullptr && remoteui::webServer() == nullptr);
                dialog->setOpaque (true);
                zzcSnap (*dialog, "osc-dialog-off");
            }
            {
                auto s = remoteui::oscSettings();
                s.enabled = s.web = true;
                s.allowed = { "192.168.0.23" };
                for (int k = 0; k < 20 && (remoteui::oscServer() == nullptr || remoteui::webServer() == nullptr); ++k)
                {
                    s.port = 20000 + juce::Random::getSystemRandom().nextInt (20000);
                    s.webPort = 20000 + juce::Random::getSystemRandom().nextInt (20000);
                    remoteui::setOscSettings (s);
                    if (remoteui::oscServer() == nullptr || remoteui::webServer() == nullptr)
                    {
                        auto off = s;
                        off.enabled = off.web = false;
                        remoteui::setOscSettings (off);
                    }
                }
                check ("turned on: both start", remoteui::oscServer() != nullptr && remoteui::webServer() != nullptr, remoteui::oscError() + remoteui::webError());
                if (auto* o = remoteui::oscServer())
                {
                    juce::DatagramSocket other;
                    other.bindToPort (0, "127.0.0.1");
                    const auto bytes = osc::writeMessage ({ "/lynx/play", {} });
                    other.write ("127.0.0.1", o->port(), bytes.data(), (int) bytes.size());
                    waitFor ([o] { return ! o->waitingDevices().empty(); }, 2000);
                }
                auto dialog = remoteui::makeOscDialog();
                dialog->setOpaque (true);
                settle (50);
                const auto text = [&] {
                    juce::String all;
                    std::function<void (juce::Component&)> walk = [&] (juce::Component& c) {
                        if (auto* l = dynamic_cast<juce::Label*> (&c))
                            all << l->getText() << "\n";
                        for (auto* child : c.getChildren())
                            walk (*child);
                    };
                    walk (*dialog);
                    return all;
                }();
                check ("on: the phone's address and pairing code, the waiting and the allowed device are listed",
                       remoteui::webServer() != nullptr && text.contains (remoteui::webServer()->pairingCode()) && text.contains ("127.0.0.1")
                           && text.contains ("192.168.0.23"),
                       text.replace ("\n", " | ").substring (0, 300));
                zzcSnap (*dialog, "osc-dialog-on");
            }
            remoteui::uninstallOsc();
            if (hadFile)
                file.replaceWithText (oldText);
            else
                file.deleteFile();
            if (previousEngine != nullptr)
                remoteui::installOsc (*previousEngine);
            // the General page has the button
            {
                auto page = makeGeneralPage (engine, {}, false);
                bool found = false;
                std::function<void (juce::Component&)> walk = [&] (juce::Component& c) {
                    if (auto* b = dynamic_cast<juce::TextButton*> (&c); b != nullptr && b->getButtonText() == tr ("OSC and phone remote..."))
                        found = true;
                    for (auto* child : c.getChildren())
                        walk (*child);
                };
                walk (*page);
                check ("Settings > General > Remote control has \"OSC and phone remote...\"", found);
            }
        }
        {
            // the Support window: once / monthly, and its thank-you state
            for (const bool thanks : { false, true })
            {
                auto w = support::makeSupportWindow (thanks);
                auto* d = dynamic_cast<ui::dialog::Dialog*> (w.get());
                const auto texts = d != nullptr ? d->dialogButtonTexts() : juce::StringArray();
                check (juce::String ("Support window") + (thanks ? " (thank-you state)" : "") + ": Donate once, Donate monthly, Liberapay, GitHub Sponsors, Close; both Donate open the Ko-fi page",
                       texts == juce::StringArray { tr ("Donate once"), tr ("Donate monthly"), tr ("Liberapay"), tr ("GitHub Sponsors"), tr ("Close") } && d->dialogButton (0)->getTooltip() == juce::String (links::donate)
                           && d->dialogButton (1)->getTooltip() == juce::String (links::donate) && d->dialogButton (2)->getTooltip() == juce::String (links::liberapay) && d->dialogButton (3)->getTooltip() == juce::String (links::sponsors),
                       texts.joinIntoString (", "));
                w->setOpaque (true);
                zzcSnap (*w, thanks ? "support-thanks" : "support");
            }
        }
        {
            // the session chat (a made-up session) and the saved chats
            auto chat = liveui::makeChatPanelForShot();
            chat->setSize (440, 520);
            settle (50);
            zzcSnap (*chat, "chat");
            const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lynx-190zzc-chats-" + juce::String (juce::Random::getSystemRandom().nextInt (1 << 30)));
            folder.createDirectory();
            livechat::Log kept;
            kept.room = "r190zzc";
            kept.title = "Ana";
            kept.lines = { { juce::Time (2026, 11, 16, 21, 40).toMilliseconds(), "Ana", "Tomorrow at three, same room?", 0xFFE5484D, false },
                           { juce::Time (2026, 11, 16, 21, 41).toMilliseconds(), "Rui", "Yes, see you then", 0xFF3D9BE9, true } };
            folder.getChildFile ("r190zzc.txt").replaceWithText (juce::String (livechat::toText (kept)));
            const auto saved = LiveSessionManager::savedChats (folder);
            check ("saved chats: the kept room is listed with its lines", saved.size() == 1 && saved[0].lines == 2 && saved[0].title == "Ana"
                                                                              && LiveSessionManager::readSavedChat (saved[0].file).size() == 2);
            auto panel = liveui::makeSavedChatsPanel (folder);
            zzcSnap (*panel, "saved-chats");
            panel = nullptr;
            folder.deleteRecursively();
        }
        engine.stop();
        return result;
#endif
    }
