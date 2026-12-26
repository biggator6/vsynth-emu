# Sourced by build.sh: xt_kit (v731), a Rhythm Kit in XtSynth against the firmware's own five parts, on xt_tone's shared
# parts (its firmware side, cases and carry), without xt_tone itself
[ -f XtToneKit.cpp ] && rm -f "$O/xt_kit" && cc -DXT_TONE_MAIN -DXT_TONE_CHECK XtToneKit.cpp XtSynth.cpp \
   XtSoloEncoder.cpp XtSoloVoice.cpp XtLinearPlayer.cpp XtLitePlayer.cpp XtMultiBandPlayer.cpp XtEnvelope.cpp \
   XtLfo.cpp XtOsc.cpp XtCosm.cpp XtAnalog.cpp "${FW[@]}" "${SH4[@]}" "${VF[@]}" XtPatch.cpp "${SARP[@]}" \
   XtArpeggioPatch.cpp XtMsmPatch.cpp XtToneFirmware.cpp XtToneCases.cpp XtToneCarry.cpp XtToneMsm.cpp \
   XtTonePanel.cpp XtTonePatchIds.cpp XtPatchIds.cpp XtSynthRom.cpp "${V4BESIDEVF[@]}" -o "$O/xt_kit" &
