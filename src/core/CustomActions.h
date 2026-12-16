#pragma once

// Round 190zp-c (ledger C-palette 3a8b63, round 190zc's option (a); REAPER's "custom actions"): a user's named list of
// existing command-palette actions (key-map actions, menu items, LYNX extras' switches, Settings pages) run in order as
// one. Nine slots, each a key-map action "custom.1" .. "custom.9" (no keys by default: Manage shortcuts binds one); the
// palette lists the named ones. Kept per user (custom-actions.json in the settings folder), never in a project. No JUCE.

#include <algorithm>
#include <string>
#include <vector>

namespace lynx::customactions
{
inline constexpr int slots = 9;
inline constexpr int maxSteps = 32;

struct Action
{
    std::string name;               // "" = an unused slot
    std::vector<std::string> steps; // palette ids, run in this order
    bool operator== (const Action&) const = default;
};

struct Set
{
    std::vector<Action> actions = std::vector<Action> ((std::size_t) slots);
    bool used (int slot) const noexcept { return slot >= 0 && slot < slots && ! actions[(std::size_t) slot].steps.empty(); }
};

// "custom.3" -> 2; -1 when the id is not a custom action
inline int slotOf (const std::string& id) noexcept
{
    if (id.size() != 8 || id.rfind ("custom.", 0) != 0 || id[7] < '1' || id[7] > '0' + slots)
        return -1;
    return id[7] - '1';
}
inline std::string idOf (int slot) { return "custom." + std::to_string (slot + 1); }

// Runs `slot`'s steps in order with `runStep` (false: that step can't run now). A custom action never runs itself or
// another custom action from inside (no loops); it stops at the first step that can't run. Returns how many ran.
template <typename RunStep>
int run (const Set& set, int slot, RunStep&& runStep)
{
    if (! set.used (slot))
        return 0;
    int ran = 0;
    for (const auto& step : set.actions[(std::size_t) slot].steps)
    {
        if (slotOf (step) >= 0 || ! runStep (step))
            break;
        ++ran;
    }
    return ran;
}

inline void addStep (Set& set, int slot, const std::string& id)
{
    if (slot < 0 || slot >= slots || id.empty() || slotOf (id) >= 0)
        return;
    auto& steps = set.actions[(std::size_t) slot].steps;
    if ((int) steps.size() < maxSteps)
        steps.push_back (id);
}
inline void removeLastStep (Set& set, int slot)
{
    if (slot >= 0 && slot < slots && ! set.actions[(std::size_t) slot].steps.empty())
        set.actions[(std::size_t) slot].steps.pop_back();
}
} // namespace lynx::customactions
