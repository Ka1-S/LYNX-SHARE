#include "ui/WriteBlockedDialog.h"

#include "ui/DialogFrame.h"
#include "ui/FileChoosers.h"
#include "ui/I18n.h"
#include "ui/Theme.h"

namespace lynx::writeblocked
{
namespace
{
juce::Component::SafePointer<juce::Component> shown;
std::unique_ptr<juce::FileChooser> folderChooser;

constexpr bool onWindows() noexcept
{
#if JUCE_WINDOWS
    return true;
#else
    return false;
#endif
}
} // namespace

writeblock::Kind kindOf (const juce::File& target, writeblock::OsError code, const juce::String& errorText)
{
    using writeblock::Kind;
    if (code.failed())
        if (const auto k = writeblock::classify (code); k != Kind::other && k != Kind::none)
            return k;
    // (no code kept: the folder is tried; a folder that takes a file now leaves the text to tell)
    const auto folder = target.getParentDirectory();
    if (! folder.isDirectory())
        return Kind::missing;
    if (const auto probe = writeblock::probeFolder (folder.getFullPathName().toStdString()); probe.kind != Kind::none)
        return probe.kind;
    const auto fromText = writeblock::classifyText (errorText.toStdString());
    return fromText == Kind::none ? Kind::other : fromText;
}

juce::String titleFor (What what)
{
    switch (what)
    {
        case What::recording: return tr ("The recording could not be written");
        case What::project: return tr ("The project could not be saved");
        case What::exportFile: return tr ("The export could not be written");
    }
    return {};
}

juce::String messageFor (writeblock::Kind kind, const juce::File& target, bool windows)
{
    using writeblock::Kind;
    const auto folder = target.getParentDirectory().getFullPathName();
    switch (kind)
    {
        case Kind::blocked:
            return windows ? tr ("Windows blocked LYNX SHARE from writing to this folder:\n{0}\n\nThe usual cause is Controlled folder access "
                                 "(Windows Security › Virus & threat protection › Ransomware protection). It keeps apps it does not know out of "
                                 "Documents, Pictures, Music, Videos and Desktop. Allow LYNX SHARE there, or choose another folder.",
                                 { folder })
                           : tr ("LYNX SHARE has no permission to write to this folder:\n{0}\n\nChoose another folder, or give your user "
                                 "permission to write to this one.",
                                 { folder });
        case Kind::readOnly: return tr ("This drive or folder is read-only:\n{0}\n\nChoose another folder.", { folder });
        case Kind::diskFull: return tr ("The disk is full:\n{0}\n\nFree some space on it, or choose another folder.", { folder });
        case Kind::missing:
            return tr ("This folder can't be reached (a drive that was removed, or a network folder that is offline):\n{0}\n\nChoose another folder.",
                       { folder });
        case Kind::inUse: return tr ("Another program is using this file:\n{0}\n\nClose that program, or choose another folder.", { target.getFullPathName() });
        case Kind::none:
        case Kind::other: break;
    }
    return {};
}

juce::Component* openDialogForCheck()
{
    return shown.getComponent();
}

bool explain (What what, const juce::File& target, writeblock::Kind kind, std::function<void()> chooseAnother)
{
    if (! writeblock::explains (kind, writeblock::explain))
        return false;
    const auto choices = writeblock::choicesFor (kind, onWindows());
    auto* window = new ui::dialog::Dialog (titleFor (what), 480, juce::MessageBoxIconType::WarningIcon);
    window->setSentence (messageFor (kind, target, onWindows()));
    window->setComponentID ("writeBlocked.dialog");
    enum { close = 0, security = 1, another = 2 };
    if (choices.windowsSecurity)
        window->addDialogButton (tr ("Open Windows Security"), security, false, false).setComponentID ("writeBlocked.security");
    if (choices.chooseAnother && chooseAnother != nullptr)
        window->addDialogButton (tr ("Choose another folder"), another, true, false).setComponentID ("writeBlocked.another");
    window->addDialogButton (tr ("Close"), close, ! (choices.chooseAnother && chooseAnother != nullptr), true).setComponentID ("writeBlocked.close");
    shown = window;
    window->enterModalState (true, juce::ModalCallbackFunction::create ([chooseAnother] (int result) {
                                 if (result == security)
                                     juce::Process::openDocument (writeblock::windowsSecurityUri, {});
                                 else if (result == another && chooseAnother != nullptr)
                                     // (after the dialog is gone: a system file dialog then opens in front, issue #506)
                                     juce::MessageManager::callAsync (chooseAnother);
                             }),
                             true);
    return true;
}

bool explainExport (const juce::File& file, const juce::String& error)
{
    if (! writeblock::explain || file == juce::File())
        return false;
    const auto kind = kindOf (file, {}, error);
    return explain (What::exportFile, file, kind, openExportWindow != nullptr ? std::function<void()> ([] {
        if (openExportWindow != nullptr)
            openExportWindow();
    })
                                                                              : std::function<void()>());
}

void chooseRecordingFolder (std::function<void (const juce::File&)> done)
{
    folderChooser = ui::makeFileChooser (tr ("Choose a folder for the recordings"), juce::File::getSpecialLocation (juce::File::userHomeDirectory), {});
    ui::launchChooser (folderChooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                       [done] (const juce::FileChooser& c) {
                           const auto folder = c.getResult();
                           if (folder.isDirectory() && done != nullptr)
                               done (folder);
                       });
}
} // namespace lynx::writeblocked
