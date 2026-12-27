#!/usr/bin/env python3
# mutate_panel.py [--editor] [name ...]: planted errors in the effects' panel, the values' text, the processor's wiring of them and the editor's layout (--editor: the editor- plants besides the names given),
# each built into the test that should show it and run with its settings (VSynthEmuTest, or a test of its own: VSynthEmuEditorTest for the editor's layout, v196); about 30 s each, one at a time, and it edits
# the sources in place while it does, restoring them.  One line each, written as it ends: caught, MISSED, or ERROR.  Builds in its own folder (panel_build.py, v660: no link-time optimisation, nothing installed; configured and built whole on its first run), and needs analysis/test_files.
import os, subprocess, sys
from pathlib import Path
import mutlist
from panel_build import build, program   # its own build folder, without link-time optimisation (v660)
sys.stdout.reconfigure(line_buffering=True)   # v660: each plant's line in the log as it ends, not all at the run's end
REPO = os.path.abspath(os.path.dirname(os.path.abspath(__file__)) + '/../..')
os.chdir(REPO)
FP='plugin/Source/FxPanel.cpp'; XV='plugin/Source/XtFxControl.cpp'; UP='plugin/Source/UiParts.h'
PE = 'plugin/Source/PluginEffects.cpp'   # the effects' tick, from PluginProcessor.cpp (v172)
VT = 'plugin/Source/XtFxValueText.cpp'   # the values' text, from XtFxControl.cpp (v199)
PS = 'plugin/Source/PluginState.cpp'     # the session's state, from PluginProcessor.cpp (v172)
XR = 'plugin/Source/XtSynthRom.cpp'      # the image the process plays from, its last path from PluginProcessor.cpp (v173)
SW = 'plugin/Source/XtSwitches.h'        # the harnesses' research switches, none read by the plugin's builds (v174)
FM = 'plugin/Source/XtFwMachine.cpp'     # the machine XtFirmware's routines run on, and how long a call may (v175)
EN = 'plugin/Source/PluginEncodes.cpp'   # a wave's encode, from PluginProcessor.cpp (v185)
CR, CW = 'plugin/Source/PluginControlsRead.cpp', 'plugin/Source/PluginControlsWrite.cpp'   # xtControls, setControls (v190)
CC, O2 = 'plugin/Source/PluginCosmControls.cpp', 'plugin/Source/PluginOsc2Controls.cpp'   # their COSM and OSC 2 parts (v190)
PO = 'plugin/Source/PluginParamsOsc.cpp'   # OSC parameters (v190)
PZ, PF = 'plugin/Source/PluginZones.cpp', 'plugin/Source/PluginPatchFiles.cpp'   # a patch's zones, its waves' files (v195)
PR = 'plugin/Source/PluginProcess.cpp'   # processBlock, from PluginProcessor.cpp (v201)
PA = 'plugin/Source/PluginPatchApply.cpp'   # a patch applied, from PluginProcessor.cpp (v683; NOTEXT until v707)
PP = 'plugin/Source/PluginPatchParts.cpp'   # a patch's parts onto the processor, from PluginPatchApply.cpp (v736)
PL = 'plugin/Source/FxParamList.cpp'   # the effects' list, from FxPanel.cpp (v801)
TEXT='''    row.value.textFromValueFunction = [this, p](double v) {
        return juce::String(source_.text(p, (int)std::lround(v)));
    };
'''
TYPE='''    row.value.valueFromTextFunction = [this, &row, p](const juce::String& typed) {
        const auto text = [this, &p](int v) { return source_.text(p, v); };
        const int now = (int)std::lround(row.value.getValue());
        return (double)xtValueOfText(text, p.low, p.high, typed.toStdString(), now);
    };
'''
RANGE='    row.value.setRange(p.low, p.high, 1.0);\n'
MUTS=[
 # The editor's layout by VSynthEmuEditorTest, and TEST_FX_PANEL (v196: the plants on today's editor went with its
 # files; D's are panel_muts.txt's editor- lines)
 ('patch-vari-read',CR,'{ Params::kVari, &Controls::vari, overHalf }','{ Params::kVari, &Controls::vari, [](float) { return true; } }','patch'),   # its row: v664
 ('patch-vari2-read',CR,'{ Params::kVari, &Osc::vari, overHalf }','{ Params::kVari, &Osc::vari, [](float) { return true; } }','patch'),
 ('patch-vari-write',CW,'    set(Params::kVari, c.vari ? 1 : 0);','    ;','patch'),
 ('lite-own',EN,'own = w.ownType == 0 || w.ownType == 1','own = w.ownType == 1','lite'),
 ('lite-choice',EN,'kTypeOfChoice[] = { 1, 3, 5, 0 };','kTypeOfChoice[] = { 1, 3, 5, 5 };','lite-pick'),
 ('lite-riff',PF,' || !std::memcmp(head + i, "vpsc", 4)) return true;',') return true;','lite'),   # isVSynthWave, moved in v600
 ('patch-start-read',CR,'{ Params::kStartOffset, &Controls::startOffset }','{ Params::kStartOffset, &Controls::startOffset, [](float) { return 0; } }','patch'),
 ('patch-start2-read',CR,'{ Params::kStartOffset, &Osc::startOffset }','{ Params::kStartOffset, &Osc::startOffset, [](float) { return 0; } }','patch'),
 ('patch-start-write',CW,'    set(Params::kStartOffset, (float)startOffsetParam(c.startOffset));','    ;','patch'),
 ('patch-start2-write',CW,'        set(oscId(1, Params::kStartOffset), (float)startOffsetParam(c.osc2.startOffset));','        ;','patch'),
 ('editor-row-gap',UP,'rowGap = 4','rowGap = -8','layout'),
 # The FX page's cards
 ('editor-fx-seg',FP,'pageSeg_.onChange = [this](int i) { showPage(i); };',';','layout'),
 ('editor-fx-seg-follow',FP,'pageSeg_.setIndex(page_);',';','layout'),
 ('editor-fx-always',FP,'show(chorus_, page_ == 1);','show(chorus_, true);','layout'),
 ('editor-fx-never',FP,'show(reverb_, page_ == 2);','show(reverb_, false);','layout'),
 ('editor-fx-system-never',FP,'const bool sys = page_ == 3;','const bool sys = false;','layout'),
 ('editor-fx-no-levels',FP,'for (auto& l : b.levels) c.rows.push_back(row(l->label, l->slider));',';','layout'),
 ('editor-fx-names',PL,'kNameW = 130','kNameW = 30','layout'),
 ('editor-fx-left',FP,'kLeftW = 250','kLeftW = 100','layout'),
 ('editor-fx-fill',UP,'const int h = c.fill ? juce::jmax(0, area.getBottom() - y[juce::jmax(0, c.col)]) : heightOf(c);','const int h = heightOf(c);','layout'),
 ('editor-fx-same-place',FP,'if (page > 0) c.sameAs = firstCard;',';','layout'),
 ('panel-no-set',PL,'source_.set(row.id, (int)std::lround(row.value.getValue()));',';','panel'),
 ('panel-range',PL,'row.value.setRange(p.low, p.high, 1.0);','row.value.setRange(p.low, p.high + 1, 1.0);','panel'),
 ('panel-value',PL,'row->value.setValue(source_.get(row->id, row->def), juce::dontSendNotification);','row->value.setValue(row->def, juce::dontSendNotification);','panel'),
 ('panel-no-follow',PL,'row->value.setValue(source_.get(row->id, row->def), juce::dontSendNotification);',';','panel'),
 ('panel-name',PL,'row.name.setText(p.name, juce::dontSendNotification);','row.name.setText(p.name + " ", juce::dontSendNotification);','panel'),
 ('panel-stale-type',FP,'if (page != shownPage_ || type != shownType_) {','if (page != shownPage_) {','panel'),
 ('panel-stale-page',FP,'if (page != shownPage_ || type != shownType_) {','if (type != shownType_) {','panel'),
 ('panel-eq-page',FP,'page == 3 ? cat.eq :','page == 3 ? cat.mfx[1] :','panel'),
 ('panel-wrong-type',FP,'page == 1 ? chorus_.type.getSelectedItemIndex() : page == 2 ? reverb_.type.getSelectedItemIndex() : 0;','page == 1 ? reverb_.type.getSelectedItemIndex() : page == 2 ? chorus_.type.getSelectedItemIndex() : 0;','panel'),
 ('panel-extra-row',PL,'const bool shown = i < params.size();','const bool shown = true;','crash-or-panel'),
 ('panel-grid-height',PL,'grid_.setSize(width, juce::jmin(down, shown_) * kParamH);','grid_.setSize(width, 10);','panel'),
 # The text in the box: the panel's side
 ('box-no-text',PL,TEXT,'','panel'),
 ('box-wrong-id',FP,'values->text(q.id, value)','values->text(q.id + 1, value)','panel'),
 ('box-order',PL,TEXT+TYPE+RANGE,RANGE+TEXT+TYPE,'panel'),
 ('box-no-typing',PL,TYPE,'','panel'),
 ('box-typing-lost',PL,'p.high, typed.toStdString(), now)','p.high, std::string(), now)','panel'),
 ('box-typing-range',PL,'xtValueOfText(text, p.low, p.high,','xtValueOfText(text, p.low, p.high - 1,','panel'),
 ('gain-no-text',FP,'gain.textFromValueFunction = [values = cat.values](double v) { return juce::String(values->text(kOutputGain, (int)std::lround(v))); };',';','panel'),
 ('gain-wrong-id',FP,'constexpr int kOutputGain = 0x76;','constexpr int kOutputGain = 0x3e;','panel'),
 ('gain-no-update',FP,'gain.updateText();',';','panel'),
 # The text itself
 ('text-no-values',XV,'cat.values = std::make_shared<XtFxValueText>(romPath);',';','crash-or-panel'),
 ('text-with-unit',VT,'(uint32_t)value, 0 }, kSp, &at, kTextSteps','(uint32_t)value, 1 }, kSp, &at, kTextSteps','panel'),
 ('text-value',VT,'(uint32_t)value, 0 }, kSp, &at, kTextSteps','(uint32_t)value + 1, 0 }, kSp, &at, kTextSteps','crash-or-panel'),
 ('text-id',VT,'{ format, (uint32_t)value, 0 }, kSp, &at, kTextSteps','{ format + 1, (uint32_t)value, 0 }, kSp, &at, kTextSteps','panel'),
 ('time-room1',VT,'case 0x814: case 0x815:','case 0x815:','panel'),
 ('time-room1-hi',VT,'case 0x814: case 0x815:','case 0x814:','panel'),
 ('time-room2',VT,'        case 0x828:                                                                     // Room 2\'s\n','','panel'),
 ('time-room3',VT,'        case 0x839:                                                                     // Room 3\'s\n','','panel'),
 ('time-hall1',VT,'case 0x84b: case 0x84c:','case 0x84c:','panel'),
 ('time-hall1-hi',VT,'case 0x84b: case 0x84c:','case 0x84b:','panel'),
 ('time-hall2',VT,'        case 0x861:                                                                     // Hall 2\'s\n','','panel'),
 ('time-hall3',VT,'        case 0x872:                                                                     // Hall 3\'s\n','','panel'),
 ('time-garage',VT,'        case 0x884:                                                                     // Garage\'s\n','','panel'),
 ('time-plate',VT,'case 0x896: case 0x897:','case 0x897:','panel'),
 ('time-plate-hi',VT,'case 0x896: case 0x897:','case 0x896:','panel'),
 ('time-short-table',VT,'kReverbTime = 0x894b2bf0;','kReverbTime = 0x894b2ba0;','panel'),
 ('time-truncated',VT,'(at * 100 + 22050) / 44100','(at * 100) / 44100','panel'),
 ('time-rate',VT,'(at * 100 + 22050) / 44100','(at * 100 + 24000) / 48000','panel'),
 ('time-digit',VT,'(hundredths % 100 < 10 ? "0" : "")','""','panel'),
 ('time-unit',VT,'+ std::to_string(hundredths % 100) + " " + unit(id);','+ std::to_string(hundredths % 100);','panel'),
 ('lent-hall2-size',VT,'case 0x864: return 0x82b;','','panel'),
 ('lent-hall3-size',VT,'case 0x875: case 0x887: return 0x83c;','case 0x887: return 0x83c;','panel'),
 ('lent-garage-size',VT,'case 0x875: case 0x887: return 0x83c;','case 0x875: return 0x83c;','panel'),
 ('lent-xover',VT,'case 0x898: return 0x84d;','','panel'),
 ('text-by-value',VT,'(uint32_t)id << 16 | (uint16_t)value','(uint16_t)value','panel'),
 ('text-by-id',VT,'(uint32_t)id << 16 | (uint16_t)value','(uint32_t)id << 16','panel'),
 ('text-spaces',VT,'t = from == std::string::npos ? std::string() : t.substr(from, to - from + 1);',';','panel'),
 ('unit-none',VT,'if (!u.empty()) t += " " + u;',';','panel'),
 ('unit-on-names',VT,'if (leadingNumber(t, number, rest) && rest == t.size()) {','{','panel'),
 ('unit-twice',VT,'if (leadingNumber(t, number, rest) && rest == t.size()) {','if (leadingNumber(t, number, rest)) {','panel'),
 ('unit-brackets',VT,"if (ch != '[' && ch != ']') out += (char)ch;",'out += (char)ch;','panel'),
 ('unit-no-space',VT,'t += " " + u;','t += u;','panel'),
 ('unit-row-time',VT,'{ 0x8b6, 0x8b2 }, ','','panel'),
 ('unit-row-level',VT,'{ 0x8b7, 0x8b6 }, ','','panel'),
 ('unit-row-hc',VT,', { 0x8b8, 0x8b7 }','','panel'),
 ('unit-table-low',VT,'c.rd32(image_.strings + 4 * (uint32_t)row)','c.rd32(image_.stringsHigh + 4 * (uint32_t)row)','panel'),
 ('unit-table-high',VT,'c.rd32(image_.stringsHigh + 4 * (uint32_t)(row - high))','c.rd32(image_.stringsHigh + 4 * (uint32_t)(row - high + 1))','panel'),
 ('note-1-16',VT,'case 0x11: return "1/16";','case 0x11: return "1/32";','panel'),
 ('note-1-8',VT,'case 0x12: return "1/8";','case 0x12: return "1/4";','panel'),
 ('note-1-4',VT,'case 0x18: return "1/4";','case 0x18: return "1/2";','panel'),
 ('note-1-2',VT,'case 0x13: return "1/2";','case 0x13: return "1/4";','panel'),
 ('note-1-1',VT,'case 0x14: return "1/1";','case 0x14: return "2/1";','panel'),
 ('note-2-1',VT,'case 0x15: return "2/1";','case 0x15: return "1/1";','panel'),
 ('note-unnamed',VT,'case 0x15: return "2/1";','','panel'),
 ('note-triplet',VT,'t[1] == 0x17 ? "T"','t[1] == 0x17 ? ""','panel'),
 ('note-dot',VT,"t[1] == '.' ? \".\"","t[1] == '.' ? \"\"",'panel'),
 ('knob-swap',PE,'{ "fxChoMaster", 0x1fd }','{ "fxChoMaster", 0x231 }','fx'),   # PE from v207, kFxKnobs moved there
 ('knob-id-gain',PE,'{ "fxGain", 0x76 }','{ "fxGain", 0x3e }','fx'),
 ('state-no-edits',PS,'state.setProperty("fxEdits", edits, nullptr);',';','fx-edit'),
 ('state-no-back',PS,'if (pair.contains("=")) setFxParam(','if (false) setFxParam(','fx-edit'),
 ('no-apply-knobs',PE,'    for (const auto& k : kFxKnobs)\n        values.emplace_back(k.id, '
  '(int)std::lround(apvts.getRawParameterValue(k.name)->load()));\n','','fx-live'),
 ('no-apply-edits',PE,'v != PluginFxState::kNoEdit) values.emplace_back(id, v);','false) values.emplace_back(id, v);','fx-live'),
 ('no-tick',PE,'    c.tick();\n',';\n','fx-live'),
 ('no-matrix',PE,'c.setMatrix(synth_.fxMatrix(0), synth_.fxMatrix(1), synth_.fxMatrix(2));',';','fx-matrix'),
 ('no-clock',PE,'c.outsideClock(synth_.fxClockSix());',';','fx-host'),
 ('no-clock-source',PE,'c.set(0x41, synth_.fxClockSix() ? 1 : 0);',';','fx-host'),
 ('no-tempo',PE,'c.set(0x11d, synth_.fxPatchTempo());',';','fx-tempo'),
 ('send-swap',CR,'{ Params::kTvaChoSend, &Controls::chorusSend }','{ Params::kTvaRevSend, &Controls::chorusSend }','fx-bus'),
 ('assign-off',CR,' { Params::kOutputAssign, &Controls::outputAssign },','','fx-assign'),
 ('mode-off',CR,'{ Params::kOutputMode, &Controls::parallel, anyKnob },','','fx-mode'),
 ('engine-level',PR,'buffer.applyGain(0.125f);',';','rom'),
 ('rom-project-kept',PS,'        openRom(juce::File(rom));','        setRomFile(juce::File(rom));','rom'),
 ('rom-read-again',XR,'if (ready() && path == lastTaken_) return true;',';','rom'),
 ('patch-writer',CW,'set(Params::kOscCoarse, c.oscCoarse);','set(Params::kOscCoarse, c.oscFine);','patch'),
 ('patch-writer-osc2',O2,'set(oscId(1, Params::kOscPitch), o.oscPitch);','set(oscId(1, Params::kOscPitch), c.oscPitch);','patch'),
 ('patch-writer-kf',CW,'set(Params::kAnaPwKF, c.ana.pwKf * 10);','set(Params::kAnaPwKF, c.ana.pwKf);','patch'),
 ('patch-writer-mono',CW,'set(Params::kMonoPoly, c.mono ? 0 : 1);','set(Params::kMonoPoly, c.mono ? 1 : 0);','patch'),
 ('patch-writer-cosm2',CC,'set(cosmId(k, "Cutoff"), m.cutoff);','set(cosmId(0, "Cutoff"), m.cutoff);','patch'),
 ('patch-writer-velocity',CW,'set(oscId(k, kEnvs[e] + "VelSens"), v[e]->sens);',';','patch'),
 ('patch-reader-velocity',CR,' { "TimeKF", &EnvVelocity::timeKF, kf },','','patch'),
 ('patch-scale-range',PO,'juce::String("Scale Tune ") + names[i], -100, 100, 0)','juce::String("Scale Tune ") + names[i], -64, 63, 0)','patch'),
 ('patch-fx-params',PP,'else p.setFxParam(fx.id, fx.value);','else (void)fx;','patch'),
 ('patch-fx-knobs',PP,'if (knob != nullptr) hostSets(p, knob, fx.value);','if (knob != nullptr) (void)fx;','patch'),
 ('patch-wave-number',PP,'file = findWave(folder, number);','file = findWave(folder, number + 1);','patch'),
 ('patch-wave-copy',PF,'f.getFileName().length() < best.getFileName().length()',
  'f.getFileName().length() > best.getFileName().length()','patch'),
 ('patch-wave-settings',PP,'if (found) xtWaveOntoControls(wave, o);','if (found) (void)wave;','patch'),
 ('patch-wave-tuning',EN,'if (isOwn) xtWaveOntoEncoded(ownWave, *e);',';','patch'),
 ('patch-wave-left',PP,'else p.unloadWave(osc);',';','patch'),
 ('patch-wave-note',PP,
  'else if (!plain) notes.add("no wave " + juce::String(number) + said);',
  ';','patch'),
 ('patch-encode-auto',PP,'hostSets(p, Params::oscId(osc, Params::kEncodeType), 0);   // Auto',';   // Auto','patch'),
 ('patch-restore-settings',PS,'loadFile(f, k, false);','loadFile(f, k);','patch'),
 ('patch-restore-name',PS,'patchName_ = apvts.state.getProperty("patchName").toString();',';','patch'),
 ('patch-loop-step',PO,'Params::kLoopStart, "Loop Start", juce::NormalisableRange<float>(0.0f, 100.0f)','Params::kLoopStart, "Loop Start", juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f)','patch'),
 ('patch-tempo-step',PO,'Params::kOrigTempo, "Original Tempo", juce::NormalisableRange<float>(20.0f, 300.0f, 0.0001f)','Params::kOrigTempo, "Original Tempo", juce::NormalisableRange<float>(20.0f, 300.0f, 0.01f)','patch'),
 ('patch-folder-kept',PF,'keepSetting(kPatchFolderKey, file.getParentDirectory().getFullPathName());',';','patch'),
 ('rom-other-taken',XR,'    if (ready() && file->digest != digest_) {','    if (false) {','rom-image'),
 ('rom-tables-again',XR,'if (!ready() && !load_(path.c_str()))','if (!load_(path.c_str()))','rom-image'),
 ('switch-read',SW,'    return nullptr;\n#endif','    return std::getenv(name);\n#endif','switches'),
 ('step-unlimited',FM,'cpu.stepLimit = kCallSteps + kStepsPerSample * samples;',
  'cpu.stepLimit = 20000000000ull;','steps'),
 ('step-no-wave',FM,'auto M = std::make_unique<Machine>(rom, samples);',
  'auto M = std::make_unique<Machine>(rom);','switches'),
 ('patch-playback-read',CR,'{ Params::kPlaybackMode, &Controls::playbackMode }','{ Params::kPlaybackMode, &Controls::playbackMode, [](float) { return 0; } }','patch'),
 ('patch-playback2-read',CR,'{ Params::kPlaybackMode, &Osc::playbackMode }','{ Params::kPlaybackMode, &Osc::playbackMode, [](float) { return 0; } }','patch'),
 ('patch-playback-write',CW,'    set(Params::kPlaybackMode, c.playbackMode);','    ;','patch'),
 ('patch-playback2-write',O2,'        set(oscId(1, Params::kPlaybackMode), o.playbackMode);','        ;','patch'),
 ('patch-own-events-osc',EN,'ownEvents ? &ownWave.events : nullptr,','nullptr,','solo-own'),
 ('patch-stored-osc',EN,'ownEvents ? &ownWave.vpdt : nullptr);','nullptr);','stored'),
 ('patch-playback-vpno','plugin/Source/XtPatch.cpp',"    if (w.vpnoCount >= 0) { e.vpno = w.vpno; e.vpnoCount = w.vpnoCount; }   // its own list in place of the encode's\n",'','patch'),
]
# The plants from v176 on are in panel_muts.txt (name|old|new|file|kind), in MUTS's order of fields
MUTS += [(n, p, o, w, k)
         for n, o, w, p, k in mutlist.plants('research/tools/panel_muts.txt', None, 'mutate_panel', ('', ''))]
