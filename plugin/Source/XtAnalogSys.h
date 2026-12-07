// The analog calibration's system parameters (the port's own till v676, in XtAnalog.cpp): their IDs, which the
// port reads its tables by and xt_analog's check hands the firmware's getter, and the values as the check reads
// and sets them, for the passes that run the LA waveforms on other Tones and Tone KFs than the defaults.  Included
// by XtAnalog.cpp and the check only: the names are short.
#pragma once

// the analog calibration's system parameters
constexpr int kSys0 = 0x528, kSysN = 0x55b - 0x528 + 1;
enum : int {
    kLaSawTone = 0x528, kLaSquTone = 0x529, kLaSawToneKf = 0x52a, kLaSquToneKf = 0x52b,
    kAliasCancel = 0x52c, kSawSlope = 0x52d, kSquSlope = 0x52e,
    kBias = 0x530, kLowerKf = 0x53b, kUpperKf = 0x546, kLevel = 0x551,   // + the waveform, SAW…LA-SQUARE
};

// A system parameter's value as the port holds it (default − centre, as the parameter getter returns it), 0 for an
// ID that is not one of them; and one set, as the system's updater would after a change (XtAnalog.cpp)
int xtAnalogSys(int id);
void xtAnalogSetSys(int id, int value);
