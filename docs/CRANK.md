# The crank: recording takes and tuning the estimator

The crank is the **PRESETS** encoder: the bottom-left knob of the left-hand group.

## How it is read

The FM-1 reads its encoders through the key matrix, which a 10 kHz timer scans one column per
tick. The crank's A contact is on column 0 and B on column 1, so in **scan** mode each contact is
read once per 11-tick frame, every ~1.1 ms. Every change of the A/B state is timestamped with the
24 MHz TIMER4 and goes into a ring buffer. There is no acceleration, coalescing or UI debounce.

**fast** mode would read each contact every ~0.2 ms. It relies on an unproven guess: that the
crank's contacts also sit on two otherwise unused shift-register outputs (11 and 12), which the
scan already drives for columns 0 and 1. **test** mode checks that guess on the device before we
trust it (see below).

## Recording takes

1. Install the crank debug build (`tools/flash.sh install build/felucca.fwsc`), after asking.
2. Connect USB. Close any serial terminal.
3. Record each take, then press Ctrl-C to end it:

   ```
   .venv/bin/python tools/crank_log.py slow       # ~0.5 turn/s, 20 s, then stop and hold still 2 s
   .venv/bin/python tools/crank_log.py steady     # as even as you can, ~1-2 turns/s, 30 s
   .venv/bin/python tools/crank_log.py fast       # as fast as is comfortable, 15 s
   .venv/bin/python tools/crank_log.py strokes    # steady, with wrist strokes (coups de poignet), 30 s
   .venv/bin/python tools/crank_log.py stops      # crank, stop dead, crank, stop dead... x5
   ```

   Takes are saved in `takes/` (timestamped CSV).
4. Count the clicks in one full turn of the knob, and note it.

## Checking the fast wiring (test mode)

```
.venv/bin/python tools/crank_log.py wiring --mode test     # crank steadily ~20 s
.venv/bin/python tools/crank_log.py x --status             # prints the counters
```

| Counter | Meaning |
| --- | --- |
| `agree` / `disagree` | Each scan reading of A or B against the latest extra reading of the same pin. If nearly everything agrees while cranking (and `extra_reads` grows), A and B really are on outputs 11/12. |
| `stray` | The crank's row reading "closed" on a column that shouldn't reach it. Should stay 0. |
| `lost` | Edges dropped because the ring was full. Should stay 0. |

While in test mode, also press a few keys and buttons: no wrong notes or ghost presses should
appear. If everything holds, use `--mode fast` for the takes; otherwise stay with `scan`. The
mode is not saved: it is `scan` after every power-on.

## Evaluating

```
.venv/bin/python tools/crank_eval.py takes/<take>.csv --set detents=<clicks per turn> \
    --plot takes/<take>.png [--steady 3:25] [--stops 12.4 --stops 15.1]
```

The tool reports the acceptance numbers and plots three panels:

- the per-edge speed and the estimate, with strokes marked;
- the acceleration signal that drives the chien;
- the learned spacing calibration.

For a real take, `--steady T0:T1` marks the steady stretch and `--stops T` the moments you
stopped.

Acceptance:

| | Target |
| --- | --- |
| Ripple above 5 Hz (steady cranking) | < 2 % RMS, largest periodic line < 1 % |
| Stop | speed under 2 % of what it was within 150 ms of the last edge |
| Strokes | every wrist stroke detected; none during steady cranking |

## The estimator (`dsp/crank.c`)

Each step is a setting (`--set name=value`):

| Setting | Default | |
| --- | --- | --- |
| `detents` | 24 | clicks per turn (4 edges each): 24 on our unit, counted by hand |
| `window_s` | 0.025 | speed over the last k edges spanning at least this long; k is a multiple of 4, so the uneven spacing of the four quadrature states cancels. 0 = per edge |
| `tau_s` | 0.015 | final one-pole smoothing: the "crank response" knob |
| `tracker`, `ab_alpha`, `ab_beta` | 0, 0.5, 0.1 | optional alpha-beta tracker on the edge positions instead of the window |
| `stop_k`, `stop_min_s`, `stop_max_s` | 3, 0.03, 0.12 | stopped when no edge comes for `stop_k` x the last interval (clamped). Between edges the speed is also capped at "next edge right now" |
| `cal_enable`, `cal_rate`, `cal_steady` | 1, 0.01, 0.15 | learn each quadrature state's share of the cycle, during steady cranking (cycle length within 15 %) |
| `cal_rev`, `rev_rate` | 1, 0.05 | learn each detent cycle's length around the turn (wheel eccentricity: a ripple at the rotation rate) |
| `stroke_ratio`, `stroke_min_rps` | 1.35, 0.5 | a stroke: the fast speed exceeds the slow one by this ratio and by this much |
| `stroke_fast_s`, `stroke_slow_s` | 0.010, 0.150 | the two speeds' time constants |
| `stroke_refractory_s`, `stroke_floor_rps` | 0.1, 0.3 | minimum gap between strokes; no strokes below this speed |

The two calibration tables (4 + one per detent) will be saved with the settings on the device
(Phase 3).

## Simulated takes

`tools/crank_sim.py` makes takes from a model, with the true speed beside them: unequal state
arcs, 2 % eccentricity, contact bounce, and the scan's sampling. `tools/crank_check.sh` runs the
acceptance on them. Results on 2026-12-02:

- ripple ≤ 0.8 % RMS;
- stops 0–90 ms;
- 17/17 strokes, no false ones.

Real takes decide.
