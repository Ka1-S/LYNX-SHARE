#pragma once

// Round 190zx (issue #526: a sample dragged from LYNX's Browser onto the Drum Rack did nothing, though the rack says it
// takes dropped samples): an editor that takes files dropped from the system (juce::FileDragAndDropTarget) takes the
// Browser's own drag the same way. The Browser drags inside the app with JUCE's DragAndDropContainer, which only asks
// DragAndDropTargets, so an editor that was only a FileDragAndDropTarget never heard of it. Mixed into such an editor
// (FPC, Slicex, DirectWave, Fruity Slicer), it answers the Browser's file drag with the editor's own file-drop calls:
// the same pads, zones and undo steps as a drop from the file manager.

#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/BrowserComponent.h"

namespace lynx::ui
{
class BrowserFileDropTarget : public juce::DragAndDropTarget
{
public:
    bool isInterestedInDragSource (const SourceDetails& details) override
    {
        auto* t = target();
        return t != nullptr && BrowserComponent::isBrowserDrag (details) && BrowserComponent::draggedFile (details).existsAsFile()
               && t->isInterestedInFileDrag (files (details));
    }
    void itemDragEnter (const SourceDetails& details) override
    {
        if (auto* t = target())
            t->fileDragEnter (files (details), details.localPosition.x, details.localPosition.y);
    }
    void itemDragMove (const SourceDetails& details) override
    {
        if (auto* t = target())
            t->fileDragMove (files (details), details.localPosition.x, details.localPosition.y);
    }
    void itemDragExit (const SourceDetails& details) override
    {
        if (auto* t = target())
            t->fileDragExit (files (details));
    }
    void itemDropped (const SourceDetails& details) override
    {
        if (auto* t = target())
            t->filesDropped (files (details), details.localPosition.x, details.localPosition.y);
    }

private:
    juce::FileDragAndDropTarget* target() { return dynamic_cast<juce::FileDragAndDropTarget*> (this); }
    static juce::StringArray files (const SourceDetails& details) { return { BrowserComponent::draggedFile (details).getFullPathName() }; }
};
} // namespace lynx::ui
