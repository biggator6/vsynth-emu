#!/usr/bin/env python3
# mutate_shaper.py [cases] [name ...]: every deliberate error in shaper_muts.txt (or the named ones), each planted by
# mutate.sh in XtShaper.cpp (PORT=shaper, v743), XtShaperPad.cpp (shaperpad) or XtUpdateFile.cpp (shaperupdate) and run
# through xt_shaper on the update's templates and [cases] drawn setups (50: every row of both lists), each to its
# first case that differs (XT_SHAPER_STOP).  Its runner is mutlist's.
import sys
import mutlist
XT_SHAPER = mutlist.Harness('mutate_shaper', 'xt_shaper', 'shaper_muts.txt', ('shaper', '2024'), 'XT_SHAPER_STOP')
sys.exit(mutlist.main(XT_SHAPER, '50', sys.argv[1:]))
