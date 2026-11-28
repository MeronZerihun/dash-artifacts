#!/usr/bin/env python3
"""Checks for harm.py (code validation on SYNTHETIC data; says nothing about
real households). Run from the harm folder:  python tests/check_harm.py
  1. local_grid() against zoneinfo, including both 2013 clock changes
  2. the detector on synthetic homes with seasonal lighting, cycling fridges,
     PERFECTLY REGULAR routines (the failure seen on real data with the
     discarded timer correction), low consumers, small timer loads
  3. the holiday check: sees planted holiday trips, and shows NO spike when
     there are none (it must not manufacture spikes from seasonality)
  4. small helpers; month_bills() against lcl_extract.py's reference bills"""
import os, sys, subprocess
from datetime import date, datetime, timedelta, timezone
from zoneinfo import ZoneInfo
import numpy as np
sys.path.insert(0, os.getcwd())
import harm
from harm import N_DAYS, DATES, local_grid, to_local_cube

fails = 0
def check(cond, msg):
    global fails
    print(("ok   " if cond else "FAIL ") + msg)
    fails += not cond

# ---------------------------------------------------------------- 1. local time
s, day, hh = local_grid()
lon, t0 = ZoneInfo("Europe/London"), datetime(2013, 1, 1, tzinfo=timezone.utc)
bad = 0
for k in range(len(s)):
    lt = (t0 + timedelta(minutes=30 * int(s[k]))).astimezone(lon)
    bad += (lt.date() != DATES[day[k]]) or (lt.hour * 2 + lt.minute // 30 != hh[k])
check(bad == 0, f"local_grid matches zoneinfo for all {len(s)} kept slots")
check(len(s) == N_DAYS * 48 - 2, "exactly the 2 repeated autumn half-hours are dropped")
cells = np.zeros((N_DAYS, 48), int)
np.add.at(cells, (day, hh), 1)
spring, autumn = DATES.index(date(2013, 3, 31)), DATES.index(date(2013, 10, 27))
check(cells.max() == 1, "no local cell written twice")
check(cells[spring].sum() == 46 and cells[spring, 2:4].sum() == 0, "31 Mar: local 01:00-01:59 empty")
check(cells[autumn].sum() == 48, "27 Oct: all 48 local cells filled")
k = list(s).index(autumn * 48)
check(day[k] == autumn and hh[k] == 2, "27 Oct: local 01:00 comes from 00:00 UTC (first occurrence)")
wh = (np.arange(N_DAYS * 48) % 60000).astype(np.uint16)[None, :]
wh[0, 100] = harm.MISSING
c = to_local_cube(wh)
check(np.isnan(c[0, 2, 4]) and np.isnan(c[0, spring, 2]), "MISSING and nonexistent cells are NaN")

# ---------------------------------------------------------------- 2. synthetic homes
H = 150
dark = 1 + 0.6 * np.cos(2 * np.pi * (np.arange(N_DAYS) - 354) / 365)   # lighting, max 21 Dec
easter = [DATES.index(date(2013, 3, 29)) + i for i in range(4)]
xmas = [DATES.index(date(2013, 12, 24)) + i for i in range(4)]
aug1 = DATES.index(date(2013, 8, 1))
REGULAR = range(10, 30)          # homes with zero day-to-day jitter in their routine
LOW = range(0, 10)               # very low consumers
TIMER = 30                       # 20-day August absence with two small timer loads


def generate(holiday_trips, seed):
    rng = np.random.default_rng(seed)
    planted = np.zeros((H, N_DAYS), bool)
    cube = np.zeros((H, N_DAYS, 48))
    for h in range(H):
        base = rng.uniform(30, 160)
        scale = rng.uniform(25, 70) if h in LOW else rng.uniform(150, 450)
        jitter = 0.0 if h in REGULAR else 0.3
        wake = rng.uniform(5, 8.5)
        fridge = 35 * (rng.random((N_DAYS, 48)) < 0.33)
        x = base + fridge + rng.normal(0, 6, (N_DAYS, 48))
        for d in range(N_DAYS):
            o = int(2 * (wake + rng.normal(0, jitter)))
            x[d, o:o + 3] += scale * rng.uniform(0.8, 1.5, 3)        # morning routine
            ev = np.arange(34, 46)
            x[d, ev] += scale * dark[d] * rng.uniform(0, 1.5, 12) * (rng.random(12) < 0.7)
            x[d, 16:34] += scale * 0.6 * rng.uniform(0, 1, 18) * (rng.random(18) < 0.15)
        trips = []
        if holiday_trips and rng.random() < 0.3:
            trips.append(range(easter[0] - rng.integers(0, 3), easter[-1] + 1 + rng.integers(0, 3)))
        if holiday_trips and rng.random() < 0.4:
            trips.append(range(xmas[0] - rng.integers(0, 2), xmas[-1] + 1 + rng.integers(0, 2)))
        for _ in range(rng.integers(0, 3)):                           # trips at random dates
            st = int(rng.integers(5, N_DAYS - 20))
            trips.append(range(st, st + int(rng.integers(2, 15))))
        if h == TIMER:
            trips.append(range(aug1, aug1 + 20))
        for t in trips:
            for d in t:
                if 0 <= d < N_DAYS:
                    planted[h, d] = True
                    x[d] = base + fridge[d] + rng.normal(0, 6, 48)
                    if h == TIMER:
                        x[d, [15, 39]] += 40                        # timer loads below delta
        cube[h] = np.clip(x, 0, 60000)
    su = np.arange(N_DAYS * 48)                                       # local -> UTC
    loc = su + np.where((su >= spring * 48 + 2) & (su < autumn * 48 + 2), 2, 0)
    whs = cube.reshape(H, -1)[:, np.minimum(loc, N_DAYS * 48 - 1)].astype(np.uint16)
    whs[rng.random(whs.shape) < 0.002] = harm.MISSING
    return whs, planted


whs, planted = generate(True, 11)
lc = to_local_cube(whs)
base = harm.base_load(lc)
normal = np.array([h not in LOW for h in range(H)])
for delta in harm.SENSITIVITY_DELTAS:
    _, absent, known, runs, ok = harm.detect(lc, base, delta)
    m = ok & normal
    hit = runs & m[:, None]
    prec = (hit & planted).sum() / max(hit.sum(), 1)
    rec = (hit & planted).sum() / max((planted & known & m[:, None]).sum(), 1)
    print(f"     delta={delta:g}: normal homes precision {prec:.3f}, recall {rec:.3f}")
    if delta == 60:
        check(prec >= 0.95 and rec >= 0.95, "delta=60: planted absences recovered in normal homes")
        reg = [h for h in REGULAR]
        check(not (runs[reg] & ~planted[reg]).any(), "perfectly regular routines never flagged")
        got = runs[TIMER, aug1:aug1 + 20].sum()
        check(not runs[TIMER, aug1 + 20:aug1 + 31].any(), "timer home: return days not flagged")
        print(f"     known limitation (conservative), timer loads + fridge cycling: "
              f"{got}/20 absent days detected")
        lowfp = (runs[list(LOW)] & ~planted[list(LOW)] & ok[list(LOW), None]).sum()
        print(f"     known limitation, low consumers: {lowfp} false multi-day-absence days "
              f"({(~ok[list(LOW)]).sum()}/{len(LOW)} low homes excluded)")
        hc = dict((n, (e, c)) for n, e, c, _ in harm.holiday_check(runs, known, ok))
        check(hc["pooled"][0] > 3 * hc["pooled"][1],
              f"holiday check sees planted trips: {100 * hc['pooled'][0]:.1f}% vs {100 * hc['pooled'][1]:.1f}%")

# ---------------------------------------------------------------- 3. null test
whs0, _ = generate(False, 12)
lc0 = to_local_cube(whs0)
for delta in harm.SENSITIVITY_DELTAS:
    _, absent0, known0, runs0, ok0 = harm.detect(lc0, harm.base_load(lc0), delta)
    hc0 = dict((n, (e, c)) for n, e, c, _ in harm.holiday_check(runs0, known0, ok0))
    e, c = hc0["pooled"]
    check(e <= 1.5 * c + 0.01, f"null (no holiday trips), delta={delta:g}: no spike, "
          f"{100 * e:.1f}% on holidays vs {100 * c:.1f}% on controls")

# ---------------------------------------------------------------- 4. helpers, bills
f = np.array([[0, 1, 1, 0, 1, 0, 1, 1, 1]], bool)
check((harm.runs_of(f, 2) == np.array([[0, 1, 1, 0, 0, 0, 1, 1, 1]], bool)).all(), "runs_of on a hand-made row")
check(harm.longest_run([0, 1, 1, 0, 1, 1, 1]) == 3 and harm.longest_run([]) == 0, "longest_run")
r = np.zeros((2, N_DAYS), bool); u = np.ones((2, N_DAYS), bool)
r[0, easter] = True
res = dict((n, (e, c, k)) for n, e, c, k in harm.holiday_check(r, u, np.array([True, True])))
check(abs(res["Easter"][0] - 0.5) < 1e-9 and res["Easter"][1] == 0, "holiday_check: Easter rate exact")
ctl = {d + k for d in xmas for k in harm.CONTROL_OFFSETS if 0 <= d + k < N_DAYS}
check(res["Christmas"][2] == len([d for d in ctl if DATES[d] not in harm.NOT_CONTROL]),
      "holiday_check: Christmas controls exclude the holiday season")

dm = os.environ.get("DASH_MODEL_DIR", "../dash-model")
ref, csv_in = f"{dm}/build/synth/jul/lcl-billing.out", f"{dm}/build/synth/synthetic_readings.csv"
if os.path.exists(ref) and os.path.exists(csv_in):
    cache = "/tmp/check_harm_synth_cache.npz"
    subprocess.run([sys.executable, "build_cache.py", csv_in, cache], check=True, stdout=subprocess.DEVNULL)
    z = np.load(cache)
    b, _ = harm.month_bills(z["wh"], "2013-07", f"{dm}/build/synth/synthetic_tariff.csv", f"{dm}/scripts")
    want, hid = {}, None
    for line in open(ref):
        if line.startswith("LCL household"):
            hid = line.split()[2]
        if line.startswith("dToU bill"):
            want[hid] = int(line.split()[-1])
    got = {str(i): int(v) for i, v in zip(z["ids"], b)}
    check(all(got[k] == v for k, v in want.items()), f"month_bills == lcl_extract reference bills {want}")
else:
    print(f"skip month_bills check: run `make synth-test` in {dm} first")

print("\nALL CHECKS PASSED" if not fails else f"\n{fails} CHECK(S) FAILED")
sys.exit(fails != 0)
