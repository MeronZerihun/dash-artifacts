#!/usr/bin/env python3
"""Build a compact cache of LCL readings for the harm demonstration (Task 1).

One streaming pass over the filtered CSV (e.g. lcl_dtou_2013.csv). The output is
an .npz with:
  wh      uint16 [households x 17520]  Wh per half-hour, MISSING = 65535
  ids     household IDs (row order)
  t0      "2013-01-01T00:00:00Z": start of slot 0
Slot s covers [t0 + 30 min * s, t0 + 30 min * (s + 1)) in UTC (GMT). LCL
timestamps mark the END of each half-hour, as in lcl_extract.py. Conversion to
London local time happens in the analysis, not here.

Same rules as lcl_extract.py: only stdorToU == "ToU" rows; empty or "Null"
readings are missing; Wh = round-half-up(kWh * 1000); for duplicate rows the
first copy is kept.

Memory: about 35 KB per household (~40 MB for 1,100 households); the CSV is
streamed, never loaded whole.

Usage:
  ~/lcl-venv/bin/python build_cache.py lcl_dtou_2013.csv lcl_cache_2013.npz
"""
import csv, sys, time
from datetime import date
import numpy as np

YEAR = 2013
N_SLOTS = 365 * 48
MISSING = np.uint16(65535)
MAX_WH = 65534


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    src, dst = sys.argv[1], sys.argv[2]

    # "YYYY-MM-DD" -> day index; one extra day for the 2014-01-01 00:00 end stamp.
    day_of = {date.fromordinal(date(YEAR, 1, 1).toordinal() + d).isoformat(): d for d in range(366)}

    rows_of, arrays = {}, []
    n_rows = n_null = n_dup = n_out = n_other = n_clip = 0
    t_start = time.time()
    with open(src, newline="") as f:
        r = csv.reader(f)
        header = next(r)
        cols = [h.strip().lower() for h in header]
        c_id = next(i for i, h in enumerate(cols) if "lclid" in h)
        c_grp = next(i for i, h in enumerate(cols) if "stdortou" in h)
        c_ts = next(i for i, h in enumerate(cols) if "datetime" in h)
        c_kwh = next(i for i, h in enumerate(cols) if "kwh" in h)
        for row in r:
            n_rows += 1
            if n_rows % 2_000_000 == 0:
                print(f"  {n_rows / 1e6:.0f}M rows, {len(arrays)} households, "
                      f"{time.time() - t_start:.0f}s", file=sys.stderr, flush=True)
            if row[c_grp].strip() != "ToU":
                n_other += 1
                continue
            ts = row[c_ts]
            d = day_of.get(ts[:10])
            if d is None:
                n_out += 1
                continue
            # end-of-interval stamp -> start slot
            s = d * 48 + int(ts[11:13]) * 2 + int(ts[14:16]) // 30 - 1
            if not 0 <= s < N_SLOTS:
                n_out += 1
                continue
            v = row[c_kwh].strip()
            if not v or v.lower() == "null":
                n_null += 1
                continue
            hid = row[c_id]
            k = rows_of.get(hid)
            if k is None:
                k = rows_of[hid] = len(arrays)
                arrays.append(np.full(N_SLOTS, MISSING, dtype=np.uint16))
            a = arrays[k]
            if a[s] != MISSING:
                n_dup += 1
                continue
            wh = int(float(v) * 1000 + 0.5)   # kWh has 3 decimals: exact half-up
            if wh > MAX_WH:
                wh, n_clip = MAX_WH, n_clip + 1
            a[s] = wh

    ids = np.array(list(rows_of.keys()))
    wh = np.vstack(arrays) if arrays else np.zeros((0, N_SLOTS), np.uint16)
    np.savez_compressed(dst, wh=wh, ids=ids, t0=f"{YEAR}-01-01T00:00:00Z")

    present = (wh != MISSING).sum(axis=1) if len(wh) else np.array([])
    cov = present / N_SLOTS
    print(f"read {n_rows:,} rows in {time.time() - t_start:.0f}s: {n_other:,} non-ToU, "
          f"{n_out:,} outside 2013, {n_null:,} null, {n_dup:,} duplicate, {n_clip:,} clipped")
    print(f"{len(ids)} households -> {dst}")
    if len(ids):
        for lo in (0.98, 0.90, 0.50):
            print(f"  households with >= {lo:.0%} of 2013's half-hours: {(cov >= lo).sum()}")
        print(f"  median coverage {np.median(cov):.1%}; "
              f"readings present {present.sum():,} of {wh.size:,}")


if __name__ == "__main__":
    main()
