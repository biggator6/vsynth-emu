// xt_fx's check of XtFxControl's start: every byte on the chip's bus and every wait, in order, against the firmware's own
// effect task run from its entry to its first wait for an event, then the first message and the input's routing.  The
// words a start leaves can't show this: much of what the start task writes is written again by the first message.
// XT_FX_MAIN only.
#ifdef XT_FX_MAIN
#include "XtFxCheckHand.h"

namespace xtfxcheck {
namespace {
void startAgainstTask(const char* rom, const HandImage& hand, const FxIds& fx) {
    auto bus = std::make_unique<BusBytes>();
    const XtFxControl control(rom, bus.get(), fx.image);
    std::vector<uint32_t> own;
    const auto task = std::make_unique<HandDriver>(rom, hand, &own);
    auto [different, first] = logsApart(own, bus->log);
    if (!control.ok()) different++;
    different += (size_t)wordsApart(bus->chip, task->chip);
    if (different && xtSwitch("XT_FX_FIRST"))
        std::printf("  %s's start: %zu entries against the task's %zu, first apart at %zu\n", fx.label, bus->log.size(),
                    own.size(), first);
    std::printf("%s's start against the firmware's task: %zu samples, %zu different\n", fx.label, own.size(),
                different);
}
} // namespace

void rom2Start(const char* rom) { startAgainstTask(rom, handRom2(), rom2Ids()); }
void rom4Start(const char* rom) { startAgainstTask(rom, handRom4(), vc2Ids()); }
} // namespace xtfxcheck
#endif
