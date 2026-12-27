#pragma once
// The editor's checks, VSynthEmuEditorTest's (EditorTest.cpp): what one state of the editor must be, and every visible
// control moved to see which parameter it sets.  Moved from PluginTest.cpp's main (v193), where they were its lambdas;
// TEST_UI_LAYOUT's sweeps of the tabbed editor went with it (v196).
#include "../Source/FxPanel.h"
#include "../Source/PluginProcessor.h"
#include "../Source/UiEditor.h"
#include "../Source/UiLook.h"
#include "../Source/UiMidiLearn.h"
#include <cstdio>
#include <functional>
#include <memory>
#include <set>
#include <vector>

inline bool isControl(juce::Component* c) {
    return dynamic_cast<juce::Label*>(c) || dynamic_cast<juce::Slider*>(c) || dynamic_cast<juce::ComboBox*>(c)
        || dynamic_cast<juce::Button*>(c);
}

// A control as a failure says it
inline juce::String controlName(juce::Component* c) {
    if (auto* l = dynamic_cast<juce::Label*>(c)) return "label \"" + l->getText() + "\"";
    if (auto* b = dynamic_cast<juce::Button*>(c)) return "button \"" + b->getButtonText() + "\"";
    if (auto* x = dynamic_cast<juce::ComboBox*>(c)) return "box \"" + x->getText() + "\" (" + x->getTitle() + ")";
    if (dynamic_cast<juce::Slider*>(c)) return "slider at " + c->getBounds().toString();
    return "component at " + c->getBounds().toString();
}

// JUCE squeezes a text to its minimum scale, then cuts it
inline bool cutShort(juce::Label& l) {
    const float scale = l.getMinimumHorizontalScale() > 0 ? l.getMinimumHorizontalScale() : 0.7f;
    return juce::GlyphArrangement::getStringWidth(l.getFont(), l.getText()) * scale > (float)(l.getWidth() - l.getBorderSize().getLeftAndRight());
}

inline juce::Label* boxLabelOf(juce::Component& c) {
    juce::Label* box = nullptr;
    for (juce::Component* ch : c.getChildren())
        if (auto* l = dynamic_cast<juce::Label*>(ch)) box = l;
    return box;
}

// The editor under test, what it has found and counted, and the checks and moves
struct LayoutCheck {
    VSynthEmuProcessor& p;
    std::unique_ptr<juce::AudioProcessorEditor> ed;
    FxPanel* panel = nullptr;
    juce::Viewport* view = nullptr;
    int errors = 0, states = 0, checked = 0, cosmTypes = 0;
    std::vector<juce::RangedAudioParameter*> params;
    std::set<juce::String> reached;

    // What check() and moveAll() walk: the editor, or, for D, the drawing its window scales (UI step 1)
    juce::Component* root = nullptr;
    MidiLearn::Menus* menus = nullptr;   // D's, its menus shown nowhere (v463)

