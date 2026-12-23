#!/usr/bin/env python3
# mutate_sampler.py [cases] [name ...]: every deliberate error in sampler_muts.txt (or the named ones), each planted by
# mutate.sh in XtSampler.cpp (PORT=sampler, v721) and run through xt_sampler on [cases] cases (400), each to its first
# case that differs (XT_SAMPLER_STOP).  Its runner is mutlist's, as mutate_preview.py's.
import sys
import mutlist
XT_SAMPLER = mutlist.Harness('mutate_sampler', 'xt_sampler', 'sampler_muts.txt', ('sampler', '2024'), 'XT_SAMPLER_STOP')
sys.exit(mutlist.main(XT_SAMPLER, '400', sys.argv[1:]))
