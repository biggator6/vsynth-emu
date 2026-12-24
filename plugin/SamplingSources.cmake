# The sampler and the SAMPLING page in the plugin's target: CMakeLists.txt includes this after its own list (v723: moved
# out of it as they stood, that file at its line limit).  A new file of theirs goes here.
target_sources(VSynthEmu PRIVATE
    Source/PluginSampling.cpp    # v721: the SAMPLING page's recorder
    Source/PluginSamplingRoute.cpp   # v724: its routing through the effect chip
    Source/PluginSamplingSettings.cpp    # v725: its settings, out of PluginSampling.cpp
    Source/PluginSamplingTemplates.cpp   # v725: the eight templates that hold them
    Source/XtFwTemplates.cpp
    Source/UiAsk.cpp             # v725: a question and a name's editor, the LIBRARY page's too
    Source/UiSamplingTemplates.cpp
    Source/UiSamplingCards.cpp   # v724: the page's cards' tables
    Source/UiSamplingMeter.cpp
    Source/UiSamplingPage.cpp
    Source/UiSamplingRows.cpp    # v723: a card's switches and knobs
    Source/XtSampling.cpp    # v721: the sampler at the synth's output
    Source/XtSampler.cpp
    Source/XtSamplerLevels.cpp   # v722: Trigger Level's words
    Source/XtMetronome.cpp       # v723: its metronome
    Source/XtMetronomeSound.cpp
)
