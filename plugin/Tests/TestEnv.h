#pragma once
// The tests' setenv and unsetenv (v493): POSIX's own on macOS; on Windows, whose C library has neither, the same by
// _putenv_s, which sets the variable std::getenv reads (an empty value takes it away).  The tests set VSE_APP_DIR,
// VSE_XT_ROM and the harness switches with them.
#include <cstdlib>

#ifdef _WIN32
inline int setenv(const char* name, const char* value, int) { return _putenv_s(name, value); }
inline int unsetenv(const char* name) { return _putenv_s(name, ""); }
#endif
