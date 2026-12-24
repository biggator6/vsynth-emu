// VSynthEmuEditorTest's checks of the VC-2 mode (EditorTest.h; v453; research/UI_DESIGN_VC2.md, "7. What building it
// takes"): the header's switch and the session's mode; each page and each block at three sizes; for each zone, chosen by
// the path's chips, each OSC's and COSM's panel on every face, each block's SELECTED and DETAILS on every face, the Time
// Trip column and AMP moving their own instance's parameters alone, the zone's and the patch's; each Matrix Control and
// zone cell its own; and (v474) no INIT on the header, the VC-2 mode having none.
#include "EditorTest.h"
#include "TestControls.h"
#include "../Source/PluginVc2Params.h"
#include "../Source/PluginVc2Save.h"
#include "../Source/UiModPage.h"
#include "../Source/UiPatchBox.h"
#include "../Source/UiVc2Kinds.h"
#include "../Source/UiVc2Text.h"
#include "../Source/UiZonesPage.h"
#include <set>

namespace {

using Blocks::Kind;
constexpr int kCurrentZone = 0x140, kMatrixFirst = 0x16a, kMatrixLast = 0x191, kMatrixStride = 5, kFirstUpper = 0x141;
constexpr int kOscType = 0x2e5, kCosmType = 0x463, kOscKnobs = OscPanel::kBig + OscPanel::kSmall;
// v704: the PCM face (OSC Type 1), its Wave Number (0x2fe) at two waves of the library, and the OSC panel checked, an
// example: the panels are one template
constexpr int kWaveNumber = 0x2fe, kOscChecked = 0;
constexpr float kPcmFace = 1.0f, kWaveOne = 1.0f, kWaveTwo = 2.0f;

// A VC-2 host ID read back: its rom.4 ID, zone and COSM, and whether it is a zone's (its zone 2 twin is in the set)
struct HostId {
    int rom = -1, zone = 0, cosm = 0;
    bool zoned = false;
};
HostId hostIdOf(const juce::String& id, const std::set<juce::String>& set) {
    HostId h;
    h.rom = Vc2Text::romIdOf(id);
    if (h.rom < 0) return h;
    const juce::String head = id.upToFirstOccurrenceOf("_", false, false).substring(kVc2ParamPrefix.length());
    h.zone = head.contains("z2") ? 1 : 0;
    h.cosm = head.contains("c2") ? 1 : 0;
    h.zoned = set.count(vc2HostParamId(h.rom, 1, h.cosm)) != 0;
    return h;
}

// A zone's instance of a kind as an owner: its own parameters are the zone's of that instance; the patch's and the
// system's (Pad Mode and Hold, the Matrix's) every instance's; another zone's, or another instance's, none of its own
Owner vc2Owner(Kind kind, int index, int zone, const std::set<juce::String>& set) {
    const auto instance = [kind, index, zone, &set](const juce::String& id) {
        const HostId h = hostIdOf(id, set);
        if (h.rom < 0) return -1;
        if (!h.zoned) return index;
        if (h.zone != zone) return -1;
        return kind == Kind::mod || kind == Kind::amp ? 0 : Vc2Blocks::whichInstance(kind, h.rom, h.cosm);
    };
    return { {}, 2, index, instance };
}

// v804: Save…'s menu's own rows, through the box on the factory project: Compare plays another patch and the box says so,
// what's saved meanwhile is the edit under its own name, and it's back once saved
void boxCompares(SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check) {
    PatchBox* box = LayoutCheck::allOf<PatchBox>(ed.drawing()).front();
    const std::vector<SaveChoice> rows = box->saving().more;
    if (rows.size() != 3 || rows[0].under.empty()) return check(false, "the VC-2's menu should have its three rows");
    const std::vector<uint8_t> edit = p.vc2Play().current();
    const juce::String name = p.vc2PatchName();
    const auto says = [box] {
        const auto labels = LayoutCheck::allOf<juce::Label>(*box);
        return std::ranges::any_of(labels, [](juce::Label* x) { return x->getText().startsWith("comparing"); });
    };
    rows[0].under.back().act();
    check(says() && p.vc2Play().current() != edit, "Compare should play the patch chosen, and the box say so");
    const PatchSaving s = box->saving();
    check(s.name == name && s.more.size() == 4, "while it compares the edit is what's saved, and there's a way back");
    const juce::TemporaryFile saved(".p02");
    std::string why;
    const bool wrote = s.save(s.name, saved.getFile(), &why);
    check(wrote && p.vc2Play().current() == edit, "saving should save the edit and play it: " + why);
    box->refresh();
    check(!says() && p.vc2PatchName() == name, "and the box should be back on it");
    rows[0].under.back().act();
    p.applyVc2Patch("From a host", edit);
    box->refresh();
    check(!says() && box->saving().more.size() == 3, "a patch a host puts over the one compared should end Compare");
}

// Every one of a page's controls of a run of IDs, an instance `stride` apart (a Matrix Control's, a zone's split)
Owner runOwner(int first, int last, int stride, int index, int count) {
    const auto instance = [first, last, stride](const juce::String& id) {
        const int rom = Vc2Text::romIdOf(id);
        return rom >= first && rom <= last ? (rom - first) / stride : -1;
    };
    return { {}, count, index, instance };
}

// Each OSC panel on each of its four faces, each COSM panel on each of its seventeen: its table's knobs, its own
void rack(LayoutCheck& l, SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check, int zone,
          const std::set<juce::String>& set) {
    Vc2SynthPage& page = ed.vc2Synth();
    const auto oscs = LayoutCheck::allOf<OscPanel>(page);
    const auto cosms = LayoutCheck::allOf<CosmPanel>(page);
    check(oscs.size() == Blocks::kOscs && cosms.size() == Blocks::kCosms, "the VC-2 rack hasn't a panel an instance");
    const juce::String z = "zone " + juce::String(zone + 1) + " ";
    for (size_t i = 0; i < oscs.size(); ++i) {
        const juce::String typeId = vc2HostParamId(Vc2Blocks::instanceId(Kind::osc, (int)i, kOscType), zone, 0);
        eachFace(p, typeId, oscs[i]->faces(), [&](int face) {
            page.refresh();
            const juce::String where = z + "OSC " + juce::String((int)i + 1) + " face " + juce::String(face);
            l.check(where);
            check(visibleKnobs(*oscs[i]) == kOscKnobs, (where + " misses a knob").toStdString());
            movesOwn(l, *oscs[i], where, vc2Owner(Kind::osc, (int)i, zone, set), check);
        });
    }
    for (size_t c = 0; c < cosms.size(); ++c) {
        eachFace(p, vc2HostParamId(kCosmType, zone, (int)c), cosms[c]->faces(), [&](int face) {
            page.refresh();
            const juce::String where = z + "COSM " + juce::String((int)c + 1) + " face " + juce::String(face);
            l.check(where);
            check(visibleKnobs(*cosms[c]) == cosms[c]->knobsOf(face), (where + " misses a knob").toStdString());
            movesOwn(l, *cosms[c], where, vc2Owner(Kind::cosm, (int)c, zone, set), check);
        });
    }
    for (TripColumn* trip : LayoutCheck::allOf<TripColumn>(page))
        for (int osc = 0; osc < TripColumn::kOscs; ++osc) {
            trip->follow(osc);
            movesOwn(l, *trip, z + "the pad following OSC " + juce::String(osc + 1),
                     vc2Owner(Kind::osc, osc, zone, set), check);
        }
    for (AmpPanel* amp : LayoutCheck::allOf<AmpPanel>(page))
        movesOwn(l, *amp, z + "AMP", vc2Owner(Kind::amp, 0, zone, set), check);
}

// v704: an OSC panel on PCM draws again when its Wave Number moves: what its display is drawn from moves with it
void pcmDisplayFollows(SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check, int zone, int osc) {
    const auto panels = LayoutCheck::allOf<OscPanel>(ed.vc2Synth());
    if (panels.size() <= (size_t)osc) return;   // said by rack()
    const auto id = [&](int rom) { return vc2HostParamId(Vc2Blocks::instanceId(Kind::osc, osc, rom), zone, 0); };
    const auto drawnAt = [&](float wave) {
        juce::String from;
        withParams(p, { { id(kOscType), kPcmFace }, { id(kWaveNumber), wave } }, [&] {
            ed.vc2Synth().refresh();
            from = panels[(size_t)osc]->drawnFrom();
        });
        return from;
    };
    const juce::String one = drawnAt(kWaveOne), two = drawnAt(kWaveTwo);
    check(one.isNotEmpty() && one != two, "the VC-2 OSC's PCM display should follow its Wave Number: drawn from \""
                                              + one.toStdString() + "\", then \"" + two.toStdString() + "\"");
    ed.vc2Synth().refresh();
}

// Each block's SELECTED (each envelope's tab, its LFO, what reaches it) and DETAILS on every face, its own
void lower(LayoutCheck& l, SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check, int zone,
           const std::set<juce::String>& set) {
    const Blocks::Path path = Vc2Blocks::path(zone);
    for (int block = 0; block < Blocks::kCount; ++block) {
        ed.select(block);
        LowerPanel& panel = ed.vc2Synth().lower();
        const Blocks::Block& b = path[(size_t)block];
        const Owner own = vc2Owner(b.kind, b.index, zone, set);
        const juce::String where = "zone " + juce::String(zone + 1) + " " + Blocks::blockName(b);
        panel.showView(LowerPanel::View::selected);
        if (EnvelopeView* env = panel.envelopes(block))
            for (int e = 0; e < env->count(); ++e) {
                env->showEnvelope(e);
                movesOwn(l, *env, where + " envelope " + juce::String(e), own, check);
            }
        for (juce::Component* c : { (juce::Component*)panel.lfo(block), (juce::Component*)panel.routes(block) })
            if (c != nullptr) movesOwn(l, *c, where + " SELECTED", own, check);
        panel.showView(LowerPanel::View::details);
        DetailsView& details = panel.details(block);
        eachFace(p, Blocks::typeIdOf(b), details.faces(), [&](int face) {
            details.refresh();
            const juce::String at = where + " DETAILS " + juce::String(face);
            l.check(at);
            check(details.made(face) == DetailsView::rows(b, face), (at + " misses a control").toStdString());
            movesOwn(l, details, at, own, check);
        });
        panel.showView(LowerPanel::View::selected);
    }
}

// The other pages: each laid out and moved; each Matrix Control and each zone's split its own
void pages(LayoutCheck& l, SynthEditor& ed, TestChecks& check, const std::function<void()>& sizes) {
    for (int page = 1; page < (int)Blocks::kVc2Pages.size(); ++page) {
        ed.showPage(page);
        const juce::String name = juce::String("VC-2 ") + Blocks::kVc2Pages[(size_t)page];
        check(ed.pageView(page) != nullptr && ed.pageView(page)->isVisible(), (name + " doesn't show").toStdString());
        sizes();
        l.check(name);
        l.moveAll(name);
    }
    if (auto* mod = dynamic_cast<ModulationPage*>(ed.pageView(Blocks::kVc2ModulationPage))) {
        check(!mod->hasMsm(), "the VC-2's MODULATION has a Multi Step Modulator");
        for (int m = 0; m < Matrix::kControls; ++m)
            movesOwn(l, mod->matrix().row(m), "VC-2 Matrix Control " + juce::String(m + 1),
                     runOwner(kMatrixFirst, kMatrixLast, kMatrixStride, m, Matrix::kControls), check);
        check(mod->assigns().made() == 16, "the VC-2's assigns, Beam Type and Breath should be 16 controls");
    }
    if (auto* zones = dynamic_cast<ZonesPage*>(ed.pageView(Blocks::kVc2ZonesPage))) {
        ed.showPage(Blocks::kVc2ZonesPage);
        for (int z = 0; z < kXtZones; ++z)
            movesOwn(l, zones->cell(z), "VC-2 zone cell " + juce::String(z + 1),
                     runOwner(kFirstUpper, kFirstUpper + kXtZones - 1, 1, z, kXtZones), check);
    }
}

}

