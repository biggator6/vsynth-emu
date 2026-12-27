#!/usr/bin/env python3
# mutate_metronome.py [cases] [name ...]: every deliberate error in metronome_muts.txt (or the named ones), each planted
# by mutate.sh in XtMetronome.cpp (PORT=metronome, v723) and run through xt_metronome on [cases] cases (300), each to its
# first case that differs (XT_METRONOME_STOP).  Its runner is mutlist's, as mutate_sampler.py's.
import sys
import mutlist
XT_METRONOME = mutlist.Harness('mutate_metronome', 'xt_metronome', 'metronome_muts.txt', ('metronome', '2024'),
                               'XT_METRONOME_STOP')
sys.exit(mutlist.main(XT_METRONOME, '300', sys.argv[1:]))
