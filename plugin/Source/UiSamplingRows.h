#pragma once
// A SAMPLING page card's body (v723, out of UiSamplingPage.cpp as v722 had it): a switch a row, its name at its left, the
// knobs at the right, each one of PluginSampling's settings, made from a card's two tables; and under the switches any
// row its page adds.  What a setting needs before it does anything is its table's to say.
#include "PluginSampling.h"
#include "UiKnob.h"
#include "UiParts.h"
#include <functional>
#include <initializer_list>
#include <memory>
#include <span>
#include <vector>

class SamplingRows : public juce::Component {
public:
    using Setting = PluginSampling::Setting;
    using Live = bool (*)(const PluginSampling&);   // whether it does anything as the others are set
    struct SwitchDef {
        const char* name;
        Setting setting;
        std::initializer_list<const char*> choices;
        Live live;
    };
    struct DialDef {
        const char* name;
        Setting setting;
        juce::String (*text)(const PluginSampling&, int);
        Live live;
        bool hides = false;   // not shown while it does nothing, its place another's (v724); or else greyed
    };
    // `group`: the first radio group free for its switches, one each.  `changed`: after a switch is chosen
    SamplingRows(PluginSampling& s, std::span<const SwitchDef> switches, std::span<const DialDef> dials, int group,
                 const std::function<void()>& changed);

    static std::unique_ptr<Ui::Segmented> switchOf(const juce::StringArray& names, int group,
                                                   std::function<void(int)> chosen);
    static int widthOf(int choices) { return choices * kChoiceW; }
    void addRow(const char* name, std::unique_ptr<juce::Component> c, int width);
    int height() const;
    Ui::Segmented& choice(Setting s);
    juce::Slider& dial(Setting s);
    void show(bool rests);   // the settings as they are, none to be moved while it rests
    void resized() override;

private:
    struct Row {
        std::unique_ptr<juce::Label> name;
        std::unique_ptr<juce::Component> body;
        int width;
    };
    std::unique_ptr<Knob> knobOf(const DialDef& def);
    static constexpr int kChoiceW = 75;
    PluginSampling& sampling_;
    std::span<const SwitchDef> switchDefs_;
    std::span<const DialDef> dialDefs_;
    std::vector<Ui::Segmented*> switches_;   // of the first rows
    std::vector<Row> rows_;
    std::vector<std::unique_ptr<Knob>> knobs_;
};
