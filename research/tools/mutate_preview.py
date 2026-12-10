#!/usr/bin/env python3
# mutate_preview.py [cases] [name ...]: every deliberate error in preview_muts.txt (or the named ones), each planted by
# mutate.sh in XtPreview.cpp (PORT=preview, v696) and run through xt_preview on [cases] cases (400), each to its first
# case that differs (XT_PREVIEW_STOP).  Its runner is mutlist's, as mutate_midi.py's.
import sys
import mutlist
XT_PREVIEW = mutlist.Harness('mutate_preview', 'xt_preview', 'preview_muts.txt', ('preview', '2024'), 'XT_PREVIEW_STOP')
sys.exit(mutlist.main(XT_PREVIEW, '400', sys.argv[1:]))
