// Round 190yw (0.1.35 audit: file types, groove formats, audio device open, Ableton Link hint): the pure parts.
#include "core/DeviceGuardRules.h"
#include "platform/FileTypesTable.h"

#include <set>
#include <string>

// J-fileAssociation: one table for every OS (resources/file-types.tsv -> tools/make_file_types.py; the check script
// compares the installers / manifests). Here: the table the app itself registers from.
TEST (io190yw_file_types_owner_and_alternate)
{
    using namespace lynx::filetypes;
    std::set<std::string> owners, all;
    for (const auto& type : table)
    {
        const std::string ext = type.extension;
        CHECK (! ext.empty() && ext[0] != '.');
        CHECK (all.insert (ext).second); // (each extension once)
        if (type.owner)
        {
            owners.insert (ext);
            CHECK (std::string (type.progId) == ownerProgId);
        }
        else
            CHECK (std::string (type.progId) != ownerProgId); // another program's type never gets LYNX's project ProgID
        CHECK (std::string (desktopMimeTypes).find (std::string (type.mime) + ";") != std::string::npos);
    }
    // LYNX owns only its own formats: FL Studio, Live, DAWproject and MIDI files are only offered in "Open with"
    CHECK ((owners == std::set<std::string> { "lynx", "lynxpack" }));
    for (const auto* ext : { "flp", "als", "flm", "dawproject", "mid", "midi" })
        CHECK (all.count (ext) == 1);
    CHECK (all.count ("zip") == 0); // (every zip on the machine would offer LYNX)
}

// F-deviceSetup: which device types open behind DeviceGuard's time limit, the limit itself, and the COM apartment the
// worker joins on Windows. Regression: WASAPI (the field's "Windows Audio" hang reports) is covered now, not only ASIO.
TEST (io190yw_device_guard_covers_every_type_but_the_self_bounded)
{
    using namespace lynx::deviceguard::rules;
    for (const auto* type : { "ASIO", "Windows Audio", "Windows Audio (Exclusive Mode)", "Windows Audio (Low Latency Mode)",
                              "DirectSound", "ALSA", "Hang test" })
        CHECK (covers (type));
    for (const auto* type : { "JACK", "PipeWire", "CoreAudio", "" })
        CHECK (! covers (type));
    // the time limit: LYNX_DEVICE_OPEN_TIMEOUT_MS, 10 s when unset or below 200 ms
    CHECK (timeoutFrom (0) == 10000 && timeoutFrom (-5) == 10000 && timeoutFrom (199) == 10000);
    CHECK (timeoutFrom (200) == 200 && timeoutFrom (30000) == 30000);
    CHECK (defaultTimeoutMs == 10000);
    // WASAPI and DirectSound make COM objects on the worker: the multithreaded apartment; ASIO initialises its own
    CHECK (workerCom ("Windows Audio") == WorkerCom::multithreaded);
    CHECK (workerCom ("Windows Audio (Exclusive Mode)") == WorkerCom::multithreaded);
    CHECK (workerCom ("Windows Audio (Low Latency Mode)") == WorkerCom::multithreaded);
    CHECK (workerCom ("DirectSound") == WorkerCom::multithreaded);
    CHECK (workerCom ("ASIO") == WorkerCom::none && workerCom ("ALSA") == WorkerCom::none && workerCom ("Windows") == WorkerCom::none);
}
