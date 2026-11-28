#!/usr/bin/env python3
"""Extract Low Carbon London households x one billing month into lcl_input.h.

One or more households (same month) are compiled into a single executable that
bills them one after another.

Also writes the plaintext reference result (lcl-billing.out) computed independently
in Python, so `make test` checks the C++ (NA/DO/ENC) result against it.

Usage:
  python3 scripts/lcl_extract.py --readings 'Power-Networks-LCL-June2015/*.csv' \
      --tariff Tariffs.csv --household MAC000002 --month 2013-07
  # several households in one executable:
  python3 scripts/lcl_extract.py ... --household MAC000002 --household MAC000003 --month 2013-07
  python3 scripts/lcl_extract.py ... --households-file households.txt --month 2013-07
  e.g., ~/lcl-venv/bin/python scripts/lcl_extract.py --readings lcl_dtou_2013.csv --tariff tariffs.xlsx     --household MAC003157 --household MAC003157     --month 2013-07 --allow-repeats

Assumptions to VERIFY against your copy of the dataset (see the UKDS user guide, SN 7857):
  * Reading timestamps mark the END of each half-hour (UKDS guide), in GMT.
    Override with --reading-ts start if your release stamps the start of the interval.
  * Tariff timestamps mark the START of the half-hour they price. Override with --tariff-ts.
  * Tariff file has either band labels (High/Normal/Low) or numeric prices in GBP/kWh.
  * Band rates default to the published dToU rates; check Low (3.99p vs 3.90p is
    reported inconsistently across sources) and the flat rate (14.228p).
"""
import argparse, csv, glob, sys
from datetime import datetime, timedelta, timezone
from decimal import Decimal, ROUND_HALF_UP
try:
    from zoneinfo import ZoneInfo
except ImportError:               # Python < 3.9: pip install backports.zoneinfo tzdata
    from backports.zoneinfo import ZoneInfo

LONDON = ZoneInfo("Europe/London")
HALF = timedelta(minutes=30)
BANDS = {"low": 0, "normal": 1, "high": 2}


def parse_ts(s):
    s = s.strip()[:19]
    return datetime.strptime(s, "%Y-%m-%d %H:%M:%S").replace(tzinfo=timezone.utc)


def find_col(header, *needles):
    for i, h in enumerate(header):
        if all(n in h.strip().lower() for n in needles):
            return i
    sys.exit(f"cannot find column containing {needles} in {header}")


def month_slots(month):
    """Slot start times (UTC) covering a local-time (Europe/London) calendar month."""
    y, m = map(int, month.split("-"))
    start = datetime(y, m, 1, tzinfo=LONDON).astimezone(timezone.utc)
    ny, nm = (y + 1, 1) if m == 12 else (y, m + 1)
    end = datetime(ny, nm, 1, tzinfo=LONDON).astimezone(timezone.utc)
    days = (datetime(ny, nm, 1) - datetime(y, m, 1)).days
    slots, t = [], start
    while t < end:
        slots.append(t)
        t += HALF
    return slots, days


def load_readings(paths, households, shift):
    readings = {h: {} for h in households}
    groups = {}
    for path in paths:
        with open(path, newline="") as f:
            r = csv.reader(f)
            header = next(r)
            c_id = find_col(header, "lclid")
            c_ts = find_col(header, "datetime")
            c_kwh = find_col(header, "kwh")
            c_grp = find_col(header, "stdortou")
            for row in r:
                h = row[c_id]
                if h not in readings:
                    continue
                groups[h] = row[c_grp]
                v = row[c_kwh].strip()
                if not v or v.lower() == "null":
                    continue
                t = parse_ts(row[c_ts]) - shift
                wh = int((Decimal(v) * 1000).quantize(Decimal(1), ROUND_HALF_UP))
                readings[h].setdefault(t, wh)     # keep first copy of duplicate rows
    return readings, groups


def load_tariff(path, shift, rates):
    rows = []
    if path.endswith(".xlsx"):
        import openpyxl
        ws = openpyxl.load_workbook(path, read_only=True).active
        it = ws.iter_rows(values_only=True)
        header = [str(h) for h in next(it)]
        rows = [[str(c) for c in row] for row in it]
    else:
        with open(path, newline="") as f:
            r = csv.reader(f)
            header = next(r)
            rows = list(r)
    c_ts = find_col(header, "date")
    c_val = next(i for i in range(len(header)) if i != c_ts)
    tariff = {}
    for row in rows:
        t = parse_ts(row[c_ts]) - shift
        v = row[c_val].strip()
        if v.lower() in BANDS:
            band = BANDS[v.lower()]
            price = rates[band]
        else:  # numeric GBP/kWh -> milli-pence/kWh
            price = int((Decimal(v) * 100000).quantize(Decimal(1), ROUND_HALF_UP))
            band = min(range(3), key=lambda b: abs(rates[b] - price))
        tariff[t] = (price, band)
    return tariff


def c_rows(vals, per_line=16):
    lines = [", ".join(str(v) for v in vals[i:i + per_line]) for i in range(0, len(vals), per_line)]
    return "  " + ",\n  ".join(lines)


def c_array(name, vals):
    return f"static const uint64_t {name}[N_SLOTS] = {{\n" + c_rows(vals) + "\n};\n"


