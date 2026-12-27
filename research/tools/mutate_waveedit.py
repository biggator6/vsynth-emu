#!/usr/bin/env python3
# mutate_waveedit.py [cases] [name ...]: every deliberate error in waveedit_muts.txt (or the named ones), each planted by
# mutate.sh in XtFwWaveEdit.cpp (PORT=waveedit, v726) or, by its line's port, XtFwWaveLoad.cpp (waveeditload), and run
# through xt_waveedit on [cases] cases (240), each to its first that differs (XT_WAVEEDIT_STOP).  Its runner is
# mutlist's, as mutate_sampler.py's.
import sys
import mutlist
XT_WAVEEDIT = mutlist.Harness('mutate_waveedit', 'xt_waveedit', 'waveedit_muts.txt', ('waveedit', '2024'),
                              'XT_WAVEEDIT_STOP')
sys.exit(mutlist.main(XT_WAVEEDIT, '240', sys.argv[1:]))
