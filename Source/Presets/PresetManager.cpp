#include "../Plugin/PluginProcessor.h"
using namespace xahax;

juce::File PresetManager::userFolder()
{
    auto f = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    f = f.getChildFile ("Application Support");
   #endif
    return f.getChildFile ("XAHAX").getChildFile ("SILENCE").getChildFile ("Presets");
}
juce::File PresetManager::fileFor (const juce::String& n) { return userFolder().getChildFile (juce::File::createLegalFileName (n.trim()) + extension); }

juce::StringArray PresetManager::userPresets() const
{
    juce::StringArray a;
    for (auto& f : userFolder().findChildFiles (juce::File::findFiles, false, juce::String ("*") + extension)) a.add (f.getFileNameWithoutExtension());
    a.sortNatural(); return a;
}
void PresetManager::loadInit() { proc.applyPatch (Patch(), SilenceProcessor::Scope::Preset); name = "Init"; }
void PresetManager::loadFactory (int i)
{
    if (! juce::isPositiveAndBelow (i, kNumFactory)) return;
    Patch p; if (parsePatch (kFactory[i].data, p)) { proc.applyPatch (p, SilenceProcessor::Scope::Preset); name = kFactory[i].name; }
}
bool PresetManager::read (const juce::File& f)
{
    if (f.getSize() > 1 << 20) return false;
    const auto x = juce::parseXML (f); Patch p;
    if (x == nullptr || ! SilenceProcessor::patchFromXml (*x, p)) return false;
    proc.applyPatch (p, SilenceProcessor::Scope::Preset); name = f.getFileNameWithoutExtension(); return true;
}
bool PresetManager::loadUser (const juce::String& n) { return read (fileFor (n)); }
void PresetManager::step (int d)
{
    const auto user = userPresets(); const int total = kNumFactory + user.size(); int at = -1;
    for (int i = 0; i < kNumFactory; ++i) if (name == kFactory[i].name) at = i;
    if (at < 0 && user.contains (name)) at = kNumFactory + user.indexOf (name);
    at = at < 0 ? (d > 0 ? 0 : total - 1) : (at + d + total) % total;
    if (at < kNumFactory) loadFactory (at); else loadUser (user[at - kNumFactory]);
}
bool PresetManager::exportFile (const juce::File& f) const { return SilenceProcessor::patchToXml (proc.currentPatch())->writeTo (f); }
bool PresetManager::save (const juce::String& n)
{
    if (n.trim().isEmpty()) return false;
    // A user preset may not hide a factory preset of the same name.
    juce::String target = n.trim(); for (auto& f : kFactory) if (target.equalsIgnoreCase (f.name)) target << " (User)";
    if (! userFolder().createDirectory() || ! exportFile (fileFor (target))) return false;
    name = fileFor (target).getFileNameWithoutExtension(); return true;
}
bool PresetManager::rename (const juce::String& a, const juce::String& b)
{
    if (b.trim().isEmpty() || fileFor (b).existsAsFile() || ! fileFor (a).moveFileTo (fileFor (b))) return false;
    name = fileFor (b).getFileNameWithoutExtension(); return true;
}
bool PresetManager::remove (const juce::String& n) { return fileFor (n).existsAsFile() && fileFor (n).moveToTrash(); }
bool PresetManager::importFile (const juce::File& f)
{
    if (! read (f)) return false;
    return save (f.getFileNameWithoutExtension());
}
