#pragma once

#include <juce_core/juce_core.h>
#include "engine/SafeJson.h" // (files go through the nesting guard: Robust190wx)
#include "engine/SafeWrite.h"

// Round 190zc (C-playlist ebbd49, C-detailView e8f28f; owner decision D1 of round 190yq, option a): the views of a
// project (the Playlist's zoom and scroll, the vertical zoom, the Device View's scroll) are kept PER USER, keyed by the
// project's full path, in "project-views.json" beside ui-options.txt. The .lynx file is not touched (bit-identical), so
// a project opened on another PC or by another user opens as before. The 64 projects used last are kept.
// Format: { "version": 1, "projects": [ { "path": "...", "views": { "<section>": <value>, ... } }, ... ] } (newest first).
namespace lynx::projectviews
{
inline constexpr int maxProjects = 64;

struct Store
{
    juce::File file;
    juce::Array<juce::var> projects; // newest first; each a DynamicObject { path, views }
    bool loaded = false, dirty = false;
};

inline Store& store()
{
    static Store s;
    return s;
}

inline juce::String keyOf (const juce::File& project)
{
    // Windows paths compare without case (C:\Songs\a.lynx = c:\songs\A.lynx)
    return juce::File::areFileNamesCaseSensitive() ? project.getFullPathName() : project.getFullPathName().toLowerCase();
}

inline void load (const juce::File& file)
{
    auto& s = store();
    s.file = file;
    s.projects.clear();
    s.loaded = true;
    s.dirty = false;
    if (! file.existsAsFile())
        return;
    const auto root = lynx::safejson::parse (file.loadFileAsString());
    if (const auto* list = root["projects"].getArray())
        for (const auto& p : *list)
            if (p["path"].toString().isNotEmpty() && p["views"].getDynamicObject() != nullptr && s.projects.size() < maxProjects)
                s.projects.add (p);
}

// `later` (round 190zo-D): written on safewrite's writer thread (an open calls it: no file write on the message thread)
inline void save (bool later = false)
{
    auto& s = store();
    if (! s.dirty || s.file == juce::File())
        return;
    auto* root = new juce::DynamicObject();
    root->setProperty ("version", 1);
    root->setProperty ("projects", s.projects);
    if (later)
    {
        safewrite::replaceWithTextLater (s.file, juce::JSON::toString (juce::var (root), true));
        s.dirty = false;
        return;
    }
    s.file.getParentDirectory().createDirectory();
    if (s.file.replaceWithText (juce::JSON::toString (juce::var (root), true)))
        s.dirty = false;
}

// The saved value of one view of `project` (void: none)
inline juce::var get (const juce::File& project, const juce::String& section)
{
    if (project == juce::File())
        return {};
    const auto key = keyOf (project);
    for (const auto& p : store().projects)
        if (p["path"].toString() == key)
            return p["views"][juce::Identifier (section)];
    return {};
}

// Keeps one view of `project`; the project moves to the front of the list (the oldest falls off past maxProjects).
inline void set (const juce::File& project, const juce::String& section, const juce::var& value)
{
    if (project == juce::File())
        return;
    auto& s = store();
    const auto key = keyOf (project);
    juce::var entry;
    for (int i = 0; i < s.projects.size(); ++i)
        if (s.projects.getReference (i)["path"].toString() == key)
        {
            entry = s.projects.getReference (i);
            s.projects.remove (i);
            break;
        }
    if (entry.getDynamicObject() == nullptr)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("path", key);
        o->setProperty ("views", juce::var (new juce::DynamicObject()));
        entry = juce::var (o);
    }
    auto* views = entry["views"].getDynamicObject();
    if (views->getProperty (juce::Identifier (section)) != value)
        s.dirty = true;
    views->setProperty (juce::Identifier (section), value);
    s.projects.insert (0, entry);
    while (s.projects.size() > maxProjects)
    {
        s.projects.removeLast();
        s.dirty = true;
    }
}
} // namespace lynx::projectviews
