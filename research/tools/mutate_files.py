#!/usr/bin/env python3
# mutate_files.py [name ...]: every deliberate error in files_muts.txt (or the named ones), each planted in XtFiles.cpp, or by
# its port in XtWaveFile.cpp (wavefile), XtDiskImage.cpp (diskimage), XtPatchStore.cpp (patchstore, the store's layout and
# the descriptors' reads, v187), XtFirmware.cpp (filesfw) or the others mutate.sh's files ports name, by mutate.sh and
# run through xt_files against fcheck's baseline, each to its first line not in it (XT_FILES_STOP, mutate_filesrun.sh),
# several at a time (JOBS, 6), the runs with nothing planted too, as their builds share no kept objects (v701: one at a
# time and each run whole, 162 plants took 4.8 h).  One line each: caught, MISSED, or ERROR when the old text is no
# longer in the source or the run never started.  It stops first if a run with nothing planted doesn't equal the
# baseline, for each port the list uses.  files_muts.txt: name|old|new[|port], with \n and \| escaped.  The runner is
# mutlist.run_plants, as mutate_msm.py's.
import sys
import mutlist
XT_FILES = mutlist.Harness('mutate_files', 'files', 'files_muts.txt', ('files', '2024'), 'XT_FILES_STOP',
                           shared_objects=False, timeout=900)   # xt_files whole: 118 s alone, v608
sys.exit(mutlist.main(XT_FILES, '100', sys.argv[1:]))
