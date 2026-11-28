#!/usr/bin/env python3
"""Harm demonstration (Task 1): what an untrusted operator can read from raw
half-hourly LCL traces, versus the bill that Dash discloses.

Inference, from the trace alone (no labels, no public information):
  ABSENCE. A day is "absent-like" if at most one half-hour between 07:00 and
  23:00 (local time) rises more than delta Wh above the home's overnight
  minimum (median of nightly 01:00-05:00 minima). A "multi-day absence" is
  >= 2 consecutive absent-like days. delta = 60 Wh by default; summary.txt
  repeats everything for delta = 30, 60, 120 Wh. The rule is conservative:
  a home with loads above delta while empty (e.g. timers) is not flagged.

Credibility check (LCL has no occupancy ground truth): the share of homes in a
multi-day absence on the Easter (29 Mar-1 Apr) and Christmas (24-27 Dec)
holiday days vs the same weekdays 1 and 2 weeks either side. This controls
for season and weekday. Holidays are used only to check the detector.

Inputs:  lcl_cache_2013.npz from build_cache.py; optionally tariffs.xlsx (via
         lcl_extract.py) for the dToU bill of panels A/B.
Outputs (in --out): harm_figure.pdf/.png, summary.txt, households.csv

Usage:
  ~/lcl-venv/bin/python harm.py lcl_cache_2013.npz --tariff <path>/tariffs.xlsx \
      --lcl-extract <dir containing lcl_extract.py> --month 2013-08 --out results
"""
import argparse, os, sys, warnings
from datetime import date, datetime, timedelta, timezone
import numpy as np

warnings.filterwarnings("ignore", message="All-NaN slice encountered")
warnings.filterwarnings("ignore", message="Mean of empty slice")

MISSING = 65535
YEAR = 2013
N_DAYS = 365

# ---------------------------------------------------------------- parameters
P = dict(
    min_coverage=0.98,     # households with >= this share of 2013's half-hours
    night=(2, 10),         # local slots 01:00-05:00: overnight minimum
    waking=(14, 46),       # local slots 07:00-23:00
    delta=60,              # Wh above the overnight minimum = "active" half-hour
    max_active_waking=1,   # absent-like day: at most this many active waking half-hours
    min_run=2,             # multi-day absence: consecutive absent-like days
    max_missing_day=4,     # days with more missing half-hours are "unknown"
    low_signal=0.5,        # homes absent-like on > this share of known days: excluded
    onset=(10, 24),        # morning onset window 05:00-12:00 (drawn in panels A/B)
)
SENSITIVITY_DELTAS = (30, 60, 120)

DATES = [date(YEAR, 1, 1) + timedelta(days=d) for d in range(N_DAYS)]
EVENTS = {
    "Easter": (date(2013, 3, 29), date(2013, 4, 1)),      # Good Friday - Easter Monday
    "Christmas": (date(2013, 12, 24), date(2013, 12, 27)),
}
CONTROL_OFFSETS = (-14, -7, 7, 14)
# Never used as control days: other bank holidays and the Christmas-New Year season.
NOT_CONTROL = {date(2013, 1, 1), date(2013, 5, 6), date(2013, 5, 27), date(2013, 8, 26)} | \
    {date(2013, 12, 20) + timedelta(days=k) for k in range(12)}


# ---------------------------------------------------------------- local time
def local_grid():
    """Map every UTC half-hour of 2013 to (local day, local half-hour 0..47).
    Europe/London 2013: BST from 31 Mar 01:00 UTC to 27 Oct 01:00 UTC. On 27 Oct
    local 01:00-01:59 happens twice; only the first (BST) occurrence is kept.
    On 31 Mar local 01:00-01:59 does not exist (those cells stay NaN).
    Returns (utc_slot, local_day, local_hh), one entry per kept slot."""
    s = np.arange(N_DAYS * 48)
    bst0 = (date(2013, 3, 31) - DATES[0]).days * 48 + 2     # 01:00 UTC
    bst1 = (date(2013, 10, 27) - DATES[0]).days * 48 + 2
    local = s + np.where((s >= bst0) & (s < bst1), 2, 0)
    _, first = np.unique(local, return_index=True)          # first UTC slot per local cell
    first.sort()
    s, local = s[first], local[first]
    keep = local < N_DAYS * 48
    return s[keep], local[keep] // 48, local[keep] % 48


