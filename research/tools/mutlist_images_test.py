#!/usr/bin/env python3
"""mutlist_images_test.py: a plant whose run lost an image the harnesses read is an ERROR, not caught (v705).  On
2026-12-15 iCloud deleted firmware/unpacked's rom.2, rom.4 and the disk image mid-run, and mutate_panel counted 23
plants caught on "the ROM should load" (workflow-bugs.md).  On files of its own in a temporary folder, never the
user's: mutlist.image_files and proves_nothing as an image goes, changes size, and as a file comes new beside them;
then both runners' verdicts on a run that lost one (run_plants' judged, mutate_panel's panel_verdict), and on runs
that didn't, as they were.  A function the module lacks fails its cases, so the run is red before it.  One line; its
exit status 1 on any case not as it should be."""
import re
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import mutlist

TOTAL = re.compile(r'^xt_files: (\d+) different', re.M)   # run_plants' total line, as mutate_files' harness says it
GONE = 'the images V-SynthXT.rom.2.bin went or changed under the run'
wrong = []
held = 0


def call(fn, *args):
    """mutlist's `fn` on `args`, or a text saying it has none (today's module, before v705)"""
    f = getattr(mutlist, fn, None)
    return f(*args) if f else f'no mutlist.{fn}'


def case(what, got, want):
    global held
    if got == want:
        held += 1
    else:
        wrong.append(f'{what}: {got!r}, not {want!r}')


def image_cases(folder):
    rom = folder / 'V-SynthXT.rom.2.bin'
    rom4 = folder / 'V-SynthXT.rom.4.bin'
    rom.write_bytes(b'2' * 16)
    rom4.write_bytes(b'4' * 8)
    before = call('image_files', rom)
    case('both images seen', sorted(before) if isinstance(before, dict) else before,
         ['V-SynthXT.rom.2.bin', 'V-SynthXT.rom.4.bin'])
    case('nothing changed', call('proves_nothing', before, rom), None)
    (folder / 'V-SynthXT.rom.2 2.bin').write_bytes(b'c')   # an iCloud copy new beside them: none of the images
    case('a file new beside them', call('proves_nothing', before, rom), None)
    rom4.write_bytes(b'4' * 9)
    case('rom.4 changed', call('proves_nothing', before, rom),
         'the images V-SynthXT.rom.4.bin went or changed under the run')
    before = call('image_files', rom)
    rom.unlink()
    case('rom.2 gone', call('proves_nothing', before, rom), GONE)


def verdict_cases():
    stopped = '== p\nxt_files: no image\n'   # a harness run that stopped before its total line
    case('run_plants: a run that lost its image', call('judged', stopped, 'p', TOTAL, GONE), ('ERROR  ', GONE))
    case('run_plants: a stopped run with its images', call('judged', stopped, 'p', TOTAL, None),
         ('caught ', 'stopped: xt_files: no image'))
    case('run_plants: lines unlike', call('judged', '== p\nxt_files: 3 different\n', 'p', TOTAL, None),
         ('caught ', 'xt_files: 3 different'))
    case('run_plants: none unlike', call('judged', '== p\nxt_files: 0 different\n', 'p', TOTAL, None),
         ('MISSED ', ''))
    case('run_plants: old text not in the source', call('judged', 'x not in y\n', 'p', TOTAL, None),
         ('ERROR  ', 'x not in y'))
    case('panel: a run that lost its ROM', call('panel_verdict', 1, 'editor: the ROM should load\n', '', GONE),
         ('ERROR ', GONE + ', so this proves nothing'))
    case('panel: a failing run with its ROM', call('panel_verdict', 1, 'editor: a check\n', '', None),
         ('caught', '1 editor: a check'))
    case('panel: a failing run said on stdout', call('panel_verdict', 2, '', 'out: a check\n', None),
         ('caught', '2 out: a check'))
    case('panel: a passing run', call('panel_verdict', 0, '', 'all hold\n', None), ('MISSED', ''))
    case('panel: the ROM rejected', call('panel_verdict', 1, 'ROM rejected\n', '', None),
         ('ERROR ', 'the ROM was rejected, so this proves nothing'))


with tempfile.TemporaryDirectory(prefix='mutlist_images_test.') as d:
    image_cases(Path(d))
verdict_cases()
print(f'mutlist images: {held}/{held + len(wrong)} cases as they should be')
for w in wrong:
    print('  ' + w)
sys.exit(1 if wrong else 0)
