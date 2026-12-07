// The XtSynth command line, xt_synth (XT_SYNTH_MAIN; out of XtSynth.cpp in v674, where it was one main): notes
// rendered through XtSynth with its knobs from the environment.  build.sh's xt_synth and ab.sh's renders are this
// program.  What main held as locals is here under the names its lines used; its parts, in the order main ran
// them: XtSynthCli.cpp (the arguments and the wave, the events, the render, and the settings' list),
// XtSynthCliKnobs.cpp (the knobs by group), XtSynthCliCosm.cpp (the COSMs').
#pragma once
#include "XtSynth.h"
#include <string>
#include <vector>

struct XtSynthCli {
    XtSynth syn;
    XtSynth::Controls c;
    std::string err;
    double host = 0.0;       // the host's rate, from the command line
    long frames = 0;         // how many to render
    double hostBpm = 0.0, hostPpq = 0.0;
    int hostMoving = 1;
    float noteVel = 1.0f;
    int bendValue = 8192;
    long bendAt = 0;
    XtSynth::Controls modLater;   // the knobs from frame modAt on
    long modAt = -1;
    struct Ev { long at; int note; bool on; };
    std::vector<Ev> ev;
    struct CcEv { long at; int number, value; };
    std::vector<CcEv> ccEv;
    struct Trip { long at; int x, y; };
    std::vector<Trip> trips;

    // The parts: 0, or the program's exit code when one could not go on
    int open(int argc, char** argv);          // the ROM, the wave encoded, the synth prepared
    int waves(int argc, char** argv);         // XT_WAVE1, XT_WAVE2
    int oscKnobs(int argc, char** argv);      // the envelopes, the LFO, the OSC, the TVA, the MOD, the tempo
    int osc2Knobs(int argc, char** argv);
    int playKnobs(int argc, char** argv);     // the levels, velocity, the loop, portamento, pitch and tuning, mono
    int cosmKnobs(int argc, char** argv);     // COSM 1 and COSM 2
    int controllers(int argc, char** argv);   // the bend, the Matrix, the assigns, the pressures, what changes later
    int events(int argc, char** argv);        // the controllers and the pad at frames, and the notes
    int render(int argc, char** argv);        // to the output file
    // A COSM's knobs, `sfx` "" for COSM 1 and "2" for COSM 2: its filters, its effects, then its Side Band Filters,
    // envelopes and LFO
    void cosmFilters(XtSynth::Controls::Cosm& m, const std::string& sfx);
    void cosmEffects(XtSynth::Controls::Cosm& m, const std::string& sfx);
    void cosmSources(XtSynth::Controls::Cosm& m, const std::string& sfx);
};

// The parts in main's order
inline constexpr int (XtSynthCli::* const kXtSynthCliParts[])(int, char**) = {
    &XtSynthCli::open,      &XtSynthCli::waves,     &XtSynthCli::oscKnobs,    &XtSynthCli::osc2Knobs,
    &XtSynthCli::playKnobs, &XtSynthCli::cosmKnobs, &XtSynthCli::controllers, &XtSynthCli::events,
    &XtSynthCli::render,
};
