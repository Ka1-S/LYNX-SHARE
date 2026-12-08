#include "ui/SmartJob.h"

#include <algorithm>
#include <atomic>
#include <vector>

#include "ui/I18n.h"

namespace lynx::ui
{
namespace
{
std::atomic<bool> inlineMode { false };

class SmartJob;
std::vector<SmartJob*>& jobs() // (message thread only)
{
    static std::vector<SmartJob*> list;
    return list;
}

// One job: the work on a low-priority worker, the window after a short wait, `apply` on the message thread when the
// work is done. Cancel closes the window at once and drops the result; the work winds down behind it (it polls
// `cancelled`; a thread is never killed). The job deletes itself.
class SmartJob final : private juce::Thread,
                       private juce::Timer
{
public:
    SmartJob (juce::String t, juce::String m, std::function<void (const SmartJobContext&)> w, std::function<void()> a)
        : juce::Thread ("LYNX smart job"), title (std::move (t)), message (std::move (m)), work (std::move (w)), apply (std::move (a))
    {
        jobs().push_back (this);
        started = juce::Time::getMillisecondCounter();
        startThread (juce::Thread::Priority::low);
        startTimer (50);
    }

    ~SmartJob() override
    {
        stopTimer();
        window.reset();
        auto& list = jobs();
        list.erase (std::remove (list.begin(), list.end(), this), list.end());
    }

    void abandon()
    {
        finishing = true;
        cancelled = true;
        signalThreadShouldExit();
        waitForThreadToExit (-1);
        delete this;
    }

private:
    void run() override
    {
        SmartJobContext context;
        context.cancelled = [this] { return cancelled.load() || threadShouldExit(); };
        context.progress = [this] (double p) { progress = p; };
        if (work)
            work (context);
    }

    void timerCallback() override
    {
        shownProgress = progress.load();
        if (isThreadRunning())
        {
            // (a quick job never shows a window; a longer one gets it, modal: the song stays as the job found it)
            if (window == nullptr && ! cancelled && juce::Time::getMillisecondCounter() - started > 250)
            {
                window = std::make_unique<juce::AlertWindow> (title, message, juce::MessageBoxIconType::NoIcon);
                window->addProgressBarComponent (shownProgress);
                window->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
                juce::Component::SafePointer<juce::AlertWindow> alive (window.get());
                window->enterModalState (true, juce::ModalCallbackFunction::create ([this, alive] (int) {
                                             if (alive != nullptr && ! finishing)
                                             {
                                                 cancelled = true;
                                                 if (window != nullptr)
                                                     window->setVisible (false);
                                             }
                                         }),
                                         false);
            }
            return;
        }
        stopTimer();
        finishing = true;
        if (window != nullptr)
            window->exitModalState (0);
        window.reset();
        if (! cancelled && apply)
            apply();
        delete this; // (a Timer may be deleted in its own callback)
    }

    juce::String title, message;
    std::function<void (const SmartJobContext&)> work;
    std::function<void()> apply;
    std::atomic<bool> cancelled { false };
    std::atomic<double> progress { -1.0 };
    double shownProgress = -1.0;
    bool finishing = false; // (message thread)
    juce::uint32 started = 0;
    std::unique_ptr<juce::AlertWindow> window;
};
} // namespace

void runSmartJob (const juce::String& title, const juce::String& message, std::function<void (const SmartJobContext&)> work,
                  std::function<void()> apply)
{
    if (inlineMode.load())
    {
        SmartJobContext context;
        context.cancelled = [] { return false; };
        context.progress = [] (double) {};
        if (work)
            work (context);
        if (apply)
            apply();
        return;
    }
    new SmartJob (title, message, std::move (work), std::move (apply)); // (deletes itself when it ends)
}

void setSmartJobsInline (bool on) noexcept
{
    inlineMode = on;
}

bool smartJobsInline() noexcept
{
    return inlineMode.load();
}

int runningSmartJobs() noexcept
{
    return (int) jobs().size();
}

void shutdownSmartJobs()
{
    while (! jobs().empty())
        jobs().back()->abandon();
}
} // namespace lynx::ui
