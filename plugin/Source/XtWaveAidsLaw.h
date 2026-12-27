#pragma once
// The SAMPLE screens' aids' law in our own words, for xt_waveaids alone (v729, XtWaveAidsCheck.cpp): what
// HARDWARE_FIRMWARE.md {#sample-edit-aids} says each does, written from the reading, to hold rom.2's buttons as
// XtFwWaveAids runs them to.
#ifdef XT_WAVEAIDS_MAIN
#include "XtFwWaveAids.h"

XtWavePoints xtWaveAdjustLaw(XtWavePoints at, const XtWaveMove& move);
XtWavePoints xtWaveZeroCrossLaw(XtWavePoints at, const XtWaveMove& move, const XtWaveSamples& wave);
long xtWaveTempoLaw(long length, const XtWaveMeter& meter);
XtWaveMeter xtWaveMeasuresLaw(long length, const XtWaveMeter& meter, long tempo);
#endif
