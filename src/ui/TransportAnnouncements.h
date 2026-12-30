#pragma once

namespace lynx::ui
{
// Settings > General > Hints and warnings. The values are stored in ui-options.txt.
struct TransportAnnouncements
{
    enum class Mode { automatic = 0, on = 1, off = 2 };
    Mode mode = Mode::automatic;

    static constexpr Mode fromSetting (int value) noexcept
    {
        return value == 1 ? Mode::on : value == 2 ? Mode::off : Mode::automatic;
    }

    // Track changes even while muted. Enabling speech must not replay an old transition.
    bool shouldAnnounce (int state, bool snapshot, bool (*systemAllows)())
    {
        if (snapshot || state == previous)
            return false;
        const bool first = previous < 0;
        previous = state;
        return ! first && (mode == Mode::on || (mode == Mode::automatic && systemAllows()));
    }

private:
    int previous = -1; // 0 stopped, 1 playing, 2 recording
};
} // namespace lynx::ui
