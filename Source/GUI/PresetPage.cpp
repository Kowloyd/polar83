#include "GUI/Page.h"

namespace {
class PresetPage : public Page, private juce::ChangeListener {
public:
    explicit PresetPage(PolarAudioProcessor& processor) : Page(processor) {
        section(0, 0, 220, 646, "CATEGORY"); section(228, 0, 430, 646, "PRESETS"); section(666, 0, 330, 646, "DETAILS");
        categories_.items = { "All" }; categories_.items.addArray(PresetManager::categories()); categories_.items.add("User");
        categories_.picked = [this](int i) { category_ = i == 0 ? juce::String() : categories_.items[i]; reload(); };
        presets_.picked = [this](int i) { chosen_ = i; show(); }; presets_.opened = [this](int i) { chosen_ = i; load(); };
        for (auto* l : { &categories_, &presets_ }) { addAndMakeVisible(l->box); l->box.setModel(l); l->box.setRowHeight(28); l->box.setOutlineThickness(0); }
        categories_.box.setBounds(12, 24, 196, 608); presets_.box.setBounds(240, 62, 406, 570);
        for (auto [e, hint, y] : { std::tuple<juce::TextEditor*, const char*, int> { &search_, "Search presets", 24 }, { &name_, "Name", 330 }, { &about_, "Description", 402 } }) { addAndMakeVisible(*e); e->setFont(theme::font(15)); e->setTextToShowWhenEmpty(hint, theme::dim.withAlpha(0.7f)); e->setBounds(y == 24 ? 240 : 680, y, y == 24 ? 406 : 302, 30); }
        about_.setBounds(680, 402, 302, 64); about_.setMultiLine(true); search_.onTextChange = [this] { reload(); };
        info_ = &add<Canvas>({ 678, 24, 306, 250 }); info_->changed = [] { return false; };
        info_->draw = [this](juce::Graphics& g, juce::Rectangle<float> r) {
            if (! juce::isPositiveAndBelow(chosen_, list_.size())) { theme::label(g, "Select a preset.", r, 14, theme::dim); return; } const auto& e = list_.getReference(chosen_);
            theme::label(g, e.name, r.removeFromTop(34), 21, theme::text, juce::Justification::left, true); theme::label(g, e.category + (e.factory >= 0 ? "   Factory" : "   User"), r.removeFromTop(22), 12.5f, theme::amber, juce::Justification::left);
            g.setColour(theme::text); g.setFont(theme::font(14.5f)); g.drawFittedText(e.description, r.withTrimmedTop(8).withHeight(120).toNearestInt(), juce::Justification::topLeft, 6, 1.0f);
        };
        add<Push>({ 678, 270, 150, 34 }, "LOAD", [this] { load(); }); add<Push>({ 832, 270, 150, 34 }, "SAVE", [this] { report(p.presets.save(), "Saved."); });
        decorate([](juce::Graphics& g) { theme::label(g, "SAVE AS / RENAME", { 680, 312, 302, 16 }, 11, theme::dim, juce::Justification::left); theme::label(g, "CATEGORY", { 680, 474, 80, 26 }, 11, theme::dim, juce::Justification::left); });
        target_ = &add<Push>({ 760, 474, 222, 28 }, "Cinematic", [this] { pickCategory(); }); saveCategory_ = "Cinematic"; name_.setBounds(680, 330, 302, 30); about_.setBounds(680, 366, 302, 100);
        add<Push>({ 678, 512, 150, 34 }, "SAVE AS", [this] { report(p.presets.saveAs(name_.getText(), saveCategory_, about_.getText(), false), "Saved."); });
        add<Push>({ 832, 512, 150, 34 }, "RENAME", [this] { if (valid()) report(p.presets.rename(list_[chosen_], name_.getText()), "Renamed."); });
        delete_ = &add<Push>({ 678, 550, 100, 34 }, "DELETE", [this] { remove(); });
        add<Push>({ 780, 550, 100, 34 }, "IMPORT", [this] { files(false); }); add<Push>({ 882, 550, 100, 34 }, "EXPORT", [this] { files(true); });
        status_ = &add<Canvas>({ 678, 592, 306, 40 }); status_->changed = [] { return false; }; status_->draw = [this](juce::Graphics& g, juce::Rectangle<float> r) { g.setColour(theme::amber); g.setFont(theme::font(13)); g.drawFittedText(message_, r.toNearestInt(), juce::Justification::centred, 2); };
        categories_.box.selectRow(0); p.presets.addChangeListener(this); reload();
    }
    ~PresetPage() override { p.presets.removeChangeListener(this); categories_.box.setModel(nullptr); presets_.box.setModel(nullptr); }
private:
    struct List : juce::ListBoxModel {
        juce::ListBox box; juce::StringArray items; std::function<void(int)> picked, opened; std::function<bool(int)> marked;
        int getNumRows() override { return items.size(); }
        void paintListBoxItem(int i, juce::Graphics& g, int w, int h, bool sel) override { if (sel) { g.setColour(theme::display); g.fillRoundedRectangle(2, 2, static_cast<float>(w) - 4, static_cast<float>(h) - 4, 3); } if (marked && marked(i)) theme::led(g, { 12, static_cast<float>(h) / 2 }, 3, theme::mint, true); theme::label(g, items[i], { 24, 0, static_cast<float>(w) - 30, static_cast<float>(h) }, 14.5f, theme::text, juce::Justification::centredLeft); }
        void selectedRowsChanged(int i) override { if (i >= 0 && picked) picked(i); }
        void listBoxItemDoubleClicked(int i, const juce::MouseEvent&) override { if (opened) opened(i); }
        void returnKeyPressed(int i) override { if (opened) opened(i); }
    };
    bool valid() const { return juce::isPositiveAndBelow(chosen_, list_.size()); }
    void changeListenerCallback(juce::ChangeBroadcaster*) override { reload(); }
    void reload() {
        list_ = p.presets.list(category_, search_.getText()); presets_.items.clear(); for (const auto& e : list_) presets_.items.add(e.name);
        presets_.marked = [this](int i) { return list_[i].name == p.presets.currentName(); }; chosen_ = presets_.items.indexOf(p.presets.currentName()); presets_.box.updateContent(); presets_.box.repaint();
        if (chosen_ >= 0) presets_.box.selectRow(chosen_); else presets_.box.deselectAllRows(); show();
    }
    void show() { if (valid()) { const auto& e = list_.getReference(chosen_); name_.setText(e.name, false); about_.setText(e.description, false); if (e.category.isNotEmpty()) { saveCategory_ = e.category; target_->setText(e.category); } } confirm_ = false; delete_->setText("DELETE"); info_->repaint(); }
    void load() { if (valid()) report(p.presets.load(list_[chosen_]) ? juce::Result::ok() : juce::Result::fail("The preset cannot be read."), "Loaded."); }
    void report(const juce::Result& r, const char* ok) { message_ = r.wasOk() ? juce::String(ok) : r.getErrorMessage(); status_->repaint(); }
    void remove() { if (! valid()) return; if (list_[chosen_].factory >= 0) { report(juce::Result::fail("Factory presets cannot be deleted."), ""); return; } if (! confirm_) { confirm_ = true; delete_->setText("SURE?"); return; } report(p.presets.remove(list_[chosen_]) ? juce::Result::ok() : juce::Result::fail("The preset cannot be deleted."), "Moved to the trash."); }
    void pickCategory() { juce::PopupMenu m; const auto c = PresetManager::categories(); for (int i = 0; i < c.size(); ++i) m.addItem(i + 1, c[i], true, c[i] == saveCategory_); m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target_), [safe = juce::Component::SafePointer<PresetPage>(this), c](int id) { if (safe != nullptr && id > 0) { safe->saveCategory_ = c[id - 1]; safe->target_->setText(c[id - 1]); } }); }
    void files(bool save) {
        chooser_ = std::make_unique<juce::FileChooser>(save ? "Export preset" : "Import preset", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(save ? p.presets.currentName() + ".polar83" : juce::String()), "*.polar83");
        const int mode = save ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting : juce::FileBrowserComponent::openMode;
        chooser_->launchAsync(mode | juce::FileBrowserComponent::canSelectFiles, [safe = juce::Component::SafePointer<PresetPage>(this), save](const juce::FileChooser& c) { const auto f = c.getResult(); if (safe == nullptr || f == juce::File()) return; safe->report(save ? safe->p.presets.exportFile(f) : safe->p.presets.importFile(f), save ? "Exported." : "Imported."); });
    }
    List categories_, presets_; juce::TextEditor search_, name_, about_; juce::Array<PresetManager::Entry> list_; juce::String category_, saveCategory_, message_; int chosen_ = -1; bool confirm_ = false;
    Canvas* info_ = nullptr; Canvas* status_ = nullptr; Push* target_ = nullptr; Push* delete_ = nullptr; std::unique_ptr<juce::FileChooser> chooser_;
};
} // namespace

std::unique_ptr<Page> makePresetPage(PolarAudioProcessor& p) { return std::make_unique<PresetPage>(p); }
