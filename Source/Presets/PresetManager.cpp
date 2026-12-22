#include "Presets/PresetManager.h"
#include "Plugin/PluginProcessor.h"
#include "Presets/FactoryPresets.h"

using namespace juce;
static const char* const kExt = ".polar83";

StringArray PresetManager::categories() { return StringArray::fromTokens(polar::kCategories, "|", ""); }
File PresetManager::defaultFolder() { return File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("POLAR 83").getChildFile("Presets"); }

Array<PresetManager::Entry> PresetManager::list(const String& category, const String& search) const {
    Array<Entry> out;
    auto accept = [&](const Entry& e, bool user) {
        if (category == "User" ? ! user : (category.isNotEmpty() && e.category != category)) return;
        if (search.isNotEmpty() && ! (e.name + " " + e.category + " " + e.description).containsIgnoreCase(search)) return;
        out.add(e);
    };
    int i = 0;
    for (const auto& f : polar::factoryPresets()) accept({ f.name, f.category, f.description, i++, {} }, false);
    auto files = folder().findChildFiles(File::findFiles, false, String("*") + kExt);
    files.sort();
    for (const auto& f : files) {
        ValueTree t;
        if (read(f, t).wasOk()) accept({ f.getFileNameWithoutExtension(), t.getProperty("category").toString(), t.getProperty("description").toString(), -1, f }, true);
    }
    return out;
}

Result PresetManager::read(const File& f, ValueTree& t) {
    if (f.getSize() > 8 * 1024 * 1024) return Result::fail("The file is too large to be a preset.");
    if (const auto xml = parseXML(f)) t = ValueTree::fromXml(*xml);
    return t.hasType("POLAR83") ? Result::ok() : Result::fail("This is not a POLAR 83 preset.");
}

Result PresetManager::write(const File& f, const Entry& e) {
    auto t = processor_.saveState();
    t.setProperty("category", e.category, nullptr);
    t.setProperty("description", e.description, nullptr);
    if (! f.getParentDirectory().createDirectory()) return Result::fail("The preset folder cannot be created.");
    const auto xml = t.createXml();
    return xml != nullptr && xml->writeTo(f) ? Result::ok() : Result::fail("The preset file cannot be written.");
}

bool PresetManager::load(const Entry& e) {
    if (e.factory >= 0) { loadFactory(e.factory); return true; }
    ValueTree t;
    if (read(e.file, t).failed()) return false;
    for (int i = 0; i < polar::kNumParams; ++i)                          // session settings stay as they are
        if (polar::isSessionParam(i))
            for (auto child : t) if (child.getProperty("id").toString() == polar::table::kRaw[i].id) child.setProperty("value", processor_.plain(i), nullptr);
    if (! processor_.loadState(t)) return false;
    current_ = e; sendChangeMessage();
    return true;
}

void PresetManager::loadFactory(int index) {
    const auto& all = polar::factoryPresets();
    if (! isPositiveAndBelow(index, static_cast<int>(all.size()))) return;
    processor_.loadFactory(index);
    const auto& f = all[static_cast<std::size_t>(index)];
    current_ = { f.name, f.category, f.description, index, {} };
    sendChangeMessage();
}

void PresetManager::step(int direction) {
    const auto all = list();
    int at = 0;
    for (int i = 0; i < all.size(); ++i) if (all.getReference(i).name == currentName()) { at = i; break; }
    if (! all.isEmpty()) load(all[(at + direction + all.size()) % all.size()]);
}

Result PresetManager::saveAs(const String& name, const String& category, const String& description, bool overwrite) {
    const auto clean = File::createLegalFileName(name.trim());
    if (clean.isEmpty()) return Result::fail("Enter a name first.");
    const auto f = folder().getChildFile(clean + kExt);
    if (f.existsAsFile() && ! overwrite) return Result::fail("A preset with this name already exists. Use SAVE to replace it.");
    const Entry e { clean, category, description, -1, f };
    const auto r = write(f, e);
    if (r.wasOk()) { current_ = e; sendChangeMessage(); }
    return r;
}

Result PresetManager::save() {
    if (current_.file == File()) return Result::fail("Factory presets are read-only. Use SAVE AS.");
    const auto r = write(current_.file, current_);
    if (r.wasOk()) sendChangeMessage();
    return r;
}

Result PresetManager::rename(const Entry& e, const String& newName) {
    const auto clean = File::createLegalFileName(newName.trim());
    if (e.factory >= 0) return Result::fail("Factory presets cannot be renamed.");
    if (clean.isEmpty()) return Result::fail("Enter a name first.");
    const auto target = folder().getChildFile(clean + kExt);
    if (target.exists()) return Result::fail("A preset with this name already exists.");
    if (! e.file.moveFileTo(target)) return Result::fail("The preset cannot be renamed.");
    if (current_.file == e.file) { current_.file = target; current_.name = clean; }
    sendChangeMessage();
    return Result::ok();
}

bool PresetManager::remove(const Entry& e) {
    if (e.factory >= 0 || ! e.file.isAChildOf(folder())) return false;
    const bool ok = e.file.moveToTrash();
    if (ok && current_.file == e.file) { current_.file = File(); }
    sendChangeMessage();
    return ok;
}

Result PresetManager::importFile(const File& f) {
    ValueTree t;
    const auto r = read(f, t);
    if (r.failed()) return r;
    if (! folder().createDirectory()) return Result::fail("The preset folder cannot be created.");
    const auto target = folder().getNonexistentChildFile(f.getFileNameWithoutExtension(), kExt, true);
    if (! f.copyFileTo(target)) return Result::fail("The preset cannot be copied.");
    load({ target.getFileNameWithoutExtension(), t.getProperty("category").toString(), t.getProperty("description").toString(), -1, target });
    return Result::ok();
}

Result PresetManager::exportFile(const File& f) {
    Entry e = current_; if (e.name.isEmpty()) e.name = f.getFileNameWithoutExtension();
    return write(f.withFileExtension(kExt), e);
}
