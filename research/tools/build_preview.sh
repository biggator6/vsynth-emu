# build_preview.sh: sourced by build.sh (v696), with its cc, S, O, FW and SH4.  xt_preview: the WAVE page's PREVIEW
# (XtPreview) against rom.2's own sample preview player, its render and the block's mix, in the interpreter; with
# XT_PREVIEW_VC2=1 against rom.4's, the VC-2's, on rom.4 (v810).
rm -f "$O/xt_preview"
[ -f XtPreview.cpp ] && cc -DXT_PREVIEW_MAIN XtPreviewCheck.cpp XtPreview.cpp "${FW[@]}" XtMultiBandPlayer.cpp \
   XtSoloVoice.cpp "${SH4[@]}" -o "$O/xt_preview" &