    explicit LayoutCheck(VSynthEmuProcessor& proc)
        : LayoutCheck(proc, std::unique_ptr<juce::AudioProcessorEditor>(proc.createEditor())) {}
    LayoutCheck(VSynthEmuProcessor& proc, std::unique_ptr<juce::AudioProcessorEditor> e) : p(proc), ed(std::move(e)) {
        const std::vector<FxPanel*> panels = allOf<FxPanel>(*ed);   // D's FX page, under its drawing
        if (!panels.empty()) panel = panels.front();
        if (panel) for (juce::Component* ch : panel->getChildren()) if (auto* v = dynamic_cast<juce::Viewport*>(ch)) view = v;
        for (auto* prm : p.getParameters()) if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(prm)) params.push_back(r);
        if (auto* cosm = p.apvts.getParameter("cosmType")) cosmTypes = cosm->getNumSteps();   // the V-Synth's (v499)
        if (auto* d = dynamic_cast<SynthEditor*>(ed.get())) {
            menus = &d->learnMenus();
            menus->showWith([](const juce::PopupMenu&, juce::Component&, std::function<void(int)>) {});
        }
    }

    void fail(const juce::String& m) {
        if (++errors <= 40) std::fprintf(stderr, "layout: %s\n", m.toRawUTF8());
    }

    // Each visible parent under c: not into a control's own parts, nor the effects' rows, which TEST_FX_PANEL goes through
    void walk(juce::Component& c, const std::function<void(juce::Component&)>& visit) {
        visit(c);
        for (juce::Component* ch : c.getChildren())
            if (ch->isVisible() && !isControl(ch) && !dynamic_cast<juce::Viewport*>(ch)) walk(*ch, visit);
    }

    juce::Component* find(juce::Component& c, const std::function<bool(juce::Component*)>& is) {
        for (juce::Component* ch : c.getChildren()) {
            if (is(ch)) return ch;
            if (juce::Component* in = find(*ch, is)) return in;
        }
        return nullptr;
    }

    // The first T anywhere under the editor that `is`
    template <class T>
    T* firstOf(const std::function<bool(T&)>& is) {
        const auto match = [&](juce::Component* c) {
            auto* t = dynamic_cast<T*>(c);
            return t && is(*t);
        };
        return dynamic_cast<T*>(find(*ed, match));
    }
    // Every T under c, in the order the components hold them (D's panels, made one per instance, UI step 2)
    template <class T>
    static std::vector<T*> allOf(juce::Component& c) {
        std::vector<T*> found;
        for (juce::Component* ch : c.getChildren()) {
            if (auto* t = dynamic_cast<T*>(ch)) found.push_back(t);
            for (T* t : allOf<T>(*ch)) found.push_back(t);
        }
        return found;
    }
    juce::ComboBox* boxOf(const juce::String& item) {
        return firstOf<juce::ComboBox>([&](juce::ComboBox& x) { return x.getItemText(0) == item; });
    }
    juce::Button* buttonOf(const juce::String& text) {
        return firstOf<juce::Button>([&](juce::Button& b) { return b.getButtonText() == text; });
    }

    // The effects' list: its names and values at their defaults, on each type
    void checkList(const juce::String& where) {
        for (juce::Component* ch : view->getViewedComponent()->getChildren()) {
            if (!ch->isVisible()) continue;
            if (auto* l = dynamic_cast<juce::Label*>(ch)) {
                if (cutShort(*l)) fail(where + ": " + controlName(ch) + " is cut short");
            } else if (juce::Label* box = boxLabelOf(*ch); box && cutShort(*box)) {
                fail(where + ": the value " + controlName(box) + " is cut short");
            }
        }
    }

    // a card that isn't shown takes its controls with it, the title line's too, unless a card that is holds them
    void checkCards(juce::Component& c, const juce::String& where) {
        auto* pg = dynamic_cast<Ui::Page*>(&c);
        if (!pg) return;
        std::set<juce::Component*> held, hidden;
        for (const auto& card : pg->cards) {
            auto& into = card.shown && !card.shown() ? hidden : held;
            for (const auto& h : card.head) if (h.c) into.insert(h.c);
            for (const auto& r : card.rows) for (const auto& it : r.items) if (it.c) into.insert(it.c);
            for (juce::Component* x : card.extra) if (x) into.insert(x);
        }
        for (juce::Component* k : hidden)
            if (!held.count(k) && k->isVisible())
                fail(where + ": " + controlName(k) + " shows on a card that isn't shown");
    }

    // Whether a control's text is cut short: a label's, a box's or a slider's value (v190), a switch's as D draws it, the
    // pill and then its text, cut with dots where it doesn't fit (v202: it was LookAndFeel_V4's tick, which passed
    // "Beat K..." under the Time Trip pad)
    static bool textCut(juce::Component* k) {
        if (auto* l = dynamic_cast<juce::Label*>(k)) return cutShort(*l);
        if (dynamic_cast<juce::ComboBox*>(k) || dynamic_cast<juce::Slider*>(k)) {
            juce::Label* box = boxLabelOf(*k);
            return box && cutShort(*box);
        }
        auto* b = dynamic_cast<juce::ToggleButton*>(k);
        if (!b || b->getButtonText().isEmpty()) return false;   // a switch of no text (D's power dots) has none to cut
        const float room = (float)b->getWidth() - Look::switchPillW - Look::switchGap;
        return juce::GlyphArrangement::getStringWidth(Look::switchFont(), b->getButtonText()) > room;
    }

    void checkKids(juce::Component& c, const juce::String& where) {
        std::vector<juce::Component*> kids;
        for (juce::Component* ch : c.getChildren()) if (ch->isVisible() && !dynamic_cast<juce::ResizableCornerComponent*>(ch)) kids.push_back(ch);
        for (size_t i = 0; i < kids.size(); ++i) {
            juce::Component* k = kids[i];
            const juce::String at = where + ": " + controlName(k);
            ++checked;
            if (isControl(k) && k->getBounds().isEmpty()) fail(at + " has no size");
            if (!c.getLocalBounds().contains(k->getBounds())) fail(at + " is outside its parent");
            for (size_t j = i + 1; j < kids.size(); ++j)
                if (k->getBounds().intersects(kids[j]->getBounds())) fail(at + " is over " + controlName(kids[j]));
            if (textCut(k)) fail(at + " is cut short");
        }
    }

    void check(const juce::String& where) {
        ++states;
        walk(root ? *root : *ed, [&](juce::Component& c) {
            checkCards(c, where);
            checkKids(c, where);
        });
    }

    // Every control moved, and the parameters it changes put back
    juce::RangedAudioParameter* changedBy(const std::function<void()>& move) {
        std::vector<float> before;
        for (auto* r : params) before.push_back(r->getValue());
        move();
        juce::RangedAudioParameter* changed = nullptr;
        for (size_t i = 0; i < params.size(); ++i)
            if (params[i]->getValue() != before[i]) { changed = params[i]; reached.insert(params[i]->paramID); params[i]->setValueNotifyingHost(before[i]); }
        return changed;
    }

    // How a control is moved: none for what chooses what the others show, or isn't a parameter
    static std::function<void()> moverOf(juce::Component* k) {
        if (k->getProperties().contains(Look::editorsOwn)) return {};   // v721: a knob of the editor's own too
        if (auto* s = dynamic_cast<juce::Slider*>(k)) {
            const double to = s->getValue() == s->getMaximum() ? s->getMinimum() : s->getMaximum();
            return [s, to] { s->setValue(to, juce::sendNotificationSync); };
        }
        if (auto* x = dynamic_cast<juce::ComboBox*>(k)) {
            if (x->getProperties().contains(Look::editorsOwn)) return {};   // the MIC SETTING card's two (v807)
            return [x] { x->setSelectedItemIndex(x->getSelectedItemIndex() == 0 ? 1 : 0, juce::sendNotificationSync); };
        }
        auto* b = dynamic_cast<juce::Button*>(k);
        if (!b || (dynamic_cast<juce::TextButton*>(b) && !b->getClickingTogglesState())) return {};   // Load, ROM
        const juce::String text = b->getButtonText();
        if (text.startsWith("OSC ")) return {};   // which OSC the Time Trip column shows
        // what chooses what shows, or the editor's own, and no parameter: the FX page's buttons, the page bar's Keyboard
        // switch (v201), the V-Synth's pad Hold (v202; v453 by its property, as the VC-2's Pad Hold is a parameter); the
        // header's modes (v453) gone in v499
        static const juce::StringArray kChoosers { "MFX", "Chorus", "Reverb", "System", "Keyboard" };
        if (kChoosers.contains(text) || b->getProperties().contains(Look::editorsOwn)) return {};
        if (b->getRadioGroupId() != 0 && b->getToggleState()) return {};   // one of a pair: the other moves it
        return [b] { b->setToggleState(!b->getToggleState(), juce::sendNotificationSync); };
    }

    void moveAll(const juce::String& where) {
        std::vector<juce::Component*> controls;
        walk(root ? *root : *ed, [&](juce::Component& c) { for (juce::Component* ch : c.getChildren()) if (ch->isVisible() && isControl(ch) && !dynamic_cast<juce::Label*>(ch)) controls.push_back(ch); });
        for (juce::Component* k : controls) {
            const std::function<void()> move = moverOf(k);
            if (!move) continue;
            const double shown = shownOf(*k);
            if (juce::RangedAudioParameter* moved = changedBy(move)) asItsParameter(*k, *moved, shown, where);
            else fail(where + ": " + controlName(k) + " moves no parameter");
        }
    }
    // The control as its parameter (LayoutControls.cpp): v464, back where it was shown once the parameter is set back
    // as a host sets one (changedBy's); v463, learning for that parameter (MIDI learn, from its maker), a right-click,
    // the menu's, moving nothing
    void asItsParameter(juce::Component& k, const juce::RangedAudioParameter& moved, double shown,
                        const juce::String& where);
    static double shownOf(juce::Component& k);   // a slider's value, a box's chosen ID, a switch's state
    // A right-click on c as the editor gets one, c's own press then the editor's listener: a click, then a drag
    static void rightClick(juce::Component& c, MidiLearn::Menus& menus);

    // The mouse at a point of c, having gone down at `from`; pressed there, as a click sends it (D's page bar, path and
    // blocks, UI step 1); `dragged` as a drag past JUCE's few pixels sends it, not a click (v465, a bar's right-drag)
    static inline const juce::ModifierKeys rightButton { juce::ModifierKeys::rightButtonModifier };
    static juce::MouseEvent mouseAt(juce::Component& c, juce::Point<float> at, juce::Point<float> from,
                                    juce::ModifierKeys mods = {}, bool dragged = false) {
        using Src = juce::MouseInputSource;
        const juce::Time now = juce::Time::getCurrentTime();
        const Src mouse = juce::Desktop::getInstance().getMainMouseSource();
        return juce::MouseEvent(mouse, at, mods, Src::defaultPressure, Src::defaultOrientation, Src::defaultRotation,
                                Src::defaultTiltX, Src::defaultTiltY, &c, &c, now, from, now, 1, dragged);
    }
    static void pressAt(juce::Component& c, juce::Point<float> at) { c.mouseDown(mouseAt(c, at, at)); }
    // A press at `from`, a drag to `to` and the release there (D's envelope points, UI step 3)
    static void dragFrom(juce::Component& c, juce::Point<float> from, juce::Point<float> to) {
        c.mouseDown(mouseAt(c, from, from));
        c.mouseDrag(mouseAt(c, to, from));
        c.mouseUp(mouseAt(c, to, from));
    }
};
