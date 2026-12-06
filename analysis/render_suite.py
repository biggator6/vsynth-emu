#!/usr/bin/env python3
"""Render the batch-test suite with today's engine, the XtSynth command line.

Usage (from the project root, after research/tools/ab.sh has built the tree's XtSynth):
    .venv/bin/python3 analysis/render_suite.py [--renderer build/tools/ab/new] [--rom ROM] OUTDIR

Writes OUTDIR/sustained/<case>.wav for every reference in analysis/test_files/sustained/, at the
reference's own rate and length.  Then score with:
    .venv/bin/python3 analysis/batch_test.py --ref-dir analysis/test_files \
        --plugin-dir OUTDIR --output analysis/results/<version>

The legacy engine's renderer (analysis/variphrase_render, sources removed in v191) took ratios; XtSynth
takes the XT's knobs, so each case is the knob values the ports' own laws give for it:
  Time     xtOscTime (XtOsc.cpp): speed = 1 + knob/20 between -60 and 60, so 2x is +20, 4x +60,
           half speed -10, quarter speed -15.
  Formant  xtOscFormant: knob/63 of the range, the references' "max" being the knob's end, 63;
           "+4 st" is 63 * 4/12 = 21.
  Pitch    the key played against the Original Key 60.
  Energy   the references were recorded with SOLO Energy on (the output chain study, 2026-10-27,
           fitted g = 0.05 = (knob/127)^2, knob 28).  Only a SOLO wave reads it.
Each source is encoded as the type the suite's study settled: SOLO (1) for the voice and the sine,
ENSEMBLE (5) for the chord, BACKING (3) for the drum.  These are the suite's assumptions about how the
references were made, not settings read from the XT.

INPUTS (Session 16 correction): render from the RAW source that was sampled into the V-Synth, never
from a V-Synth capture: research/tools/make_inputs.py's int16 copies of analysis/test_files/raw.
"""
import argparse
import os
import subprocess
import sys

import numpy as np
import soundfile as sf

ROOT = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(ROOT)
TF = os.path.join(ROOT, 'test_files')
INPUT_DIR = os.path.join(REPO, 'build', 'tools', 'inputs')

# source: (make_inputs.py's name, channels, rate, encode type)
SOURCES = {
    'sine_440':   ('sine', 1, 44100, 1),
    'vocal_aah':  ('vocal', 1, 44100, 1),
    'chord_Cmaj': ('chord', 1, 48000, 5),
    'drum_hit':   ('drum', 2, 48000, 3),
}
# operation: (key, Time knob, Formant knob)
OPS = {
    'formant_downmax': (60, 0, -63), 'formant_upmax': (60, 0, 63),
    'formant_max':     (60, 0, 63),  'formant_up4st': (60, 0, 21),
    'pitch_down12st':  (48, 0, 0),   'pitch_up7st':   (67, 0, 0),
    'time_2x':         (60, 20, 0),  'time_4x':       (60, 60, 0),
    'time_halfspeed':  (60, -10, 0), 'time_quarterspeed': (60, -15, 0),
}
SUITE_ENERGY = 28   # the Energy knob


def render_case(renderer, rom, case, outdir, energy):
    """Render one case; returns what was done, or why it was skipped."""
    src = next((k for k in SOURCES if case.startswith(k + '_')), None)
    op = case[len(src) + 1:] if src else None
    if src is None or op not in OPS:
        return 'skip (no mapping)'
    name, channels, rate, kind = SOURCES[src]
    key, time, formant = OPS[op]
    ref = sf.info(os.path.join(TF, 'sustained', case + '.wav'))
    raw = os.path.join(outdir, case + '.f32')
    env = dict(os.environ, XT_OSC=f'{time},2,0,{formant},0,{energy}')
    cmd = [renderer, rom, os.path.join(INPUT_DIR, name + '.bin'), str(channels), str(rate), str(kind),
           str(ref.samplerate), str(ref.frames), raw, f'{key}@0']
    done = subprocess.run(cmd, env=env, capture_output=True, text=True, check=False)
    if done.returncode != 0:
        return f'FAILED rc={done.returncode}: {done.stderr.strip()}'
    sound = np.fromfile(raw, '<f4').reshape(-1, 2)
    os.remove(raw)
    sf.write(os.path.join(outdir, 'sustained', case + '.wav'), sound, ref.samplerate, subtype='PCM_24')
    return f'key {key}, Time {time}, Formant {formant}, type {kind}, peak {np.abs(sound).max():.3f}'


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('outdir')
    ap.add_argument('--renderer', default=os.path.join(REPO, 'build', 'tools', 'ab', 'new'))
    ap.add_argument('--rom', default=os.path.join(REPO, 'firmware', 'unpacked', 'V-SynthXT.rom.2.bin'))
    ap.add_argument('--energy', type=int, default=SUITE_ENERGY, help='the SOLO Energy knob (0 = OFF)')
    a = ap.parse_args()
    os.makedirs(os.path.join(a.outdir, 'sustained'), exist_ok=True)
    failed = 0
    for f in sorted(os.listdir(os.path.join(TF, 'sustained'))):
        if not f.endswith('.wav'):
            continue
        said = render_case(a.renderer, a.rom, f[:-4], a.outdir, a.energy)
        failed += said.startswith('FAILED')
        print(f'{f[:-4]}: {said}')
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
