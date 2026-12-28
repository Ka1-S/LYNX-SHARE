// One JUCE plug-in for four behaviours (see CMakeLists.txt; discussion #345, round 192a). It writes what reaches it to the file
// LYNX_KEYS_LOG names: "<ms> <process> <what>", so a script can tell a key it got from one LYNX took, and the notes it was sent.
#include <juce_audio_utils/juce_audio_utils.h>
#if JUCE_WINDOWS
 #include <windows.h>
#endif

namespace
{
const juce::String kind (LYNX_KEYS_KIND);

void note (const juce::String& what)
{
    static juce::CriticalSection lock;
    const juce::ScopedLock l (lock);
    if (const auto path = juce::SystemStats::getEnvironmentVariable ("LYNX_KEYS_LOG", {}); path.isNotEmpty())
        juce::File (path).appendText (juce::String (juce::Time::getMillisecondCounter()) + " " + juce::SystemStats::getEnvironmentVariable ("LYNX_KEYS_RUN", "-") + " " + what + "\n", false, false, "\n");
}

#if JUCE_WINDOWS
// "Faults" (round 196h, 192d's reading of discussion #345): a native popup window of the plug-in's own whose window procedure
// faults on a hit test that the mouse did not cause (one made from outside, as LYNX's key hook does to tell a menu): LYNX must
// catch it and leave the key to the plug-in. Windows' own hit tests come with the mouse over the window, and are answered.
LRESULT CALLBACK faultyProc (HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_NCHITTEST)
    {
        POINT p {};
        RECT r {};
        GetCursorPos (&p);
        GetWindowRect (h, &r);
        if (! PtInRect (&r, p))
        {
            note ("hit test from outside: faulting");
            *(volatile int*) nullptr = 1;
        }
    }
    return DefWindowProcW (h, m, w, l);
}

HWND openFaultyPopup (HWND owner, int x, int y)
{
    static const auto cls = [] {
        WNDCLASSW c {};
        c.lpfnWndProc = faultyProc;
        c.hInstance = GetModuleHandleW (nullptr);
        c.lpszClassName = L"LynxKeysFaultyPopup";
        c.hbrBackground = (HBRUSH) GetStockObject (BLACK_BRUSH);
        RegisterClassW (&c);
        return c.lpszClassName;
    }();
    auto h = CreateWindowExW (WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE, cls, L"", WS_POPUP, x, y, 160, 60, owner, nullptr,
                              GetModuleHandleW (nullptr), nullptr);
    if (h != nullptr)
        ShowWindow (h, SW_SHOWNOACTIVATE);
    note (h != nullptr ? "popup opens" : "popup failed");
    return h;
}
#endif

struct Editor final : juce::AudioProcessorEditor
{
    explicit Editor (juce::AudioProcessor& p) : juce::AudioProcessorEditor (p)
    {
        setWantsKeyboardFocus (true);
        if (kind == "Field")
        {
            addAndMakeVisible (field);
            field.onTextChange = [this] { note ("text " + field.getText().quoted()); };
        }
        for (auto* b : { &menu, &box, &popup })
        {
            b->setWantsKeyboardFocus (false);
            if (b != &popup || kind == "Faults")
                addAndMakeVisible (*b);
        }
       #if JUCE_WINDOWS
        popup.onClick = [this] {
            if (auto* peer = getPeer())
                faulty = openFaultyPopup (GetAncestor ((HWND) peer->getNativeHandle(), GA_ROOT), getScreenX() + 40, getScreenY() + getHeight() + 40);
        };
       #endif
        menu.onClick = [] {
            juce::PopupMenu m;
            m.addItem (1, "One");
            m.addItem (2, "Two");
            note ("menu opens");
            m.showMenuAsync ({}, [] (int r) { note ("menu closes " + juce::String (r)); });
        };
        box.onClick = [] {
            note ("box opens");
            juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("LYNX Keys").withMessage ("A box of the plug-in's own").withButton ("Close"),
                                          [] (int) { note ("box closes"); });
        };
        setSize (360, 200);
    }

    void resized() override
    {
        menu.setBounds (10, 10, 80, 24);
        box.setTooltip ("A tooltip of the plug-in's own (round 196h)");
        box.setBounds (100, 10, 80, 24);
        popup.setBounds (190, 10, 80, 24);
        field.setBounds (10, 60, 340, 28);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::darkslateblue);
        g.setColour (juce::Colours::white);
        g.drawText ("LYNX Keys " + kind + (hasKeyboardFocus (true) ? ": has the focus" : ""), getLocalBounds().removeFromBottom (60), juce::Justification::centred);
    }

    void mouseDown (const juce::MouseEvent&) override { grabKeyboardFocus(); }
    void focusGained (FocusChangeType) override { note ("focus"); repaint(); }
    void focusLost (FocusChangeType) override { note ("focus lost"); repaint(); }

    bool keyPressed (const juce::KeyPress& key) override
    {
        note ("key " + key.getTextDescription().replaceCharacter (' ', '_'));
        return kind == "Uses" || kind == "Faults";
    }

    ~Editor() override
    {
       #if JUCE_WINDOWS
        if (faulty != nullptr)
            DestroyWindow (faulty);
       #endif
    }

    juce::TextButton menu { "Menu" }, box { "Box" }, popup { "Popup" };
    juce::TooltipWindow tips { this, 300 }; // (round 196h: Box shows a tooltip after the mouse rests on it)
   #if JUCE_WINDOWS
    HWND faulty = nullptr;
   #endif
    juce::TextEditor field;
};

struct Processor final : juce::AudioProcessor
{
    Processor() : juce::AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)) {}
    const juce::String getName() const override { return "LYNX Keys " + kind; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override
    {
        buffer.clear();
        for (const auto m : midi)
            if (const auto x = m.getMessage(); x.isNoteOnOrOff()) // (a file write here is fine: nobody listens to this plug-in)
                note ((x.isNoteOn() ? "note on " : "note off ") + juce::String (x.getNoteNumber()));
    }
    double getTailLengthSeconds() const override { return 0.0; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return new Editor (*this); }
    bool hasEditor() const override { return true; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}
};
} // namespace

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
