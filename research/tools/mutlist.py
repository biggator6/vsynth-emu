"""mutlist.py: the planted-error lists of the mutate_*.py runners (tone_muts.txt, enc_muts.txt, files_muts.txt,
fx_muts.txt, fxc_muts.txt). A line is one plant, name|old|new[|field ...], with \\n and \\| escaped; a blank line or
one starting with # is none. And run_plants, a runner for a harness of its own that says "<harness>: N different"
(mutate_msm.py's, v199, and mutate_vc2.py's)."""
import concurrent.futures as cf
import os
import re
import signal
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parent.parent


def changed_sources(rev):
    """The names of plugin/Source's files that differ between rev and the working tree: a plant in one of them may no
    longer mean what it did, and only running it again shows it (the runners' --changed)"""
    diff = subprocess.run(['git', '-C', str(REPO), 'diff', '--name-only', rev, '--', 'plugin/Source'],
                          capture_output=True, text=True, check=True).stdout.split()
    return {os.path.basename(f) for f in diff}


def changed_lines(listing, rev):
    """The names of the plants whose line in the list is new, or not as it was in rev's copy of the list"""
    then = subprocess.run(['git', '-C', str(REPO), 'show', f'{rev}:research/tools/{listing}'],
                          capture_output=True, text=True)
    old = set(then.stdout.split('\n')) if then.returncode == 0 else set()
    now = (HERE / listing).read_text().split('\n')
    return {re.split(r'(?<!\\)\|', line)[0] for line in now if line and not line.startswith('#') and line not in old}


def _text(field):
    return field.replace('\\n', '\n').replace('\\|', '|')


def plants(path, names, runner, defaults=()):
    """The list's plants as (name, old, new, *fields): each field after new is its default where the line has none.
    With names, only those, in the list's order; a name the list doesn't have stops the runner, and so does a line
    with more fields than the runner reads (v609: an unescaped '|' shifted a plant's fields into its port and seed,
    seen only when a run built from them failed, 13 min in)."""
    found = []
    for line in Path(path).read_text().split('\n'):
        if not line or line.startswith('#'):
            continue
        p = re.split(r'(?<!\\)\|', line)
        if len(p) > 3 + len(defaults):
            sys.exit(f'{runner}: {p[0]} in {Path(path).name} has {len(p)} fields, at most {3 + len(defaults)}: '
                     "a '|' in its text not written '\\|'")
        more = [p[3 + i] if len(p) > 3 + i else d for i, d in enumerate(defaults)]
        found.append((p[0], _text(p[1]), _text(p[2]) if len(p) > 2 else '', *more))
    if not names:
        return found
    unknown = set(names) - {m[0] for m in found}
    if unknown:
        sys.exit(f'{runner}: not in {Path(path).name}: ' + ' '.join(sorted(unknown)))
    return [m for m in found if m[0] in names]


def _stamp(path):
    """A file's size and time, or None once it has gone (between the folder's listing and its read)"""
    try:
        s = path.stat()
    except FileNotFoundError:
        return None
    return s.st_size, s.st_mtime_ns


def image_files(rom=None):
    """The images the harnesses and tests read, as they are now (v705): every file in the ROM's folder (env.sh's ROM,
    firmware/unpacked's rom.2 by default, rom.4 and the disk image beside it), each with its size and time"""
    folder = Path(rom or os.environ.get('ROM') or REPO / 'firmware/unpacked/V-SynthXT.rom.2.bin').parent
    stamps = {p.name: _stamp(p) for p in folder.iterdir() if p.is_file()} if folder.is_dir() else {}
    return {name: stamp for name, stamp in stamps.items() if stamp is not None}


def proves_nothing(before, rom=None):
    """Why a run since `before` (image_files') proves nothing about its plant (v705): the images that went or changed
    under it, as iCloud took the ROM mid-run once (2026-12-15, workflow-bugs.md); None while each is as it was.  A file
    new beside them is none of the images the run began with."""
    now = image_files(rom)
    changed = sorted(name for name, stamp in before.items() if now.get(name) != stamp)
    return 'the images ' + ', '.join(changed) + ' went or changed under the run' if changed else None


def judged(out, name, total, gone):
    """A run_plants plant's verdict (status, detail) from what mutate.sh said (out of run_plants' run, v705): ERROR
    when the images went or changed under it (gone, proves_nothing's), when the old text is no longer in the source or
    the run never started (judged on what mutate.sh said before the run, so a harness's own line can't read as one);
    caught with a total above 0 or with none ("stopped"); MISSED at 0"""
    if gone:
        return 'ERROR  ', gone
    last = (out.strip().splitlines() or [''])[-1][:110]
    before, started, _ = out.partition('== ' + name + '\n')   # the plant and its build, before the run
    if not started or 'not in' in before or ' error' in before:
        return 'ERROR  ', last
    found = total.search(out)
    if not found:
        return 'caught ', 'stopped: ' + last
    return ('caught ', last) if int(found.group(1)) else ('MISSED ', '')


