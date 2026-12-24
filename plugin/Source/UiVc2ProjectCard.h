#pragma once
// A card of what the XT keeps in a project's system files and the plugin in the session (v809, out of UiVc2MicCard, v807,
// as the chords' card needed the same): its title's "Read project's" button, which takes the browsed project's in for the
// session's, asking first where the session's own go.
#include "PluginProcessor.h"
#include "UiCard.h"
#include <functional>
#include <string>

class Vc2ProjectCard : public Card {
public:
    Vc2ProjectCard(VSynthEmuProcessor& p, const juce::String& title, const juce::String& what);
    virtual void refresh() = 0;   // the session's as it stands: the page's timer
    // The browsed project's in for the session's, not asked first (the button asks where the session's go)
    [[nodiscard]] bool readProject(std::string* why = nullptr);   // false, and why

protected:
    struct Press {
        const char* name;
        int width;
        const char* tip;
        std::function<void()> does;
    };
    juce::TextButton& press(Press b);   // a button on the title line
    juce::TextButton& pressToRead();    // the "Read project's" one
    virtual bool own() const = 0;       // the session's, not the factory's
    virtual bool readFrom(const juce::File& project, std::string* why) = 0;
    VSynthEmuProcessor& p_;

private:
    void askRead();
    void readOrSay();   // a window says why not
    const juce::String what_;   // "mic settings"
};
