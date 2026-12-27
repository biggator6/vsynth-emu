#!/usr/bin/env python3
# mutate_waveaids.py [cases] [name ...]: every deliberate error in waveaids_muts.txt (or the named ones), each planted by
# mutate.sh in XtFwWaveAids.cpp (PORT=waveaids, v729) and run through xt_waveaids on [cases] cases (240), each to its
# first that differs (XT_WAVEAIDS_STOP).  Its runner is mutlist's, as mutate_waveedit.py's.
import sys
import mutlist
XT_WAVEAIDS = mutlist.Harness('mutate_waveaids', 'xt_waveaids', 'waveaids_muts.txt', ('waveaids', '2024'),
                              'XT_WAVEAIDS_STOP')
sys.exit(mutlist.main(XT_WAVEAIDS, '240', sys.argv[1:]))
