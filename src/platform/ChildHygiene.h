#pragma once

// Issue #359 (round 190th): what the child processes of hosted plugins get from LYNX (Linux; nothing elsewhere).
// Compiled into the LYNX executable only (not into LYNX's own plugin build: the waitpid below must never be exported
// from a plugin into another host's process).
//
// - waitpid: LYNX's executable exports its own waitpid, which plugins bind to (the executable comes first in the global
//   symbol scope). It is the C library's (wait4), except that a call for one child that fails with ECHILD (no such
//   child, or reaped already) sets *status to 0, as if the caller had zeroed it. Callers that look at the return value
//   see no difference. The one that does not is JUCE 8's GtkChildProcess::killChild (juce::WebBrowserComponent on
//   Linux, built into Xfer Shrub 1.07 and other JUCE web-view plugins): a web-view helper still there 1.5 s after
//   "quit" is sent SIGTERM in a loop that ends only on WIFEXITED (status); once the helper died of the signal, waitpid
//   kept failing and left the old "killed by SIGTERM" status there, so the loop never ended: LYNX's interface thread
//   spun at 100 % CPU in kill + wait4 inside the plugin as its editor closed (and as LYNX quit). Now the second turn
//   ends it.
// - closeOnExecForOwnDescriptors: every descriptor LYNX (JUCE's message socket pair, the libraries) opened before the
//   first plugin loads gets FD_CLOEXEC, so a plugin's helper does not inherit them. The ones LYNX was started with are
//   left as they are.
namespace lynx::childhygiene
{
void closeOnExecForOwnDescriptors() noexcept; // once, on the message thread, before any plugin is loaded
int rescuedWaits() noexcept;                    // waitpid calls whose status was set as above (only grows)
const void* exportedWaitpid() noexcept;         // LYNX's own waitpid (the selftest compares it with what plugins get)
bool startedWith (int fd) noexcept;             // the descriptor was open when the process started
} // namespace lynx::childhygiene
