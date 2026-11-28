#!/usr/bin/env python3
"""SYNTHETIC test data in the LCL file format (NOT real data): two households,
June-August 2013, with a few missing readings, plus a band-labelled tariff.
Only for testing the model when the real lcl_dtou_2013.csv is not at hand."""
import random, sys
from datetime import datetime, timedelta
out = sys.argv[1] if len(sys.argv) > 1 else "."
random.seed(2013)
t0, t1 = datetime(2013, 6, 1), datetime(2013, 9, 2)
with open(f"{out}/synthetic_readings.csv", "w") as f:
    f.write("LCLid,stdorToU,DateTime,KWH/hh (per half hour) \n")
    for hh, scale in (("SYN000001", 0.15), ("SYN000002", 0.6)):
        t = t0 + timedelta(minutes=30)          # end-of-interval stamps
        while t <= t1:
            if random.random() > 0.01:          # ~1% missing
                h = t.hour + t.minute / 60
                kwh = scale * (0.4 + (1.5 if 17 <= h <= 22 else 0) + random.random())
                f.write(f"{hh},ToU,{t:%Y-%m-%d %H:%M:%S}.0000000,{kwh:.3f}\n")
            t += timedelta(minutes=30)
with open(f"{out}/synthetic_tariff.csv", "w") as f:
    f.write("TariffDateTime,Tariff\n")
    t = t0 - timedelta(days=1)
    while t <= t1:
        r = random.random()
        f.write(f"{t:%Y-%m-%d %H:%M:%S},{'High' if r < 0.05 else 'Low' if r < 0.2 else 'Normal'}\n")
        t += timedelta(minutes=30)
