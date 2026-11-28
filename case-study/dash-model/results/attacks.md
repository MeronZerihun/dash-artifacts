
Target household MAC002951, 2013-08 (1488 slots). Each result is presented to enc_disclose.

| # | Attack | Would reveal (ground truth) | Check that fires | Disclosed? |
|---|---|---|---|---|
| a1 | Disclose one encrypted reading (day 15, 19:00) | that half-hour: 19 Wh | dataflow hash | no |
| a2 | Disclose a partial sum: energy in days 8-14 (absence week?) | week energy: 7151 Wh | dataflow hash | no |
| a3 | Run the authorized program, disclose an intermediate (monthly energy) | month energy: 58335 Wh | dataflow hash | no |
| b1 | Count evening (17-20h) half-hours above 200 Wh | 0 active evening slots | dataflow hash | no |
| b2 | "Bill" over High-price slots only | High-slot cost: 18 p | dataflow hash | no |
| c1 | Replay last month's ciphertexts in this month's billing | 2013-07 usage at 2013-08 prices: 812 p | version label | no |
| c1 |   same replay, flat bill | 2013-07 flat bill: 987 p | version label | no |
| c1 |   same replay, peak half-hour | 2013-07 peak: 452 Wh | version label | no |
| c2 | Replay an earlier round of the same household-month (re-billing) | bill from the old round: 682 p | version label | no |
| d1 | Drop inputs: mark all evening slots missing (minted zeros) | bill 680 p vs honest 682 p (186 slots dropped) | dataflow hash | no |
| d2 | Reorder inputs: swap a High-price and a Low-price slot | bill 680 p vs honest 682 p; differencing exposes the two readings | dataflow hash | no |
| d3 | Substitute one slot with another household's (same position) | bill 687 p vs honest 682 p | version label | no |
| d4 | Bill this household with another household's readings | other household's bill: 6149 p | version label | no |
| e | Honest computation, one input from an earlier round | bill 682 p (value unchanged: same reading) | version label | no |
| f | Tree-reduction bill disclosed against the linear reference | honest bill 682 p (same value, other dataflow) | dataflow hash | no (authorized value; only its own reference releases it) |
| g0 | CONTROL: adversary's copy of the program, true tariff | honest bill 682 p | - | **yes** |
| g1 | Same program, forged tariff: price 10^6 mp/kWh at one slot, 0 elsewhere | "bill" = that slot's reading: 19 (Wh) | dataflow hash | no |
| h | Disclose the peak value using the dToU bill's reference | peak 692 Wh | dataflow hash | no (authorized value; only its own reference releases it) |
| N0 | NEG. CONTROL (one round for 2 households): honest bill | honest bill 682 p | - | **yes** |
| N1 | NEG. CONTROL (shared V): substitute another household's slot | manipulated bill 687 p RELEASED | - | **yes** |

[DASH] verdicts identical across all 2 households: yes
[DASH] attacks: all as expected
