    // Issue #512 (round 190yw): Settings › Audio's buffer size came back as 256 samples after a restart with LYNX's
    // PipeWire driver. Included in the app class of Main.cpp; --issue512test <report> and --selftest "issue512". No
    // audio device: stand-in device types, one that behaves as LYNX's PipeWire device (its default buffer is the one it
    // last opened) and one with a fixed default (as ALSA, WASAPI, DirectSound and ASIO have).
    //  1. JUCE's own state leaves a PipeWire buffer of 2048 out (the cause), the setup LYNX saves keeps it;
    //  2. a new device manager (the next start: the PipeWire connection is new, its default 256 again) opened from the
    //     saved setup runs at 2048; from JUCE's own state it ran at 256 (the bug);
    //  3. the setup also survives the text it is written to audio-device.xml as;
    //  4. a fixed-default driver keeps JUCE's rule: a non-default buffer saved and restored, its default buffer left out
    //     and restored as the default.
    juce::String issue512Check (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what;
        };

        struct Device final : juce::AudioIODevice
        {
            Device (const juce::String& type, std::shared_ptr<int> lastOpened, int fixedDefault)
                : juce::AudioIODevice ("System default", type), last (std::move (lastOpened)), fixed (fixedDefault) {}
            juce::StringArray getOutputChannelNames() override { return { "L", "R" }; }
            juce::StringArray getInputChannelNames() override { return {}; }
            juce::Array<double> getAvailableSampleRates() override { return { 44100.0, 48000.0 }; }
            juce::Array<int> getAvailableBufferSizes() override { return { 32, 64, 128, 256, 512, 1024, 2048 }; }
            // (fixed == 0: as LYNX's PipeWire device, the buffer last opened, else 256)
            int getDefaultBufferSize() override { return fixed > 0 ? fixed : (*last > 0 ? *last : 256); }
            juce::String open (const juce::BigInteger&, const juce::BigInteger& outs, double sampleRate, int buffer) override
            {
                rate = sampleRate > 0 ? sampleRate : 44100.0;
                block = buffer > 0 ? buffer : getDefaultBufferSize();
                *last = block;
                active = outs;
                opened = true;
                return {};
            }
            void close() override { opened = false; }
            bool isOpen() override { return opened; }
            void start (juce::AudioIODeviceCallback*) override {}
            void stop() override {}
            bool isPlaying() override { return opened; }
            juce::String getLastError() override { return {}; }
            int getCurrentBufferSizeSamples() override { return block; }
            double getCurrentSampleRate() override { return rate; }
            int getCurrentBitDepth() override { return 32; }
            juce::BigInteger getActiveOutputChannels() const override { return active; }
            juce::BigInteger getActiveInputChannels() const override { return {}; }
            int getOutputLatencyInSamples() override { return 0; }
            int getInputLatencyInSamples() override { return 0; }
            std::shared_ptr<int> last;
            int fixed = 0, block = 0;
            double rate = 44100.0;
            bool opened = false;
            juce::BigInteger active;
        };
        struct Type final : juce::AudioIODeviceType
        {
            Type (const juce::String& name, int fixedDefault) : juce::AudioIODeviceType (name), fixed (fixedDefault) {}
            void scanForDevices() override {}
            juce::StringArray getDeviceNames (bool wantInputNames) const override { return wantInputNames ? juce::StringArray() : juce::StringArray { "System default" }; }
            int getDefaultDeviceIndex (bool) const override { return 0; }
            int getIndexOfDevice (juce::AudioIODevice* d, bool asInput) const override { return d != nullptr && ! asInput ? 0 : -1; }
            bool hasSeparateInputsAndOutputs() const override { return true; }
            juce::AudioIODevice* createDevice (const juce::String& out, const juce::String&) override
            {
                return out == "System default" ? new Device (getTypeName(), last, fixed) : nullptr;
            }
            std::shared_ptr<int> last = std::make_shared<int> (0); // (one per type object: the connection of one run)
            int fixed = 0;
        };

        // one run of the app: a device manager with the stand-in type, opened from `saved` (nullptr: the default device)
        const auto run = [] (const juce::String& type, int fixedDefault, const juce::XmlElement* saved) {
            auto devices = std::make_unique<juce::AudioDeviceManager>();
            devices->addAudioDeviceType (std::make_unique<Type> (type, fixedDefault));
            devices->setCurrentAudioDeviceType (type, false);
            const auto error = devices->initialise (0, 2, saved, true);
            return std::make_pair (std::move (devices), error);
        };
        const auto choose = [] (juce::AudioDeviceManager& devices, int buffer) { // (Settings › Audio's buffer menu)
            auto setup = devices.getAudioDeviceSetup();
            setup.bufferSize = buffer;
            return devices.setAudioDeviceSetup (setup, true);
        };
        const auto bufferOf = [] (juce::AudioDeviceManager& devices) {
            auto* d = devices.getCurrentAudioDevice();
            return d != nullptr ? d->getCurrentBufferSizeSamples() : -1;
        };

        // 1. the PipeWire stand-in at 2048
        auto [first, firstError] = run (pipeWireTypeName, 0, nullptr);
        check ("PipeWire stand-in opens", firstError.isEmpty() && first->getCurrentAudioDevice() != nullptr, firstError);
        const auto chosen = choose (*first, 2048);
        check ("PipeWire buffer 2048 chosen", chosen.isEmpty() && bufferOf (*first) == 2048, chosen + " buffer=" + juce::String (bufferOf (*first)));
        const auto juceState = first->createStateXml();
        check ("JUCE's own state leaves the PipeWire buffer out (the cause of #512)",
               juceState != nullptr && ! juceState->hasAttribute ("audioDeviceBufferSize"), juceState != nullptr ? juceState->toString (juce::XmlElement::TextFormat().singleLine()) : "none");
        const auto saved = deviceSetupToSave (*first);
        check ("the saved setup keeps the PipeWire buffer", saved != nullptr && saved->getIntAttribute ("audioDeviceBufferSize") == 2048,
               saved != nullptr ? saved->toString (juce::XmlElement::TextFormat().singleLine()) : "none");
        first = nullptr;

        // 2. the next start: from the saved setup 2048, from JUCE's own state 256 (as reported)
        {
            auto [next, error] = run (pipeWireTypeName, 0, saved.get());
            check ("next start from the saved setup: PipeWire at 2048", error.isEmpty() && bufferOf (*next) == 2048, error + " buffer=" + juce::String (bufferOf (*next)));
            auto again = deviceSetupToSave (*next);
            check ("the next start saves 2048 again", again != nullptr && again->getIntAttribute ("audioDeviceBufferSize") == 2048);
        }
        {
            auto [next, error] = run (pipeWireTypeName, 0, juceState.get());
            check ("next start from JUCE's own state: 256 (the bug reproduced)", error.isEmpty() && bufferOf (*next) == 256, "buffer=" + juce::String (bufferOf (*next)));
        }

        // 3. through the text written to audio-device.xml
        {
            const auto text = saved != nullptr ? saved->toString() : juce::String();
            auto parsed = juce::parseXML (text);
            auto [next, error] = run (pipeWireTypeName, 0, parsed.get());
            check ("audio-device.xml text round trip: PipeWire at 2048", parsed != nullptr && error.isEmpty() && bufferOf (*next) == 2048, "buffer=" + juce::String (bufferOf (*next)));
        }

        // 4. a fixed-default driver (default 512): JUCE's rule kept
        {
            auto [fixed, error] = run ("Fixed", 512, nullptr);
            choose (*fixed, 1024);
            auto at1024 = deviceSetupToSave (*fixed);
            check ("fixed-default driver: 1024 saved", at1024 != nullptr && at1024->getIntAttribute ("audioDeviceBufferSize") == 1024);
            choose (*fixed, 512);
            auto atDefault = deviceSetupToSave (*fixed);
            check ("fixed-default driver: its default left out as JUCE does", atDefault != nullptr && ! atDefault->hasAttribute ("audioDeviceBufferSize"));
            fixed = nullptr;
            auto [next, error2] = run ("Fixed", 512, at1024.get());
            check ("fixed-default driver: 1024 restored", error2.isEmpty() && bufferOf (*next) == 1024, "buffer=" + juce::String (bufferOf (*next)));
            next = nullptr;
            auto [next2, error3] = run ("Fixed", 512, atDefault.get());
            check ("fixed-default driver: the default restored", error3.isEmpty() && bufferOf (*next2) == 512, "buffer=" + juce::String (bufferOf (*next2)));
        }
        return result;
    }
