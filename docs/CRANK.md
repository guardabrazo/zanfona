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
| `bounce_s` | 0.002 | a step back undone within this is contact bounce, and both edges are dropped (measured: flickers of 0.1-0.5 ms, ~0.5 per second of cranking) |
| `window_s` | 0.025 | speed over the last k edges spanning at least this long; k is a multiple of 4, so the uneven spacing of the four quadrature states cancels. 0 = per edge |
| `tau_s`, `tau_stop_s` | 0.015, 0.005 | final one-pole smoothing (the "crank response" knob), and a quicker release once stopped |
| `tracker`, `ab_alpha`, `ab_beta` | 0, 0.5, 0.1 | optional alpha-beta tracker on the edge positions instead of the window |
| `stop_k`, `stop_min_s`, `stop_max_s` | 6, 0.03, 0.12 | stopped when the current state lasts `stop_k` x its expected share of the last click (clamped). Between edges the speed is capped at what the 4-edge window would read if the next edge came right now. Judging by whole clicks matters: slow cranking rests in each click (state 0 takes ~45 % of the cycle). A larger `stop_max_s` gives fewer dropouts below ~0.5 turn/s and a later stop |
| `cal_enable`, `cal_rate`, `cal_steady` | 1, 0.01, 0.15 | learn each quadrature state's share of the cycle, during steady cranking (cycle length within 15 %) |
| `cal_rev`, `rev_rate` | 1, 0.05 | learn each detent cycle's length around the turn (wheel eccentricity: a ripple at the rotation rate) |
| `stroke_ratio`, `stroke_min_rps` | 1.8, 0.5 | a stroke: the fast speed exceeds the slow one by this ratio and by this much |
| `stroke_fast_s`, `stroke_slow_s` | 0.010, 0.150 | the two speeds' time constants |
| `stroke_refractory_s`, `stroke_floor_rps` | 0.1, 0.3 | minimum gap between strokes; no strokes below this speed. A stroke also re-arms only once the burst has fallen halfway back, so one burst gives one stroke |

The two calibration tables (4 + one per detent) will be saved with the settings on the device
(Phase 3).

## Real takes (2026-12-02)

Fast mode, the 3D-printed crank on the PRESETS knob. The takes are in `takes/`; the plots in
`docs/img/crank/` show the final settings.

| Take | What it showed | Result |
| --- | --- | --- |
| [slow](img/crank/slow.png), ~0.5 turn/s | contact bounce (19 flickers in 40 s, each undone within 0.5 ms); the knob rests in every click | bounce filter; stops and the cap judged per click |
| [steady](img/crank/steady.png), ~1.1 turn/s | speed follows the hand smoothly | 0.5 % RMS at the click rate (~26 Hz): the measurement's own ripple. 3.3 % above 5 Hz in all, a broad 5-10 Hz hump with no lines: the hand's tremor, not the estimator. Smoothing it is a sound choice (`tau_s`), by ear in Phase 2 |
| [fast](img/crank/fast.png), ~1.8 turn/s, peaks 2.7 | the hand pushes harder in one part of each turn: speed swings ~1.5x once per turn | `stroke_ratio` 1.8: no false strokes |
| [strokes](img/crank/strokes.png), 10 wrist flicks | real strokes peak at 2.9-7x the base speed, 60-250 ms wide | 10/10 detected, no doubles (plus the start from rest) |
| [stops](img/crank/stops.png), 4 stops | the hand slows over ~0.2 s, then stops | under 2 % of the speed 132 ms after the last edge (target 150 ms) |

The playing range is 0-3 turns/s, about 300 edges/s at most: fast mode (every ~0.2 ms) and
scan mode (every ~1.1 ms) both keep up.

Known trade-off: cranking below ~0.5 turn/s can still drop briefly to zero during a click's rest
(8 times in the 20 s strokes take, whose base speed was ~0.5 turn/s).

## Simulated takes

`tools/crank_sim.py` makes takes from a model, with the true speed beside them: unequal state
arcs, 2 % eccentricity, contact bounce, and the scan's sampling. `tools/crank_check.sh` runs the
acceptance on them. The simulated strokes are sized as measured (2.9-7x the base speed). Results with the final
settings, on 2026-12-02:

- ripple ≤ 0.8 % RMS;
- stops ≤ 120 ms;
- 12/12 strokes, no false ones.