def to_local_cube(wh):
    """[H x 17520] uint16 UTC -> [H x 365 x 48] float32 local time, NaN = missing."""
    s, day, hh = local_grid()
    cube = np.full((wh.shape[0], N_DAYS, 48), np.nan, dtype=np.float32)
    v = wh[:, s].astype(np.float32)
    v[wh[:, s] == MISSING] = np.nan
    cube[:, day, hh] = v                      # (day, hh) pairs are unique by construction
    return cube


# ---------------------------------------------------------------- detector
def base_load(cube):
    """Overnight minimum: median over nights of the 01:00-05:00 minimum."""
    n0, n1 = P["night"]
    return np.nanmedian(np.nanmin(cube[:, :, n0:n1], axis=2), axis=1)


def runs_of(flags, min_run):
    """Boolean [H x D]: True where the day lies in a run of >= min_run True days."""
    out = np.zeros_like(flags)
    for h in range(flags.shape[0]):
        d = 0
        while d < flags.shape[1]:
            if flags[h, d]:
                e = d
                while e + 1 < flags.shape[1] and flags[h, e + 1]:
                    e += 1
                if e - d + 1 >= min_run:
                    out[h, d:e + 1] = True
                d = e + 1
            else:
                d += 1
    return out


def detect(cube, base, delta):
    """Returns active [H x D x 48], absent-like, known, runs [H x D], ok [H]."""
    active = cube > (base[:, None, None] + delta)                   # NaN -> False
    known = np.isnan(cube).sum(axis=2) <= P["max_missing_day"]
    w0, w1 = P["waking"]
    absent = known & (active[:, :, w0:w1].sum(axis=2) <= P["max_active_waking"])
    runs = runs_of(absent, P["min_run"])
    ok = absent.sum(1) / np.maximum(known.sum(1), 1) <= P["low_signal"]
    return active, absent, known, runs, ok


def onsets(active, absent, known):
    o0, o1 = P["onset"]
    win = active[:, :, o0:o1]
    first = np.where(win.any(axis=2), win.argmax(axis=2), -1)
    return np.where((first >= 0) & known & ~absent, (o0 + first) / 2.0, np.nan)


def holiday_check(runs, known, ok):
    """Share of known home-days in a multi-day absence: holiday days vs the same
    weekdays offset by CONTROL_OFFSETS (never a holiday-season day)."""
    r, u = runs[ok], known[ok]

    def rate(days):
        return (r[:, days] & u[:, days]).sum() / max(u[:, days].sum(), 1)

    out, ev_all, ct_all = [], [], set()
    for name, (a, b) in EVENTS.items():
        ev = [d for d in range(N_DAYS) if a <= DATES[d] <= b]
        ct = sorted({e + k for e in ev for k in CONTROL_OFFSETS
                     if 0 <= e + k < N_DAYS and DATES[e + k] not in NOT_CONTROL})
        ev_all += ev
        ct_all |= set(ct)
        out.append((name, rate(ev), rate(ct), len(ct)))
    out.append(("pooled", rate(ev_all), rate(sorted(ct_all)), len(ct_all)))
    return out


def longest_run(row):
    best = cur = 0
    for v in row:
        cur = cur + 1 if v else 0
        best = max(best, cur)
    return best


