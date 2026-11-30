#pragma once
// The instrument the plugin is: V-SYNTH or VC-2.  From v453 to v498 a session setting the header's switch chose (d-15);
// from v499 the build's (the user, 2026-11-30: the V-Synth works only as an instrument, the VC-2 only as an effect, so
// each build is one): the instrument plays the V-Synth, the effect build (FxPlugin.cmake) the VC-2, CMake's
// VSE_PLUGIN_MODE naming it.  A processor is made in one mode for its life, a plugin's the build's and a test's either:
// its host parameters, its editor's pages and the firmware images it seeks are that mode's (HARDWARE_FIRMWARE.md,
// {#one-mode-a-build}).  A session's "instrumentMode" from before v499 is passed over.

enum class PluginMode { vsynth = 0, vc2 = 1 };

#ifndef VSE_PLUGIN_MODE
#error "VSE_PLUGIN_MODE names the build's mode, vsynth or vc2: vse_plugin_setup (CMakeLists.txt) defines it"
#endif
constexpr PluginMode kBuildMode = PluginMode::VSE_PLUGIN_MODE;