ROM=os.environ.get('ROM', REPO + '/firmware/unpacked/V-SynthXT.rom.2.bin'); W='analysis/test_files/raw/chord_Cmaj_original.wav'
ENV={
 'layout':{'_bin':'VSynthEmuEditorTest'},   # the editor, D (v196; TEST_UI_LAYOUT before)
 'rom':{'TEST_ROM_SEARCH':'1'},
 'rom-image':{'_bin':'VSynthEmuRomTest'},   # a test of its own, given only the ROM
 'switches':{'_bin':'VSynthEmuSwitchTest'},   # the switches set, in runs of the plugin of their own
 'steps':{'_bin':'VSynthEmuStepTest'},   # firmware routines that loop, on the ways the plugin runs them
 'disk':{'_bin':'VSynthEmuDiskImageTest'},   # the firmware's disk image reader on damaged images (v177)
 'teardown':{'_bin':'VSynthEmuTeardownTest'},   # processors closed mid-encode, in the firmware and in Auto's classifier (v185)
 'restore':{'_bin':'VSynthEmuRestoreTest'},   # a session reopened: parts gone said, Effects' default and saved value (v687)
 'arp':{'_bin':'VSynthEmuArpTest'},   # XtSynth's arpeggiator heard: its router, ticks and what it sends (v189)
 'arpplugin':{'_bin':'VSynthEmuArpPluginTest'},   # its parameters, a patch's, a session's, through the processor (v190)
 'kit':{'_bin':'VSynthEmuArpPluginTest','_args':['kit']},   # a Rhythm Kit, that check alone (v732)
 'kitkeys':{'_bin':'VSynthEmuArpPluginTest','_args':['kitkeys']},   # its keys edited, that check alone (v733)
 'kittools':{'_bin':'VSynthEmuArpPluginTest','_args':['kittools']},   # its tools, that check alone (v735)
 'patchcopy':{'_bin':'VSynthEmuArpPluginTest','_args':['patchcopy']},   # PATCH Copy, that check alone (v736)
 'zonesession':{'_bin':'VSynthEmuArpPluginTest','_args':['zonesession']},   # the zones left, in a session (v737)
 'category':{'_bin':'VSynthEmuArpPluginTest','_args':['category']},   # a patch's Category (v738)
 'compare':{'_bin':'VSynthEmuArpPluginTest','_args':['compare']},   # Compare alone (v739)
 'random':{'_bin':'VSynthEmuArpPluginTest','_args':['random']},   # Randomize alone (v740)
 'extin':{'_bin':'VSynthEmuExtInTest'},   # the outside input to the EXT IN OSC, the feed and the processor (v207)
 'project':{'_bin':'VSynthEmuProjectTest'},   # a project's own files: its wave links (v600), a patch saved (v602)
 'midi':{'_bin':'VSynthEmuMidiTest'},   # the plugin's MIDI ahead of the firmware's: its edits of the patch (v462)
 'msmgraph':{'_bin':'VSynthEmuMsmGraphTest'},   # the MSM's MENU and Hand Draw (v742)
 'shaper':{'_bin':'VSynthEmuShaperTest'},   # Sound Shaper's templates and page (v743)
 'sampling':{'_bin':'VSynthEmuSamplingTest'},   # the SAMPLING page's recorder: a take against the outs, kept (v721)
 'sampleedit':{'_bin':'VSynthEmuSampleEditTest'},   # the WAVE page's edits of the samples, their files and Undo (v727)
 'output':{'_bin':'VSynthEmuOutputTest'},   # the file played with no image: every sample a number, nothing allocated (v665)
 'vc2play':{'_bin':'VSynthEmuVc2PlayTest'},   # the VC-2 mode's audio against the part driven directly (v455)
 'vc2waves':{'_bin':'VSynthEmuVc2PlayTest','_args':['waves']},   # its checks of a session's own waves alone (v810)
 'vc2breath':{'_bin':'VSynthEmuVc2PlayTest','_args':['breath']},   # Breath's alone (v813)
 'patch':{'TEST_PATCH_APPLY':'1'},
 'solo-own':{'TEST_PLAYBACK':'3','TEST_NOTE2':'64,30000','_preset':'270','_term':'8','_mode':'auto'},   # encoded again on its own events: a terminator too short to reach its last event
 'stored':{'TEST_NOTE2':'64,30000','_file':'analysis/projects/Emu_test.prj/Wave/376 Synth014.wav','_mode':'auto'},
 'lite':{'TEST_EXPECT_ENCODE':'LITE','_file':'analysis/projects/Emu_test.prj/Wave/005 sine_400hz_r.wav','_mode':'auto'},
 'lite-pick':{'TEST_EXPECT_ENCODE':'LITE','_mode':'lite'},
 'panel':{'TEST_FX_PANEL':'1'},
 'crash-or-panel':{'TEST_FX_PANEL':'1'},
 'fx':{'TEST_FX':'1'},
 'fx-edit':{'TEST_FX':'1','TEST_FX_EDIT':'0x66=20'},
 'fx-live':{'TEST_FX':'1','TEST_FX_KNOBS':'fxRevOn=1,fxRevType=4','TEST_BUS':'0,100,0,1','TEST_FX_LIVE':'24000:fxRevType=8,36000:0x66=25,48000:fxMaster=90'},
 'fx-matrix':{'TEST_FX':'1','TEST_FX_KNOBS':'fxMfxOn=1,fxMfxType=23','TEST_MATRIX':'1,75,63,0,0','TEST_CC':'1,127,30000'},
 'fx-host':{'TEST_FX':'1','TEST_HOST':'170,0,1','TEST_FX_KNOBS':'fxRevOn=1,fxRevType=10','TEST_BUS':'0,100,0,1'},
 'fx-tempo':{'TEST_FX':'1','TEST_FX_KNOBS':'fxRevOn=1,fxRevType=10','TEST_BUS':'0,100,0,1','TEST_TEMPO':'170'},
 'fx-bus':{'TEST_FX':'1','TEST_BUS':'100,0,0,1','TEST_FX_KNOBS':'fxChoOn=1,fxChoType=1'},
 'fx-assign':{'TEST_FX':'1','TEST_BUS':'0,0,1,1'},
 'fx-mode':{'TEST_FX':'1','TEST_BUS':'0,0,2,0'},
}
RUN_S=int(os.environ.get('MUT_TIMEOUT','900'))   # v743: a whole test's seconds; VSynthEmuArpPluginTest's parts had come to 300, the limit before
def binary(kind):   # the one test binary a kind's run starts (run)
    return ENV[kind].get('_bin','VSynthEmuTest')