def c_matrix(name, rows):
    body = ",\n".join(" {\n" + c_rows(r) + "\n }" for r in rows)
    return f"static const uint64_t {name}[N_HOUSEHOLDS][N_SLOTS] = {{\n" + body + "\n};\n"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--readings", required=True, help="glob of LCL CSV files")
    ap.add_argument("--tariff", required=True, help="tariff schedule (.csv or .xlsx)")
    ap.add_argument("--household", action="append", default=[],
                    help="household ID; repeat to bill several in one executable")
    ap.add_argument("--households-file", help="file with one household ID per line")
    ap.add_argument("--allow-repeats", action="store_true",
                    help="keep repeated households (e.g. A A B, for timing diagnostics)")
    ap.add_argument("--month", required=True, help="YYYY-MM (local London time)")
    ap.add_argument("--reading-ts", choices=["start", "end"], default="end")
    ap.add_argument("--tariff-ts", choices=["start", "end"], default="start")
    ap.add_argument("--low-mp", type=int, default=3990)
    ap.add_argument("--normal-mp", type=int, default=11760)
    ap.add_argument("--high-mp", type=int, default=67200)
    ap.add_argument("--flat-mp", type=int, default=14228)
    ap.add_argument("--standing-mp-per-day", type=int, default=0,
                    help="standing charge (milli-pence/day); LCL publishes none, so 0 by default")
    ap.add_argument("--max-missing", type=float, default=0.10,
                    help="skip households with more than this fraction of missing slots")
    ap.add_argument("--out-dir", default=".")
    a = ap.parse_args()

    households = list(a.household)
    if a.households_file:
        with open(a.households_file) as f:
            households += [l.strip() for l in f if l.strip()]
    if not a.allow_repeats:
        households = list(dict.fromkeys(households))   # de-duplicate, keep order
    if not households:
        sys.exit("give --household (repeatable) or --households-file")

    rates = [a.low_mp, a.normal_mp, a.high_mp]
    paths = sorted(glob.glob(a.readings))
    if not paths:
        sys.exit("no reading files matched")
    readings, groups = load_readings(paths, set(households),
                                     HALF if a.reading_ts == "end" else timedelta(0))
    tariff = load_tariff(a.tariff, HALF if a.tariff_ts == "end" else timedelta(0), rates)
    slots, days = month_slots(a.month)

    # Public tariff schedule for the month: shared by every household.
    price, band, no_price = [], [], 0
    for t in slots:
        p = tariff.get(t)
        if p is None:
            no_price += 1
            p = (a.normal_mp, 1)
        price.append(p[0]); band.append(p[1])
    n = len(slots)
    if no_price:
        print(f"warning: {no_price}/{n} slots have no tariff entry (defaulted to Normal); "
              f"check --tariff-ts and that the month is inside the 2013 trial", file=sys.stderr)

    standing = a.standing_mp_per_day * days * 1000
    rnd = lambda x: (x + standing + 500000) // 1000000

    kept, all_wh, all_valid, n_missing, out = [], [], [], [], ""
    for hh in households:
        if hh not in groups:
            print(f"skip {hh}: not found", file=sys.stderr); continue
        r = readings[hh]
        wh = [r.get(t, 0) for t in slots]
        valid = [1 if t in r else 0 for t in slots]
        missing = valid.count(0)
        if missing > a.max_missing * n:
            print(f"skip {hh}: {missing}/{n} slots missing", file=sys.stderr); continue

        # Independent plaintext reference (mirrors the authorized billing function).
        est = sum(w for w, ok in zip(wh, valid) if ok) // max(1, sum(valid))
        filled = [w if ok else est for w, ok in zip(wh, valid)]
        bill_dtou = rnd(sum(f * p for f, p in zip(filled, price)))
        bill_flat = rnd(sum(filled) * a.flat_mp)
        peak = max(filled)
        high = sum(f for f, b in zip(filled, band) if b == BANDS["high"])

        kept.append(hh); all_wh.append(wh); all_valid.append(valid); n_missing.append(missing)
        out += (f"LCL household: {hh}  month: {a.month}  slots: {n}  missing: {missing}\n"
                f"dToU bill (pence): {bill_dtou}\nFlat-tariff bill (pence): {bill_flat}\n"
                f"Peak half-hour (Wh): {peak}\nHigh-band energy (Wh): {high}\n")

    if not kept:
        sys.exit(f"no usable households for {a.month} (all missing more than "
                 f"{a.max_missing:.0%} of slots); pick other households or raise --max-missing")

    ids = ", ".join(f'"{h}"' for h in kept)
    grp = ", ".join(f"{h} ({groups[h]})" for h in kept)
    hdr = (
        "// Generated by scripts/lcl_extract.py -- do not edit.\n"
        f"// Source: Low Carbon London, month {a.month}, households: {grp}\n"
        "#ifndef LCL_INPUT_H\n#define LCL_INPUT_H\n#include <stdint.h>\n\n"
        f"#define N_HOUSEHOLDS {len(kept)}\n#define N_SLOTS {n}\n#define N_DAYS {days}\n"
        f"#define BILLING_MONTH \"{a.month}\"\n"
        "#define BAND_LOW 0\n#define BAND_NORMAL 1\n#define BAND_HIGH 2\n"
        f"static const char *HOUSEHOLD_ID[N_HOUSEHOLDS] = {{ {ids} }};\n"
        f"static const int N_MISSING[N_HOUSEHOLDS] = {{ {', '.join(map(str, n_missing))} }};\n"
        f"static const uint64_t FLAT_PRICE_MP = {a.flat_mp};\n"
        f"static const uint64_t STANDING_MP_PER_DAY = {a.standing_mp_per_day};\n\n"
        + c_matrix("READING_WH", all_wh) + c_matrix("VALID", all_valid)
        + c_array("PRICE_MP", price) + c_array("BAND", band) + "\n#endif\n"
    )
    with open(f"{a.out_dir}/lcl_input.h", "w") as f:
        f.write(hdr)
    with open(f"{a.out_dir}/lcl-billing.out", "w") as f:
        f.write(out)
    print(out, end="")
    print(f"{len(kept)} household(s) in lcl_input.h", file=sys.stderr)


if __name__ == "__main__":
    main()