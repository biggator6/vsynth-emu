// What the rom.2 ports' checks share (the XT_*_MAIN programs beside the ports, from v670): a firmware routine run
// in the SH-4 interpreter that says which one failed, and a float read from the interpreter's memory.
#pragma once
#include "Sh4Interp.h"
#include <bit>
#include <charconv>
#include <cstdio>
#include <cstring>
#include <initializer_list>

// A firmware call that must not fail: false, having said which one did and why
inline bool xtCheckCall(Sh4& c, uint32_t at, std::initializer_list<uint32_t> args, uint32_t sp, const char* what,
                        uint32_t* r0 = nullptr) {
    if (c.call(at, args, sp, r0)) return true;
    std::fprintf(stderr, "%s (%08x): %s\n", what, at, c.error().c_str());
    return false;
}

// A whole number from a command line's argument: false if the text is not one
inline bool xtCheckInt(const char* text, int& value) {
    const char* end = text + std::strlen(text);
    const std::from_chars_result r = std::from_chars(text, end, value);
    return r.ec == std::errc() && r.ptr == end && end != text;
}

// The float the interpreter's memory holds at an address
inline float xtCheckFloat(Sh4& c, uint32_t at) {
    return std::bit_cast<float>(c.rd32(at));
}
