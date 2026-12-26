# Randomize and morph: the design {#rm-plan}

Asked for by the user (2026-12-23: "look into adding randomization and patch morphing capability"). Step 4 item 6 of
[VSYNTH_FEATURES_PLAN.md](VSYNTH_FEATURES_PLAN.md). The XT has neither, so nothing here is checked against rom.2 but the
values each writes. **No code until the user has answered {#rm-decisions}.**

## What was measured {#rm-measured}

v738's build, 2026-12-26, on every eighth patch of the factory bank (64 patches, 63 pairs of neighbours):

| | |
|---|---|
| The V-Synth's parameters | 767: 603 can blend (a number), 164 can't (a switch, a Type, a list) |
| Two patches differ in | 81 that can blend (median; 170 at most) and 32 that can't (median; 14 to 60) |
| Never differ over the 64 patches | 230 parameters |
| Reading all the controls once | 0.002 ms |

- **No pair differs in numbers alone.** A morph has to say what a switch or a Type does part way.
- 230 parameters nobody at Roland moved in these patches. A plain random number would move them all, and that is mostly
  how a random patch ends up silent or harsh.
- Most of an effect's values are not among the 767: the plugin keeps them by the XT's IDs. Both tools must work on the
  patch's store, as PATCH Copy does (v736), not on the parameters.

Not measured: what a Type changing under a held note sounds like, and what a moving morph costs with 16 voices. Both
come first in the morph's work.

## Randomize {#rm-random}

**In use.** "Randomize..." in the menu under the patch's name opens a small window:
- buttons for the parts to change: OSC 1, OSC 2, MOD, COSM 1, COSM 2, TVA, LFOs, Effects, Arpeggio;
- **Amount**, 0 to 100;
- **Change types**, off at first;
- **Randomize**, and **Back**, which returns to the patch before the last press, as many as 20 presses back.

**How a value is drawn.** Not a plain random number. For each part chosen, one factory patch is picked at random, and the
part's values move towards that patch's by the Amount: 10 is a variation, 100 is that patch's part. Every value heard is
then one that sits with the others of its part, and the patch as a whole is one that nobody made.
- With Change types off, the pick is made among the patches whose part has the same Type, so its values mean the same.
  Where none has, the part is left, and the window says so.
- With it on, the pick is any patch, and the part's Type and switches become its own.
- The factory values are read from the user's own files when the button is pressed. None is stored in the project.

**Never touched:** the waves, the zones and their splits, the patch's Level, each OSC's octave and coarse pitch, key
assign, bend range, tempo, the name and the Category. In a Rhythm Kit it works on the selected key's sound.

## Morph {#rm-morph}

**In use.** "Morph..." in the same menu picks a second patch, **B**, from the project browsed; **A** is the patch playing.
A strip then shows the two names with a slider between them, and two buttons: **Keep**, which makes what is heard the
patch, and **Off**, which goes back to A.

**What moves.**
- A number goes from A's to B's in a straight line, in the XT's own steps.
- Switches, Types and lists change at the middle, and so do the numbers of a block whose Type differs, which mean
  different things on each side.
- A wave changes at the middle too, for notes played from then on; a held note keeps the one it started with. B's waves
  are encoded when B is picked, so nothing waits then.

**The host.** The slider is one new parameter, "Morph", so it can be automated and learned by MIDI. The other parameters
don't move: a knob goes on showing A's value, with its ring at the value heard, as for the Matrix. So the host records
one lane, not a hundred, and a morph never overwrites A until Keep.

**Limits at first.** The zone on the panel alone, with the patch-wide values; not in a Rhythm Kit; two patches, not four.

## Decisions for the user {#rm-decisions}

**The user, 2026-12-26:** "the next item up can be randomize but we can hold off on morph for now". So d-80 is taken:
Randomize follows Compare (v739). **Morph is ON HOLD**, with d-77, d-78 and d-79, until the user asks for it. d-74, d-75
and d-76 are Randomize's and still open.

- **d-74, what Randomize draws from.** Recommended: parts of the factory patches, by the Amount. Otherwise: random
  numbers within each value's range, wilder, and often silent or harsh.
- **d-75, Types in Randomize.** Recommended: a switch, off at first. Otherwise: always changed, or never.
- **d-76, what Randomize leaves alone.** Recommended: the list above. The one most open to taste is pitch: with octave
  and coarse left alone a patch stays in tune with the song.
- **d-77, a morph's switches, Types and waves.** Recommended: they change at the middle, so 100 is really B. Otherwise:
  they stay A's throughout, which is smooth all the way, but 100 is then not B.
- **d-78, the Morph slider.** Recommended: one host parameter of its own, the knobs staying at A. Otherwise: it moves
  the knobs themselves, about 80 to 170 host parameters at each step.
- **d-79, two patches or four.** Recommended: two first. Four, on the corners of the pad, would be a later version on
  the same engine.
- **d-80, the order.** Recommended: Randomize, then Morph, then Sound Shaper. Randomize is the smaller and makes the
  blend that Morph uses. Otherwise: Sound Shaper first, as the plan had it.

## The work {#rm-work}

1. **The blend.** Two stores and an amount give a third, by part, each value within its descriptor's range. Check: at 0
   it is A and at 100 it is B, byte for byte, over the factory patches; and rom.2 loads what comes out part way.
2. **Randomize**, its window and Back. Check: what is never touched doesn't move, Back is exact, the same draw gives the
   same patch.
3. **Measure the morph under held notes**: a Type changing (clicks), the cost of an update a block with 16 voices. If a
   change at the middle clicks, it waits for the next note, and the user is told.
4. **The morph's engine**, its parameter, B's waves, the session. Check: at 0 the sound is bit for bit A's.
5. **Its strip**, Keep and Off.

Items 1 and 2 are one version, 3 and 4 one or two, 5 one.