def panel_verdict(code, err, out, gone):
    """mutate_panel's verdict (status, detail) on a plant's run, from its exit status and what it said (out of its
    loop, v705): ERROR when the images went or changed under it (gone) or the processor rejected the ROM, MISSED when
    the run passed, else caught with the status and the run's last line"""
    if gone:
        return 'ERROR ', gone + ', so this proves nothing'
    if 'ROM rejected' in err:
        return 'ERROR ', 'the ROM was rejected, so this proves nothing'
    if code == 0:
        return 'MISSED', ''
    last = err.strip().split('\n')[-1] if err.strip() else out.strip().split('\n')[-1]
    return 'caught', f'{code} {last[:90]}'


@dataclass(frozen=True)
class Harness:
    """A runner's harness: the runner's name, the harness that says "<harness>: N different", its list of
    plants, the port and seed a plant has when its line gives none, the harness's switch to stop at its first
    case that differs, whether its ports' builds share objects kept between runs (then the runs with nothing
    planted go one at a time, the first building them; xt_files' ports build from the sources, so theirs go together,
    v701), and the seconds a run may take before it counts as hung (MUT_TIMEOUT when set; v608: xt_files' whole run
    reached 118 s alone, past 300 s six at a time)"""
    runner: str
    harness: str
    listing: str
    defaults: tuple
    stop: str = ''
    shared_objects: bool = True
    timeout: int = 300


def run_plants(h, names, cases):
    """Every plant in the harness's list (or the named ones), each built by mutate.sh with its port and seed and run
    through the harness on `cases`, several at a time (JOBS, 6).  One line each, said as soon as it and those before it
    are in, flushed (v701): caught (or "stopped", when it crashes or hangs), MISSED, or ERROR when the old text is no
    longer in the source or the run never started (judged on what mutate.sh said before the run, so a harness's own
    line can't read as one).  It stops first if a run with nothing planted doesn't say 0 different, for each port and
    seed the list uses.  The exit status."""
    muts = plants(HERE / h.listing, names, h.runner, h.defaults)
    total = re.compile(rf'^{h.harness}: (\d+) different', re.M)
    images = image_files()   # v705: the images every run reads, as they were, to tell a run that lost one

    def run(name, old, new, port, seed):
        """Its verdict: (status, detail)"""
        env = dict(os.environ, PORT=port, SEED=seed, **({h.stop: '1'} if h.stop else {}))
        p = subprocess.Popen(['bash', str(HERE / 'mutate.sh'), name, old, new, cases], env=env, stdout=subprocess.PIPE,
                             stderr=subprocess.STDOUT, text=True, start_new_session=True)
        try:
            out, _ = p.communicate(timeout=int(os.environ.get('MUT_TIMEOUT', str(h.timeout))))
        except subprocess.TimeoutExpired:   # it hung: the whole group goes, or the binary would run on
            os.killpg(p.pid, signal.SIGKILL)
            p.communicate()
            gone = proves_nothing(images)
            return ('ERROR  ', gone) if gone else ('caught ', 'stopped: it hung')
        return judged(out, name, total, proves_nothing(images))

    # With nothing planted, which also builds the shared objects.  If one of these fails, every plant's would, and
    # would read as caught.
    jobs = int(os.environ.get('JOBS', '6'))

    def control(key):
        c = next(m for m in muts if (m[3], m[4]) == key)
        return key, run('_control-' + key[0], c[1], c[1], *key)

    with cf.ThreadPoolExecutor(1 if h.shared_objects else jobs) as ex:
        controls = list(ex.map(control, sorted({(m[3], m[4]) for m in muts})))
    for (port, seed), (status, detail) in controls:
        if status != 'MISSED ':
            sys.exit(f'{h.runner}: the run with nothing planted ({port}, seed {seed}) fails, so no plant would mean '
                     f'anything: {detail}')
    res = []
    with cf.ThreadPoolExecutor(jobs) as ex:
        for name, status, detail in ex.map(lambda m: (m[0], *run(*m)), muts):
            print(status + name.ljust(22), detail, flush=True)
            res.append(status)
    print('planted', len(res), 'missed', res.count('MISSED '), 'errors', res.count('ERROR  '))
    return 1 if any(r != 'caught ' for r in res) else 0


def main(h, cases, argv):
    """A runner of a harness of its own: [cases] [name ...] from argv, `cases` when the first isn't a number, then
    run_plants's exit status (mutate_msm.py's and mutate_midi.py's, v462)"""
    args = list(argv)
    if args and args[0].isdigit():
        cases = args.pop(0)
    return run_plants(h, args, cases)
