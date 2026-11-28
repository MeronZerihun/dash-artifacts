#!/usr/bin/env python3
"""SYNTHETIC cache with PLANTED absences and routines, to test harm.py's
detectors (code validation only; says nothing about real households)."""
import sys, numpy as np
sys.path.insert(0, ".")
from harm import local_grid, N_DAYS, WEEKEND, DATES
rng = np.random.default_rng(7)
H = 60
day, hh, s = local_grid()
wh = np.zeros((H, N_DAYS * 48), np.uint16)
planted = np.zeros((H, N_DAYS), bool)
true_onset = np.zeros((H, 2))
for h in range(H):
    base = rng.uniform(40, 150)
    wk, we = rng.uniform(6, 8.5), 0.0
    we = wk + rng.uniform(0, 2)
    true_onset[h] = (wk, we)
    cube = base + rng.normal(0, 8, (N_DAYS, 48))
    for d in range(N_DAYS):
        mu = we if WEEKEND[d] else wk
        o = int(round(2 * rng.normal(mu, 0.3)))
        cube[d, o:o + 3] += rng.uniform(80, 300, 3)
        ev = np.arange(34, 46)
        cube[d, ev] += rng.uniform(0, 400, len(ev)) * (rng.random(len(ev)) < 0.7)
        if WEEKEND[d]:
            cube[d, 20:34] += rng.uniform(0, 250, 14) * (rng.random(14) < 0.3)
    if rng.random() < 0.7:                      # 1-3 trips of 3-14 days
        for _ in range(rng.integers(1, 4)):
            start = rng.integers(200, 240) if rng.random() < 0.5 else rng.integers(0, N_DAYS - 15)
            planted[h, start:start + rng.integers(3, 15)] = True
    cube[planted[h]] = base + rng.normal(0, 8, (planted[h].sum(), 48))
    wh[h, s] = np.clip(cube[day, hh], 0, 60000).astype(np.uint16)
wh[rng.random(wh.shape) < 0.002] = 65535      # sprinkle missing readings
ids = np.array([f"SYN{h:06d}" for h in range(H)])
np.savez_compressed("/tmp/synth_harm.npz", wh=wh, ids=ids, t0="2013-01-01T00:00:00Z")
np.savez("/tmp/synth_truth.npz", planted=planted, onset=true_onset)
print("planted absence days:", planted.sum(), "in", (planted.sum(1) > 0).sum(), "households")
