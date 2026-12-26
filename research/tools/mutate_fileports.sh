# mutate_fileports.sh: the ports that plant in one of xt_files' own files, for mutate.sh, which sources it (moved out
# of it as a table, v608, from its case on PORT): each row a port and its file.  PORT=files plants XtFiles.cpp itself.
FILEPORT_ROWS=(
    "wavefile XtWaveFile.cpp"              # a wave's chunks
    "diskimage XtDiskImage.cpp"            # the firmware's disk image
    "patchstore XtPatchStore.cpp"          # the store's layout
    "presetwaves XtPresetWaves.cpp"
    "patchsave XtFwPatchFile.cpp"
    "patchinit XtFwPatchInit.cpp"
    "patchcopy XtFwPatchCopy.cpp"
    "category XtPatchCategory.cpp"         # a patch's Category (v738)
    "blend XtPatchBlend.cpp"               # a part of a patch moved towards another's (v740)
    "wavesave XtFwWaveFile.cpp"
    "fileout XtFwFileOut.cpp"
    "waveload XtFwWaveLoad.cpp"
    "project XtProject.cpp"                # the librarian's model of a project (v604)
    "import XtProjectImport.cpp"           # Import Files' plan (v605)
    "fwimport XtFwImport.cpp"
    "clean XtProjectClean.cpp"             # Clean Project's plan (v606)
    "fwclean XtFwClean.cpp"
    "fwsave XtFwSave.cpp"                  # the project save after Clean Project (v607)
    "fwtemplates XtFwTemplates.cpp"        # the sampling templates (v725)
    "projectnames XtProjectNames.cpp"      # a project's file names, out of XtProject.cpp (v607)
    "fwload XtFwLoad.cpp"                  # rom.2's project load (v608)
    "bootkernel Vc2WaveBootKernel.cpp"     # the kernel's answers, rom.4's boot load's and rom.2's project load's (v608)
    "edit XtProjectEdit.cpp"               # the librarian's edits: the open, the files, undo (v609)
    "editput XtProjectEditPut.cpp"         #   the edits that put a file at a number, and a rename
    "projectsave XtProjectSave.cpp"        # a project written to a folder: Save As and Save
    "editimport XtProjectEditImport.cpp"   #   Import Wave (v610)
    "editmany XtProjectEditMany.cpp"       #   several files at once, one edit for Undo (v612)
    "editclean XtProjectEditClean.cpp"     #   Clean Project as one edit (v613)
    "sh4setup Sh4Setup.cpp"                # the interpreter's image read, every machine's (v702)
)
# The ports as one alternation, for mutate.sh's [[ =~ ]]
FILEPORTS=$(printf '%s\n' "${FILEPORT_ROWS[@]}" | cut -d' ' -f1 | paste -sd'|' -)
# The file port $1 plants in: its row's, else XtFiles.cpp
filePort() {
    local row
    for row in "${FILEPORT_ROWS[@]}"; do
        [ "${row%% *}" = "$1" ] && { echo "${row#* }"; return 0; }
    done
    echo XtFiles.cpp
}
