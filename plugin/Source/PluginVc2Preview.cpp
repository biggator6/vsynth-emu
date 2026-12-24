// A wave of the VC-2's library heard: see PluginVc2Preview.h (v811).  Checked by VSynthEmuVc2PlayTest (Vc2PlayPreview.cpp).
#include "PluginVc2Preview.h"
#include <chrono>
#include <thread>
#include <utility>

bool PluginVc2Preview::play(Sound sound) {
    if (sound.frames.empty() || sound.channels < 1) return false;
    ask(std::make_unique<const Asked>(Asked { std::move(sound), ++asks_ }));
    return true;
}

// What the audio thread sees changed first, then the last let go when no block can hold it: a block that starts after
// the change takes the new one before it plays
void PluginVc2Preview::ask(std::unique_ptr<const Asked> next) {
    live_.store(next.get());
    while (blockRuns_.load()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    asked_ = std::move(next);
}

int PluginVc2Preview::playing() const {
    return asked_ != nullptr && ended_.load() != asked_->id ? asked_->sound.number : 0;
}

XtPreview* PluginVc2Preview::taken() {
    const Asked* a = live_.load();
    const uint64_t id = a != nullptr ? a->id : 0;
    if (id != taken_) {
        player_.stop();
        if (a != nullptr) {
            const long frames = (long)(a->sound.frames.size() / (size_t)a->sound.channels);
            player_.start({ a->sound.frames.data(), a->sound.channels, frames }, 0, frames);
        }
        taken_ = id;
    } else if (id != 0 && !player_.playing()) {
        ended_.store(id);
    }
    return &player_;
}
