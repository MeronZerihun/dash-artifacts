#!/usr/bin/env python3
"""Pick households for one billing month and generate lcl_input.h.

Selects a LOW and a HIGH consumer among households with near-complete data
for the month, then calls lcl_extract.py with them, so the executable bills
two very different households with the same program.

Usage (from inside lcl-billing/):
  python3 scripts/make_input.py --readings lcl_dtou_2013.csv \
      --tariff tariffs.xlsx --month 2013-07

Selection (all deterministic, so reruns pick the same households):
  * eligible: at least --min-coverage of the month's half-hour slots present
  * LOW  = household at the --low-pct percentile of monthly consumption
  * HIGH = household at the --high-pct percentile
  Percentiles (default 5 and 95) avoid extreme outliers such as near-empty
  homes or faulty meters; use --low-pct 0 --high-pct 100 for the extremes.

Writes lcl_input.h and lcl-billing.out (via lcl_extract.py) and
inputs/selection-<month>.txt recording what was chosen and why.
"""
import argparse, csv, os, subprocess, sys
from datetime import timedelta

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from lcl_extract import HALF, find_col, month_slots, parse_ts  # same slot rules


def monthly_stats(path, month, shift):
    """One pass: per household, number of month slots present and total Wh."""
    slots, _ = month_slots(month)
    slot_set = set(slots)
    # Cheap string pre-filter: only parse rows dated within a day of the month.
    lo = (slots[0] - timedelta(days=1)).strftime("%Y-%m-%d")
    hi = (slots[-1] + timedelta(days=2)).strftime("%Y-%m-%d")
    seen, total = {}, {}
    with open(path, newline="") as f:
        r = csv.reader(f)
        header = next(r)
        c_id, c_ts = find_col(header, "lclid"), find_col(header, "datetime")
        c_kwh, c_grp = find_col(header, "kwh"), find_col(header, "stdortou")
        for row in r:
            d = row[c_ts][:10]
            if d < lo or d > hi or row[c_grp].strip().lower() != "tou":
                continue
            v = row[c_kwh].strip()
            if not v or v.lower() == "null":
                continue
            t = parse_ts(row[c_ts]) - shift
            if t not in slot_set:
                continue
            h = row[c_id]
            s = seen.setdefault(h, set())
            if t in s:                       # duplicate row: count once
                continue
            s.add(t)
            total[h] = total.get(h, 0.0) + float(v)
    return {h: (len(seen[h]), total[h]) for h in seen}, len(slots)


def at_percentile(ranked, pct):
    i = round(pct / 100 * (len(ranked) - 1))
    return ranked[max(0, min(len(ranked) - 1, i))]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--readings", required=True, help="filtered LCL CSV (e.g. lcl_dtou_2013.csv)")
    ap.add_argument("--tariff", required=True)
    ap.add_argument("--month", required=True, help="YYYY-MM")
    ap.add_argument("--min-coverage", type=float, default=0.98,
                    help="fraction of the month's slots that must be present")
    ap.add_argument("--low-pct", type=float, default=5)
    ap.add_argument("--high-pct", type=float, default=95)
    ap.add_argument("--reading-ts", choices=["start", "end"], default="end")
    ap.add_argument("--dry-run", action="store_true", help="only print the selection")
    a = ap.parse_args()

    shift = HALF if a.reading_ts == "end" else timedelta(0)
    stats, n = monthly_stats(a.readings, a.month, shift)
    eligible = sorted(((tot, h, cnt) for h, (cnt, tot) in stats.items()
                       if cnt >= a.min_coverage * n), key=lambda x: (x[0], x[1]))
    if len(eligible) < 2:
        sys.exit(f"only {len(eligible)} dToU household(s) have >= {a.min_coverage:.0%} "
                 f"of {a.month}'s {n} slots; lower --min-coverage or pick another month")

    low = at_percentile(eligible, a.low_pct)
    high = at_percentile(eligible, a.high_pct)
    if low[1] == high[1]:
        sys.exit("low and high selections are the same household; widen the percentiles")

    report = (
        f"month {a.month}: {n} slots; {len(stats)} dToU households with data, "
        f"{len(eligible)} with >= {a.min_coverage:.0%} coverage\n"
        f"LOW  ({a.low_pct:g}th pct):  {low[1]}  {low[0]:.1f} kWh  {low[2]}/{n} slots\n"
        f"HIGH ({a.high_pct:g}th pct): {high[1]}  {high[0]:.1f} kWh  {high[2]}/{n} slots\n"
        f"eligible range: {eligible[0][0]:.1f} - {eligible[-1][0]:.1f} kWh\n"
    )
    print(report, end="")
    if a.dry_run:
        return

    os.makedirs("inputs", exist_ok=True)
    with open(f"inputs/selection-{a.month}.txt", "w") as f:
        f.write(report)
        f.write(f"command: {' '.join(sys.argv)}\n")

    extract = os.path.join(os.path.dirname(os.path.abspath(__file__)), "lcl_extract.py")
    subprocess.check_call([sys.executable, extract, "--readings", a.readings,
                           "--tariff", a.tariff, "--month", a.month,
                           "--reading-ts", a.reading_ts,
                           "--household", low[1], "--household", high[1]],
                          stdout=subprocess.DEVNULL)
    print("wrote lcl_input.h and lcl-billing.out "
          f"(selection recorded in inputs/selection-{a.month}.txt)")


if __name__ == "__main__":
    main()