# A name no plant has stops the run, as mutlist.plants does for the other runners: zsh's one word of many names, or a
# name mistyped, planted nothing and ended "planted 0 missed 0", as a clean run reads (v657; workflow-bugs.md)
unknown=sorted({a for a in sys.argv[1:] if not a.startswith('--')} - {m[0] for m in MUTS})
if unknown: sys.exit('mutate_panel: no plant named: ' + ' | '.join(unknown))
if sys.argv[1:]: MUTS=[m for m in MUTS if m[0] in sys.argv[1:] or ('--editor' in sys.argv and m[0].startswith('editor-'))]
if not MUTS: sys.exit('mutate_panel: nothing to plant')
def run(kind):
    e=dict(ENV[kind]); f=e.pop('_file',W); m=e.pop('_mode','ensemble')   # a kind's own wave and Encode Type, or the chord as ENSEMBLE
    if '_preset' in e:                   # or a preset wave of the disk image, extracted
        n=e.pop('_preset'); f=REPO+'/build/tools/panel_preset_'+n+'.vpw'
        if not os.path.exists(f): subprocess.run([REPO+'/build/tools/fcheck/bin/xt_files',ROM,'extract',n,f],capture_output=True)
        if '_term' in e:                 # its stream's terminator that long (vpdt_term.py)
            t=e.pop('_term'); g=f[:-4]+'_term'+t+'.vpw'
            subprocess.run([sys.executable,REPO+'/research/tools/vpdt_term.py',f,g,t],capture_output=True); f=g
    test=e.pop('_bin',None); args=e.pop('_args',[])   # a test binary of its own, given only the ROM, or a mode of it
    env=dict(os.environ, TEST_STOP_AT_FIRST='1')   # v660: a caught plant ends at its first failure, said last
    env.update(e)
    cmd=[program(test),ROM,*args] if test else [program('VSynthEmuTest'),ROM,f,'60',m]
    try: return subprocess.run(cmd,capture_output=True,text=True,env=env,timeout=RUN_S)
    except subprocess.TimeoutExpired:   # v814: which counts, as mutlist's
        return subprocess.CompletedProcess(cmd,124,'','stopped: it hung')
