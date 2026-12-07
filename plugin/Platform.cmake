# What differs by platform (v493, the Windows build; BUILD_WINDOWS.md): CMakeLists.txt includes this after project(),
# before the plugin targets.  macOS is as it was.
#
# VSE_COPY_PLUGIN: JUCE's copy of each built plugin into the system's plugin folders (COPY_PLUGIN_AFTER_BUILD).  On
# macOS that's ~/Library, the user's own; on Windows it's C:\Program Files\Common Files\VST3, which needs an
# administrator, so there it's an option, off unless asked: -DVSE_COPY_PLUGIN=ON from an administrator's prompt.
#
# The compiler: six of the ports keep the firmware's arithmetic with `#pragma clang fp contract(off)` and
# `#pragma STDC FENV_ACCESS ON` (Sh4Interp.cpp, XtLitePlayer.cpp, XtLinearPlayer.cpp, XtMultiBandPlayer.cpp,
# XtSoloVoice.cpp, XtSoloEncoder.cpp).  clang-cl honours both (HARDWARE_FIRMWARE.md, "The plugin on Windows"); MSVC
# proper reads neither, so it's refused: Visual Studio's ClangCL toolset (-T ClangCL) is what builds it there.
#
# VSE_LTO: JUCE's link-time optimisation, on macOS only.  For clang-cl JUCE gives -flto to the compiler, whose objects
# only lld-link can link; without it the build links with whichever linker Visual Studio runs.  It changes no result:
# the pragmas above go with each operation into whatever inlines it.  VSE_NO_LTO (v660, off unless asked) leaves it out
# on macOS too: mutate_panel.py's own build folder, where each planted error relinks a test in seconds, not in the 38 s
# a whole program's link-time optimisation takes.
if(WIN32)
    option(VSE_COPY_PLUGIN "Copy the built VST3s into C:/Program Files/Common Files/VST3 (an administrator's build)" OFF)
    if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
        message(FATAL_ERROR
            "V-Synth Emu builds on Windows with clang-cl, not MSVC: configure with -T ClangCL (Visual Studio 2022's "
            "\"C++ Clang Compiler for Windows\" and \"MSBuild support for LLVM (clang-cl) toolset\").  MSVC ignores "
            "the ports' #pragma clang fp contract(off), which keeps the firmware's arithmetic bit for bit.")
    endif()
    set(VSE_LTO "")
    # fopen is standard C and what the ports read the firmware with; Microsoft's headers call it deprecated for their
    # own fopen_s, a warning on each of its lines (v681)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
else()
    # On by default, as it always was here; a release's build (release.yml, v651) turns it off and installs nothing
    option(VSE_COPY_PLUGIN "Copy the built plugins into ~/Library/Audio/Plug-Ins" ON)
    option(VSE_NO_LTO "Build without link-time optimisation (mutate_panel.py's build folder)" OFF)
    if(VSE_NO_LTO)
        set(VSE_LTO "")
    else()
        set(VSE_LTO juce::juce_recommended_lto_flags)
    endif()
endif()