void vc2Checks(LayoutCheck& l, SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check,
               const std::function<void()>& sizes) {
    // v499: the editor in its processor's mode from the start, the switch gone and the V-Synth's pages made nowhere
    check(ed.vc2() && p.mode() == PluginMode::vc2, "the VC-2's processor should make the VC-2's editor");
    check(l.buttonOf("VC-2") == nullptr && l.buttonOf("V-SYNTH") == nullptr, "the header's mode switch is still there");
    check(l.panel == nullptr, "the VC-2's editor has the V-Synth's FX page");   // FxPanel, the V-Synth's alone
    PageBar* bar = l.firstOf<PageBar>([](PageBar&) { return true; });
    juce::StringArray names;
    for (const char* name : Blocks::kVc2Pages) names.add(name);
    check(bar != nullptr && bar->names() == names, "the page bar doesn't name the VC-2's pages");
    std::set<juce::String> set;
    for (const Vc2HostParam& h : vc2HostParams()) set.insert(h.paramId);
    const int was = Controls::paramValue(p.apvts, vc2HostParamId(kCurrentZone, 0, 0));
    for (int zone = 0; zone < Vc2Blocks::kZones; ++zone) {
        ed.showPage(Blocks::kSynthPage);
        PathBar& path = ed.vc2Synth().path();   // the zone's chip pressed: Current Zone, then the page made again
        const auto chips = path.laidOut().zones;
        check(chips.size() == (size_t)Vc2Blocks::kZones, "the VC-2 path hasn't a chip a zone");
        if (chips.size() > (size_t)zone) LayoutCheck::pressAt(path, chips[(size_t)zone].r.getCentre().toFloat());
        ed.vc2Synth().refresh();
        const bool chosen = Controls::paramValue(p.apvts, vc2HostParamId(kCurrentZone, 0, 0)) == zone;
        check(chosen && ed.vc2Synth().zone() == zone, "a press on a zone's chip doesn't choose it");
        if (chosen && zone > 0) l.reached.insert(vc2HostParamId(kCurrentZone, 0, 0));   // the chips are its control
        for (int block = 0; block < Blocks::kCount; ++block) {
            ed.select(block);
            sizes();
        }
        rack(l, ed, p, check, zone, set);
        lower(l, ed, p, check, zone, set);
        l.moveAll("VC-2 SYNTH, zone " + juce::String(zone + 1));   // the path's Structure besides
    }
    setParam(p, vc2HostParamId(kCurrentZone, 0, 0), (float)was);
    ed.vc2Synth().refresh();
    pcmDisplayFollows(ed, p, check, ed.vc2Synth().zone(), kOscChecked);   // v704
    pages(l, ed, check, sizes);
    ed.showPage(Blocks::kSynthPage);
    check(!seen(l.buttonOf("INIT"), ed), "INIT is the V-Synth's: the VC-2 mode has none");   // v474
    check(seen(l.buttonOf("Save..."), ed), "Save... should be on the VC-2's header");         // v802
    const juce::TemporaryFile saved(".p02");
    std::string why;
    check(saveVc2Patch(p, "Named here", saved.getFile(), &why), "the VC-2's patch should save: " + why);
    for (PatchBox* box : LayoutCheck::allOf<PatchBox>(ed.drawing())) box->refresh();
    check(seen(l.firstOf<juce::Label>([](juce::Label& x) { return x.getText() == "Named here"; }), ed),
          "the patch box should show a saved patch's name");
    boxCompares(ed, p, check);   // v804
    vc2CosmCurveChecks(ed, p, check);   // v692
}