missed=0
# ENV and MUTS are above; a build first, so the first error's time isn't the source's own.
used=sorted({binary(m[4]) for m in MUTS})   # the binaries this run's kinds start
first=build(used)
if first.startswith('failed'): sys.exit('mutate_panel: the unplanted build '+first)   # v742
# Every run must fail for the plant's reason: with nothing planted, each kind of run has to pass first.
for kind in sorted({m[4] for m in MUTS}):
    r=run(kind)
    if r.returncode!=0: sys.exit('the unplanted run '+kind+' fails: '+(r.stderr.strip().split('\n')[-1] if r.stderr.strip() else '')[:120])
images=mutlist.image_files(ROM); gone=None   # v705: the images the runs read, to tell a run that lost one
for name,path,old,new,kind in MUTS:
    src=Path(path).read_text()
    if old not in src: print('NOTEXT',name); missed+=1; continue
    Path(path).write_text(src.replace(old,new,1))
    try:
        b=build([binary(kind)])
        if 'Built target '+binary(kind) not in b: print('ERROR ',name,b[:200]); missed+=1; continue
        r=run(kind); gone=mutlist.proves_nothing(images,ROM)
        status,detail=mutlist.panel_verdict(r.returncode,r.stderr,r.stdout,gone); print(status,name,detail)
        missed+=status!='caught'
    finally:
        Path(path).write_text(src)
    if gone: print('stopped: every plant after',name,'not run'); break
print('planted',len(MUTS),'missed',missed)
build(used)   # each from the sources as they are again