# ---------------------------------------------------------------- bills
def month_bills(wh, month, tariff_path, extract_dir):
    """dToU bill (pence) per household for a local month, as the billing program
    computes it: missing slots filled with the integer mean, rounded half-up."""
    sys.path.insert(0, extract_dir)
    from lcl_extract import load_tariff, month_slots
    rates = [3990, 11760, 67200]                       # lcl_extract.py defaults
    tariff = load_tariff(tariff_path, timedelta(0), rates)   # tariff stamps = slot start
    slots, _ = month_slots(month)
    t0 = datetime(YEAR, 1, 1, tzinfo=timezone.utc)
    idx = np.array([int((t - t0).total_seconds() // 1800) for t in slots])
    if idx.min() < 0 or idx.max() >= wh.shape[1]:
        sys.exit(f"--month {month} is not inside {YEAR}")
    price = np.array([tariff.get(t, (11760, 1))[0] for t in slots], dtype=np.int64)
    w = wh[:, idx].astype(np.int64)
    ok = w != MISSING
    est = np.where(ok, w, 0).sum(axis=1) // np.maximum(ok.sum(axis=1), 1)
    filled = np.where(ok, w, est[:, None])
    cost = (filled * price[None, :]).sum(axis=1)
    return (cost + 500000) // 1000000, ok.mean(axis=1)


# ---------------------------------------------------------------- figure
def plot(path, panels, daily_rate, n_hh, delta):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    import matplotlib.dates as mdates
    from matplotlib.colors import LogNorm
    from matplotlib.gridspec import GridSpec

    # Use a consistent serif typeface throughout the figure.
    # Matplotlib selects the first installed font in this fallback list.
    plt.rcParams.update({
        "font.family": "serif",
        "font.serif": [
            "Times New Roman",
            "Nimbus Roman",
            "Liberation Serif",
            "DejaVu Serif",
        ],
        "mathtext.fontset": "stix",
        # Embed scalable TrueType fonts in the PDF output.
        "pdf.fonttype": 42,
        "ps.fonttype": 42,
    })

    fig = plt.figure(figsize=(7.0, 4.6))
    gs = GridSpec(2, 3, height_ratios=[1.35, 1], width_ratios=[1, 1, 0.05], hspace=0.55, wspace=0.12)
    vmax = max(float(np.nanmax(p["m"])) for p in panels)
    norm = LogNorm(vmin=10, vmax=max(vmax, 100))
    for k, p in enumerate(panels):
        ax = fig.add_subplot(gs[0, k])
        n = p["m"].shape[0]
        im = ax.imshow(np.clip(p["m"], 10, None), aspect="auto", cmap="viridis", norm=norm,
                       extent=(0, 24, n + 0.5, 0.5), interpolation="nearest")
        j = 0
        while j < n:                                   # one box per multi-day absence
            if p["absent"][j]:
                e = j
                while e + 1 < n and p["absent"][e + 1]:
                    e += 1
                ax.add_patch(plt.Rectangle((0.05, j + 0.5), 23.9, e - j + 1, fill=False, ec="#ff3b30", lw=1.5))
                j = e + 1
            else:
                j += 1
        ax.plot(p["onset"], np.arange(1, n + 1), "w.", ms=3, mec="k", mew=0.3)
        ax.set_xticks([0, 6, 12, 18, 24])
        ax.set_xlabel("local time (h)", fontsize=8)
        # Keep only the left and bottom axes; remove the enclosing top/right box.
        ax.spines["top"].set_visible(False)
        ax.spines["right"].set_visible(False)
        if k == 0:
            ax.set_ylabel("day of month", fontsize=8)
        else:
            ax.set_yticklabels([])
        ax.set_title(f"{'AB'[k]}: Home {'AB'[k]}, dToU bill {p['bill']}\n{p['note']}", fontsize=8)
    cb = fig.colorbar(im, cax=fig.add_subplot(gs[0, 2]))
    cb.set_label("Wh per half-hour", fontsize=8)
    ax = fig.add_subplot(gs[1, :])
    ax.plot(DATES, 100 * daily_rate, lw=0.8, color="k")
    top = 100 * float(np.nanmax(daily_rate)) if np.nanmax(daily_rate) > 0 else 1.0
    for name, (a, b) in EVENTS.items():
        # Mark the middle of each holiday period with a vertical dashed line.
        holiday_midpoint = a + (b - a) / 2
        ax.axvline(
            holiday_midpoint,
            color="0.55",
            linestyle="--",
            linewidth=0.8,
            zorder=0
        )

        # Place the label over the line with a white background.
        ax.annotate(
            name,
            (holiday_midpoint, top * 1.1),
            ha="center",
            va="bottom",
            fontsize=6,
            color="0.4",  # Gray text
            bbox=dict(
                facecolor="white",
                edgecolor="none",
                pad=1
            ),
            zorder=5
        )
    ax.set_ylim(0, top * 1.2)
    ax.set_ylabel("% of households in a\nmulti-day absence", fontsize=8)
    ax.set_title(f"C: Share of {n_hh:,} households in a multi-day absence, each day of 2013", fontsize=8)
    ax.margins(x=0)
    ax.xaxis.set_major_locator(mdates.MonthLocator())
    ax.xaxis.set_major_formatter(mdates.DateFormatter("%b"))
    # Remove the top/right frame while retaining the conventional x/y axes.
    ax.spines["top"].set_visible(False)
    ax.spines["right"].set_visible(False)
    for a in fig.axes:
        a.tick_params(labelsize=7)
    fig.savefig(path + ".pdf", bbox_inches="tight")
    fig.savefig(path + ".png", dpi=200, bbox_inches="tight")


# ---------------------------------------------------------------- main
def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("cache")
    ap.add_argument("--tariff", help="tariffs.xlsx: match panels A/B on the dToU bill")
    ap.add_argument("--lcl-extract", default=".", help="directory containing lcl_extract.py")
    ap.add_argument("--month", default="2013-08", help="month for panels A/B")
    ap.add_argument("--delta", type=float, default=P["delta"])
    ap.add_argument("--out", default="results")
    a = ap.parse_args()
    P["delta"] = a.delta
    os.makedirs(a.out, exist_ok=True)

    z = np.load(a.cache)
    wh_all, ids_all = z["wh"], z["ids"]
    sel = (wh_all != MISSING).mean(axis=1) >= P["min_coverage"]
    wh, ids = wh_all[sel], ids_all[sel]
    cube = to_local_cube(wh)
    base = base_load(cube)

    lines = [f"households in cache: {len(ids_all)}; analysed (>= {P['min_coverage']:.0%} of 2013 present): {len(ids)}",
             f"parameters: {P}"]
    for delta in sorted(set(SENSITIVITY_DELTAS) | {P["delta"]}):
        _, absent, known, runs, ok = detect(cube, base, delta)
        has = (runs.sum(1) > 0) & ok
        days = runs[ok].sum(1)
        line = (f"delta={delta:g} Wh: {ok.sum()} homes usable ({(~ok).sum()} excluded: absent-like on most days); "
                f"{has.sum()} ({100 * has.sum() / max(ok.sum(), 1):.0f}%) with >= 1 multi-day absence; "
                f"days in multi-day absences per home: median {np.median(days):.0f}, 75th pct {np.percentile(days, 75):.0f}")
        for name, ev, ct, n_ct in holiday_check(runs, known, ok):
            ratio = "x%.1f" % (ev / ct) if ct > 0 else "ratio n/a"
            line += (f"\n    {name:9s}: {100 * ev:.1f}% of home-days on holiday vs {100 * ct:.1f}% "
                     f"on {n_ct} control days ({ratio})")
        lines.append(line)

    active, absent, known, runs, ok = detect(cube, base, P["delta"])
    onset = onsets(active, absent, known)
    weekend = np.array([d.weekday() >= 5 for d in DATES])
    wk = np.nanmedian(np.where(~weekend[None, :], onset, np.nan), axis=1)
    we = np.nanmedian(np.where(weekend[None, :], onset, np.nan), axis=1)

    with open(os.path.join(a.out, "households.csv"), "w") as f:
        f.write("id,overnight_min_wh,usable,known_days,absent_like_days,multiday_absence_days,"
                "weekday_onset_h,weekend_onset_h\n")
        for h in range(len(ids)):
            f.write(f"{ids[h]},{base[h]:.0f},{int(ok[h])},{int(known[h].sum())},{int(absent[h].sum())},"
                    f"{int(runs[h].sum())},{wk[h]:.2f},{we[h]:.2f}\n")

    # ---- panels A/B: same bill, different lives
    y, m = map(int, a.month.split("-"))
    d0 = (date(y, m, 1) - DATES[0]).days
    d1 = (date(y + (m == 12), m % 12 + 1, 1) - DATES[0]).days     # exclusive
    mon, n_mon = slice(d0, d1), d1 - d0
    L = np.array([longest_run(runs[h, mon]) for h in range(len(ids))])
    present_days = (known[:, mon] & ~absent[:, mon]).sum(1)
    away = ok & (L >= 3) & (present_days >= 3)            # an absence AND visible activity
    calm = ok & (absent[:, mon].sum(1) == 0) & (known[:, mon].sum(1) >= n_mon - 1)
    if a.tariff:
        bills, mcov = month_bills(wh, a.month, a.tariff, a.lcl_extract)
        good, unit = mcov >= P["min_coverage"], "p"
    else:
        bills = np.round(np.nansum(cube[:, mon], axis=(1, 2))).astype(np.int64)
        good, unit = np.ones(len(ids), bool), "Wh"
        lines.append("no --tariff: panels A/B matched on monthly energy (Wh), not the dToU bill")
    best = None
    for i in np.where(away & good)[0]:
        for j in np.where(calm & good)[0]:
            score = (abs(int(bills[i]) - int(bills[j])), -int(L[i]))
            if best is None or score < best[0]:
                best = (score, i, j)
    daily = (runs[ok] & known[ok]).sum(0) / np.maximum(known[ok].sum(0), 1)
    if best is None:
        lines.append(f"no pair for {a.month}: need a home with a >= 3-day absence and >= 3 active days, "
                     f"and one with no absent-like day")
    else:
        _, i, j = best
        lines.append(f"panels A/B ({a.month}): {ids[i]} (longest absence {L[i]} days, {present_days[i]} active days) "
                     f"vs {ids[j]} (no absent-like day); bills {bills[i]} {unit} vs {bills[j]} {unit}")
        fmt_bill = (lambda b: f"\u00a3{b / 100:.2f}") if a.tariff else (lambda b: f"{b} Wh")
        panels = [dict(m=cube[i, mon], id=str(ids[i]), bill=fmt_bill(int(bills[i])),
                       note=f"{int(runs[i, mon].sum())} days in multi-day absences",
                       absent=runs[i, mon], onset=onset[i, mon]),
                  dict(m=cube[j, mon], id=str(ids[j]), bill=fmt_bill(int(bills[j])), note="no absent-like days",
                       absent=runs[j, mon], onset=onset[j, mon])]
        plot(os.path.join(a.out, "harm_figure"), panels, daily, int(ok.sum()), P["delta"])
        lines.append(f"figure: {os.path.join(a.out, 'harm_figure.pdf')}")
    lines.append(f"secondary: median weekday morning onset {np.nanmedian(wk[ok]):.2f} h, "
                 f"weekend {np.nanmedian(we[ok]):.2f} h")
    lines.append(f"what the provider needs: one bill per month; what the trace holds: "
                 f"{n_mon * 48} half-hourly readings ({a.month})")
    txt = "\n".join(lines)
    print(txt)
    with open(os.path.join(a.out, "summary.txt"), "w") as f:
        f.write(txt + "\n")


if __name__ == "__main__":
    main()
