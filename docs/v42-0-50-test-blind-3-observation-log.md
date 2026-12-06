# P3 test blind #3 — v42.0-50 observation log

> [!IMPORTANT]
> **CORRECTION — user's explicit confirmation:** test blind **#3** has
> been running **v42.0-52 during the five-day endurance test
> started approximately 2026-12-01**. Assistant repeatedly
> misidentified those Dec 1–6 measurements as v42.0-50.
> **The canonical corrected log is**
> [v42.0-52 test blind #3 log](https://github.com/asustek1978/zigbee-blind-nrf52840/blob/experiment/v42-0-52-event-rx-poll-6s/docs/v42-0-52-test-blind-3-timed-endurance-log.md).
> All Dec 1–6 descriptions below that say **v42.0-50** are
> **superseded and should not be used** to interpret the experiment.
> The later 51-field UI and four values (1 / 0 / 1170ms /
> 1007525ms) are **expected for v42.0-52**, not a firmware identity
> anomaly. Older pre-Dec1 raw observations remain as historical data.
> Do not flash or reconfigure either blind in response to this
> record-keeping correction.


This is **test blind #3**, not kitchen right blind #1. Separate voltage
calibration, motor battery gauge, counters, uptime and charging history.
Firmware experiment: `v42.0-50`, nRF52840 HW-954.

**Battery nominal capacity confirmed by user:** **1800 mAh** for blind **#3**. This is a label/rated capacity, not a measured delivered capacity. For a 14-day complete cycle the mean total battery current would need to be about 1800/(14*24) = **5.36 mA** (if usable capacity equals rated capacity); for 10–20 days, 7.5–3.75 mA. Voltage and MCU DP13% telemetry cannot establish real average current; the earlier 10–20 day forecast is a tentative heuristic, not validated by voltage curve. Blind #1 has a separate **2000 mAh** rated pack.


## Confirmed start of timed autonomy test (user clarification, 2026-12-02)

**Test blind #3 was fully charged, flashed with new v42.0-50 firmware,
and then deliberately put into a time-based autonomy test.** This is
confirmed by the user. Prior notes expressing doubt about whether a
battery test had been started have been superseded. The user corrected
an earlier assistant statement questioning the 24-hour test.

- **T0 reference:** approximately **2026-12-01 21:45 UTC+03:00**, the
  first post-charge post-flash baseline snapshot, not an independently
  recorded charger-disconnect timestamp to the minute.
- **Baseline:** battery terminals DMM 4157 mV; HW-954 input DMM 4071 mV;
  SAADC raw 3965 mV; calibrated #3 input estimate 4070 mV; DP13 100%;
  `saadc_samples=1`, `saadc_last_ms=30006`, `session_total=0`.
- **~24h result:** sample uptime increased from 1,230,011 ms (Dec 1
  later snapshot) to 87,630,432 ms (Dec 2 snapshot) = 24h + 0.421s;
  corrected input estimate declined **4075 -> 4003 mV (-72 mV)**,
  DP13 remained 100%, 12 motor commands were transmitted and all
  12 had position reports, and no new watchdog/UART errors arose.
- The full interval from first baseline sample to Dec 2 sample is
  **87,600,426 ms (24h 20m 0.426s)** of device uptime. Reflashing
  created a new counter epoch; prior counter history is excluded.
- Test is on a freshly charged accumulator, under normal operation.
  The exact charging-cable disconnect minute wasn't separately recorded,
  but the user's confirmation establishes this as an intentional
  autonomous-runtime test, not an undefined post-charge observation.
- Do not use the 100% MCU gauge alone to estimate remaining runtime;
  actual battery endpoint will need later voltage, MCU behavior and
  safe cutoff observations.


## New post-charge diagnostic — 2026-12-01 ~21:45 UTC+03:00 (blind #3 assumed from context)

User measured **battery terminals = 4.157 V** and **HW-954/nRF power input = 4.071 V** by multimeter. This is a new post-boot diagnostic snapshot; `saadc_samples=1`, `saadc_last_ms=30006`, and all firmware command/UART/session counters are zero, so **do not compare those counters cumulatively with the prior uptime epoch**. **Later user clarification:** the device had just been fully charged and reflashed with v42.0-50 to start the timed test.

| Metric | Previously measured ~3.6 V | Newly measured ~4.1 V |
|---|---:|---:|
| Battery terminals (DMM) | 3687 mV | **4157 mV** |
| HW-954 input (DMM) | 3598 mV | **4071 mV** |
| Battery-to-board-input measured drop | 89 mV | **86 mV** |
| nRF raw SAADC VDDH | 3500 mV | **3965 mV** |
| nRF v42.0-50 calibrated VDDH | 3593 mV | **4070 mV** |
| Raw SAADC minus board-input DMM | -98 mV | **-106 mV** |
| Corrected SAADC minus board-input DMM | -5 mV | **-1 mV** |

Additional current fields: `Battery=100%` (MCU field, possibly cached since no valid MCU frames), `Position=0%` (also not yet refreshed by MCU); `saadc_vdd_mv=3370`, `saadc_valid_mask=3`, `saadc_last_error=0`, `ppi_enabled=1`, `ppi_starts=0`, `tuya_frames_ok=0`, `hw_direct_enters=0`, `hw_direct_exits=0`, `session_total=0`, `watchdog=0`, `cmd_tx_ok=0`, LQI=116.

**Interpretation:** #3 coefficient `3598/3505` is supported at two points
near 3.6 and 4.1 V board-input voltage, with 1–5 mV observed error.
Measurement coincidence is not proof of absolute precision to 1 mV
or full-range accuracy. The battery terminal voltage and board input
must not be conflated. The ~86–89 mV wiring/interface drop seen in
these two snapshots should not be assumed fixed under motor load.

**Observation status:** New post-charge **counter epoch** after reboot.
Previous cumulative UART hardware errors=4, watchdog exits=2, Tuya
rejected=1 and command timeout-no-target=1 still belong to previous
epoch; currently zero because rebooted, not because faults were fixed.
No valid motor UART frames or motor commands recorded since this
reboot; do not conclude motor functional test has passed from this
snapshot alone. Test #1 endurance remains separate and unchanged.

## Post-reboot follow-up #2 — 2026-12-01, around 20 minutes from first sample

This snapshot is for **test blind #3**, following the preceding
~4.1 V post-charge snapshot within the **same new reboot epoch**.

| Metric | First post-boot read | New read | Delta |
|---|---:|---:|---:|
| MCU DP13 Battery | 100% | 100% | unchanged |
| Cover position | 0% | 72% | +72 pp (physical movement not established) |
| Raw SAADC VDDH | 3965 mV | **3970 mV** | +5 mV |
| v42.0-50 calibrated HW-954 input | 4070 mV | **4075 mV** | +5 mV |
| nRF VDD | 3370 mV | 3375 mV | +5 mV |
| SAADC samples | 1 | 3 | +2 |
| SAADC last uptime | 30,006 ms | **1,230,011 ms** | +1,200,005 ms |
| SAADC valid mask / error | 3 / 0 | 3 / 0 | valid |
| Tuya frames OK / rejected | 0 / 0 | **137 / 0** | +137 / 0 |
| RX framing / ring overflow | 0 / 0 | 0 / 0 | no new faults |
| UART handoff / HW errors | 0 / 0 | 0 / 0 | no new faults |
| PPI starts / fallbacks / late IRQs | 0 / 0 / 0 | 82 / 0 / 0 | +82 / 0 / 0 |
| HW direct enters / exits / active | 0 / 0 / 0 | **2 / 2 / 0** | +2 / +2 / 0 |
| HW direct max timeouts | 0 | 0 | unchanged |
| Session last ID | 0 | **2** | +2 |
| Session last bytes / valid frames | 0 / 0 | **435 / 0** | +435 / 0 |
| Session last reason | 0 | **0** | unexpectedly NONE |
| Session total | 0 | **0** | unexpectedly 0 |
| STOP / goal-silence / watchdog exits | 0 / 0 / 0 | 0 / 0 / 0 | unchanged |
| Commands queued / TX OK / failed | 0 / 0 / 0 | 0 / 0 / 0 | no firmware TX |
| LQI | 116 | 112 | -4 |

**Diagnostic coherence warning:** reported `hw_direct_exits=2` and
`session_last_id=2` coexist with `session_total=0` and
`session_last_reason=0`. Reading v42.0-50 sources `src/p3_session_diag.c`,
`src/p3_soft_uart.c` and `src/main.c` shows session end is staged
as pending and then published; `p3_session_diag_get` exposes the
published snapshot and total in a common acquisition. In a single
coherent acquisition, `last_id=2` with `total=0` is unexpected.
Potential Zigbee2MQTT/ZCL cache or different read/update batches need
checking. The source of discrepancy is **not established**; do not
assume an actual UART fault or modify firmware based on this alone.
Repeated `Refresh bench diagnostics` and continued trend should
confirm or disprove persistence.

The current post-charge DMM reference was **4071 mV** at HW-954
input from an earlier moment, not a simultaneous reference for
the current corrected **4075 mV**. Therefore do not quote +4 mV
as a verified calibration error.

No device commands or firmware changes performed; #1 endurance test
continues separately.

## 2026-12-02 — 24-hour follow-up (test blind #3; same reboot epoch)

User supplied an updated Zigbee2MQTT diagnostics snapshot. Identified as blind #3 by
conversation context; no device hardware identifier was supplied in the paste.
The `saadc_last_ms` difference from the previous snapshot is **86,400,421 ms**
(**24 h + 0.421 s** of device uptime). This confirms no observed reset between
these ADC samples. **User subsequently confirmed that the device had been fully charged and reflashed to start an autonomy test; see the confirmed T0 note above.**

| Metric | Previous post-reboot snapshot | New snapshot | Delta |
|---|---:|---:|---:|
| MCU DP13 Battery | 100% | 100% | unchanged |
| Raw SAADC VDDH | 3970 mV | **3900 mV** | **-70 mV** |
| v42.0-50 calibrated HW-954 input (blind #3) | 4075 mV | **4003 mV** | **-72 mV** |
| nRF VDD | 3375 mV | 3374 mV | -1 mV |
| SAADC samples | 3 | 147 | +144 |
| SAADC last uptime | 1,230,011 ms | **87,630,432 ms** | +86,400,421 ms |
| SAADC valid mask / error | 3 / 0 | 3 / 0 | good |
| Tuya frames OK / rejected | 137 / 0 | **966 / 0** | +829 / 0 |
| RX framing errors / overflows | 0 / 0 | 0 / 0 | unchanged |
| UART handoff / HW errors | 0 / 0 | 0 / 0 | unchanged |
| PPI starts / fallbacks / late IRQs | 82 / 0 / 0 | **288 / 0 / 0** | +206 / 0 / 0 |
| HW direct enters / exits / active | 2 / 2 / 0 | **12 / 12 / 0** | +10 / +10 / 0 |
| Session last ID | 2 | 12 | +10 |
| Session last reason | 0 (inconsistent earlier) | **5, Goal + Silence** | corrected/coherent |
| Session total | 0 (inconsistent earlier) | **12** | now coherent |
| STOP / goal-silence / watchdog exits | 0 / 0 / 0 | **6 / 6 / 0** | 12 sessions explained |
| Cmd queued / TX OK / failed | 0 / 0 / 0 | **12 / 12 / 0** | +12 / +12 / 0 |
| Position reported | 0 | **12** | +12 |
| Command timeouts no report / no target | 0 / 0 | 0 / 0 | unchanged |
| LQI | 112 | 120 | +8 |

The last session ID 12 had 104 parser-valid frames, 1497 observed DMA bytes,
`last_target=100`, `last_dp3=100`, `last_goal=1`,
`last_stop=0`, `last_silence_ms=3006`, and `last_reason=5`.

**Assessment:** Current post-reboot epoch is clean so far. 12 successful
UART TX and 12 reported position matches; no rejected Tuya frames, UART
hardware errors, RX watchdogs, PPI fallbacks or motor-command timeouts.
`hw_direct_active=0` confirms low-power hybrid idle at snapshot time.
The earlier inconsistent session ledger snapshot did not persist at this read:
`session_total=12 = stop_guard(6) + goal_silence(6)`.
Potential intermittent multi-batch/cache issue not conclusively diagnosed.

The calibrated input-rail estimate declined 72 mV over 24h; the MCU
battery gauge still reads 100%. Battery state-of-charge, drain current
and remaining run time **cannot** be inferred from this alone.
The earlier DMM measurement at HW-954 was 4071 mV at another time;
there is no simultaneous fresh multimeter measurement to validate 4003 mV.
Previous faults (4 HW UART errors, 2 watchdogs, etc.) occurred in a
**different, pre-reboot counter epoch**; their absence here does not
retroactively erase those observations.

No new device command, reflash or calibration modification was performed.
Kitchen right blind #1 endurance test remains a separate record.

## 2026-12-03 — ~49-hour endurance checkpoint (#3)

New user-pasted Zigbee2MQTT diagnostic snapshot; attribution to **test blind
#3** established by continuous monotonic uptime, counters and voltage from
the Dec 2 #3 data. No new firmware flash or reset indicated by data.
Device-uptime since the first ~30s post-flash baseline sample:
`177630862-30006=177600856 ms` = **49h 20m 0.856s**.
Since previous Dec 2 sample: `177630862-87630432=90000430 ms`
= **25h 0.430s**. These are sample-to-sample time intervals,
not separately logged exact charger-disconnect timestamps.

| Metric | Baseline Dec 1 | Dec 2 | Dec 3 | Change since Dec 2 |
|---|---:|---:|---:|---:|
| Motor DP13 battery | 100% | 100% | **100%** | unchanged |
| User-facing position | 0% | not supplied | **0%** | — |
| Raw SAADC VDDH | 3965 mV | 3900 mV | **3870 mV** | **-30 mV** |
| Corrected #3 HW-954 input | 4070 mV | 4003 mV | **3973 mV** | **-30 mV** |
| nRF VDD | 3370 mV | 3374 mV | 3375 mV | +1 mV |
| SAADC samples | 1 | 147 | **297** | +150 |
| SAADC last uptime | 30,006 ms | 87,630,432 ms | **177,630,862 ms** | +90,000,430 ms |
| SAADC valid mask / last error | 3 / 0 | 3 / 0 | 3 / 0 | valid |
| Tuya frames OK / rejected | 0 / 0 | 966 / 0 | **1889 / 1** | +923 / +1 |
| RX software framing errors / ring overflow | 0 / 0 | 0 / 0 | 0 / 0 | unchanged |
| RX bad STOP within 30s after exit | 0 | 0 | 0 | unchanged |
| UART handoff errors / HW errors | 0 / 0 | 0 / 0 | 0 / 0 | unchanged |
| PPI starts / fallbacks / late IRQs | 0 / 0 / 0 | 288 / 0 / 0 | **544 / 1 / 0** | +256 / +1 / 0 |
| HW direct enters / exits / active | 0 / 0 / 0 | 12 / 12 / 0 | **23 / 23 / 0** | +11 / +11 / 0 |
| Session total | 0 | 12 | **23** | +11 |
| STOP guard / goal-silence / watchdog exits | 0 / 0 / 0 | 6 / 6 / 0 | **11 / 12 / 0** | +5 / +6 / 0 |
| Commands queued / TX OK / failed | 0 / 0 / 0 | 12 / 12 / 0 | **24 / 24 / 0** | +12 / +12 / 0 |
| Position reported | 0 | 12 | **23** | +11 |
| Command timeout no report / no target | 0 / 0 | 0 / 0 | 0 / 0 | unchanged |
| Linkquality | 116 | 120 | 120 | unchanged |

Last published session #23: `last_reason=5` (Goal + Silence),
`last_stop=0`, `last_goal=1`, target=100%, motor DP3=100%,
`last_silence_ms=3006`, 104 parser-valid frames, 1497 observed
DMA bytes. **UI cover position=0% while session target/DP3=100%**:
may be a deliberate inversion of motor/cover coordinates or snapshots
from different events; don't assert physical mismatch without device
confirmation.

**Interpretation:** #3 corrected HW-954 input estimate fell **97 mV**
from its initial 4070 mV baseline after ~49h20m, and only 30 mV in
the latest 25h (previous day -72 mV). This trend is not a reliable
linear capacity or runtime predictor. The MCU battery gauge still
reports 100%; may be coarse/lagged.
The current epoch reports 0 RX hardware errors, 0 watchdog exits,
0 software framing errors and no TX failures/timeouts; one rejected
Tuya frame and one PPI fallback appeared during last interval.
All 23 RX sessions accounted for as STOP(11)+GoalSilence(12), idle
HW RX active=0. 24 successful motor UART transmissions and 23
passive matching-position confirmations, with no report timeouts;
do not infer the remaining TX was physically unsuccessful or that
all 24 commands were confirmed.

**No new DMM reading** at current voltage, firmware remains
v42.0-50, and no new motor commands/flash/calibration changes were
performed to prepare this log. Test #1 is independent.

## 2026-12-05 — 89-hour endurance checkpoint (#3)

New user-pasted Zigbee2MQTT diagnostics, consistent with blind **#3** by
monotonic firmware counters and SAADC uptime. This is the same post-flash
epoch started after full charging on Dec 1. Timestamp near
2026-12-05 14:40 UTC+03:00 (from conversation context).

- Baseline SAADC uptime: **30,006 ms**; current
  **319,831,549 ms**. Difference **319,801,543 ms = 88 h 50 min 1.543 s**
  since baseline sample, about **3 days 16 h 50 min**.
- Previous Dec 3 sample uptime **177,630,862 ms** to now is
  **142,200,687 ms = 39 h 30 min 0.687 s**.
- Battery-only testing after fully charging and reflashing confirmed
  by user previously. Exact cable-disconnect minute remains approximate.

| Parameter | Start after full charge | Previous Dec 3 | New Dec 5 | Change since Dec 3 |
|---|---:|---:|---:|---:|
| Motor MCU DP13 Battery | 100% | 100% | **100%** | unchanged |
| User-facing cover position | 0% | 0% | **100%** | movement/coordinate may be inverted |
| Raw SAADC VDDH | 3965 mV | 3870 mV | **3855 mV** | **-15 mV** |
| Corrected #3 input estimate | 4070 mV | 3973 mV | **3957 mV** | **-16 mV** |
| nRF VDD | 3370 mV | 3375 mV | **3372 mV** | -3 mV |
| SAADC samples | 1 | 297 | **534** | +237 |
| SAADC last uptime | 30,006 ms | 177,630,862 ms | **319,831,549 ms** | +142,200,687 ms |
| SAADC valid mask / error | 3 / 0 | 3 / 0 | **3 / 0** | valid |
| Tuya frames OK / rejected | 0 / 0 | 1889 / 1 | **3186 / 1** | +1297 / 0 |
| RX software framing errors / ring overflows | 0 / 0 | 0 / 0 | **0 / 0** | no errors |
| RX bad STOP within 30s after exit | 0 | 0 | **0** | no errors |
| UART handoff / HW errors | 0 / 0 | 0 / 0 | **0 / 0** | no errors |
| PPI starts / fallbacks / late IRQs | 0 / 0 / 0 | 544 / 1 / 0 | **850 / 1 / 0** | +306 / 0 / 0 |
| HW direct enters / exits / active | 0 / 0 / 0 | 23 / 23 / 0 | **38 / 38 / 0** | +15 / +15 / 0 |
| Session total | 0 | 23 | **38** | +15 |
| STOP / goal-silence / watchdog exits | 0 / 0 / 0 | 11 / 12 / 0 | **17 / 21 / 0** | +6 / +9 / 0 |
| TX queued / OK / failed | 0 / 0 / 0 | 24 / 24 / 0 | **39 / 39 / 0** | +15 / +15 / 0 |
| Matching position reports | 0 | 23 | **38** | +15 |
| Command timeouts no report / no target | 0 / 0 | 0 / 0 | **0 / 0** | no timeouts |
| Linkquality | 116 | 120 | **123** | +3 |

Latest published session #38: `last_reason=5` (Goal + Silence),
`last_stop=0`, `last_goal=1`, target=0%, reported DP3=0%,
`last_silence_ms=3008`; 73 valid MCU frames, 1032 EasyDMA bytes.
The cover UI shows 100% while last motor session has target DP3 0%.
This can be expected inversion between motor and Z2M cover conventions;
do not infer physical positioning fault from those raw numbers alone.

**Interpretation:** #3's calibrated input-rail estimate declined
from 4070 mV at post-charge T0 to **3957 mV** (~113 mV total)
over ~88h50m, only **16 mV** during latest 39h30m interval.
Post-charge relaxation and nonlinear voltage-to-state-of-charge
mapping mean this does **not** establish current draw, capacity or
remaining days. MCU DP13 still reports 100%; coarse or slow percent
report cannot be treated as trustworthy continuous fuel gauge.
All 38 direct RX sessions closed (17 STOP, 21 GoalSilence),
no watchdog or UART HW/framing errors this epoch, and no new PPI
fallbacks or rejected Tuya frames in latest interval.
15 additional UART commands transmitted and 15 additional
matching-position confirmations. No TX failures or passive timeout.
Actual motor motion was previously confirmed by user for #3,
but this snapshot alone is passive position telemetry.

Contrast: kitchen #1 is a different battery/board and started
its test at a lower board-input voltage; **do not** equate #3's
100% gauge with physical capacity or draw conclusions about
#1 from the different calibration.

No new simultaneous multimeter measurement; no firmware flash,
configuration change or motor command performed by this log entry.

## 2026-12-06 — ~122-hour endurance checkpoint (#3)

New user-pasted Zigbee2MQTT diagnostics for **test blind #3**
(**1800 mAh nominal battery**) on **v42.0-50**.
This is the continuous **post-full-charge/reflash** test that began
Dec 1; distinct from blind #1 now testing v42.0-52.
Approximate wall-clock snapshot **2026-12-06 23:28 UTC+03:00**.

Device-uptime since the first ~30s baseline ADC sample:
`438032125-30006=438002119 ms` =
**121h 40m 2.119s (5d 1h 40m)**.
Elapsed since Dec 5 prior sample:
`438032125-319831549=118200576 ms` =
**32h 50m 0.576s**. These are sample-to-sample device-uptime
differences rather than the independently recorded exact minute of
charger disconnection. Counters are monotonic: no evidence of
a firmware restart during this period.

| Metric | Baseline Dec 1 | Dec 5 | Now Dec 6 | Delta since Dec 5 |
|---|---:|---:|---:|---:|
| MCU DP13 Battery | 100% | 100% | **100%** | unchanged |
| User-facing cover position | 0% | 100% | **0%** | -100pp (expected operations; target raw inversion may apply) |
| Raw SAADC VDDH | 3965 mV | 3855 mV | **3845 mV** | **-10 mV** |
| Corrected #3 HW-954 input estimate | 4070 mV | 3957 mV | **3947 mV** | **-10 mV** |
| nRF VDD | 3370 mV | 3372 mV | **3375 mV** | +3 mV |
| SAADC samples | 1 | 534 | **731** | +197 |
| SAADC last uptime | 30,006 ms | 319,831,549 ms | **438,032,125 ms** | +118,200,576 ms |
| SAADC valid mask / error | 3 / 0 | 3 / 0 | **3 / 0** | valid |
| Tuya frames OK / rejected | 0 / 0 | 3186 / 1 | **4478 / 2** | **+1292 / +1** |
| RX software framing errors / ring overflows | 0 / 0 | 0 / 0 | **0 / 0** | unchanged |
| RX bad STOP within 30s after exit | 0 | 0 | **0** | unchanged |
| UART handoff / HW errors | 0 / 0 | 0 / 0 | **0 / 0** | unchanged |
| PPI starts / fallbacks / late IRQs | 0 / 0 / 0 | 850 / 1 / 0 | **1157 / 1 / 0** | **+307 / 0 / 0** |
| RX GPIO starts reported idle | 0 | 851 | **1158** | +307 |
| HW direct enters / exits / active | 0 / 0 / 0 | 38 / 38 / 0 | **53 / 53 / 0** | +15 / +15 / 0 |
| Session total | 0 | 38 | **53** | +15 |
| STOP / goal-silence / watchdog exits | 0 / 0 / 0 | 17 / 21 / 0 | **23 / 30 / 0** | +6 / +9 / 0 |
| Cmd queued / TX OK / failed | 0 / 0 / 0 | 39 / 39 / 0 | **54 / 54 / 0** | +15 / +15 / 0 |
| Cmd position reported / STOP reported | 0 / 0 | 38 / 0 | **53 / 0** | +15 / 0 |
| Cmd timeout no report / no target | 0 / 0 | 0 / 0 | **0 / 0** | unchanged |
| Linkquality | 116 | 123 | **120** | -3 |

Last published session #53: `last_reason=5` (Goal + Silence),
`last_stop=0`, `last_goal=1`, target=100%, raw DP3=100%,
`last_silence_ms=3006`, 104 parser-valid frames, 1497
EasyDMA-observed bytes. `hw_direct_active=0`. All 53
sessions accounted for: 23 STOP guard and 30 Goal + Silence,
no watchdog. User cover UI at 0% despite raw motor DP3 100%
may reflect position inversion; not by itself a failure.

**Assessment:** Corrected input-rail estimate declined
**4070→3947mV = -123mV** in ~5d1h40m, with only
**-10mV in the last ~32h50m**. The trend is substantially flatter
recently, but does **not** measure battery capacity, average current,
or remaining life because lithium cell voltage is nonlinear and
HW-954 input is not the battery terminal. **MCU DP13 still reads
100%**; may be coarse or lagging and cannot prove that the battery
is fully charged after five days. This report has only one additional
rejected Tuya frame, no new PPI fallbacks, RX framing/hardware errors,
watchdog exits, or command timeouts. Latest +15 transmitted motor
commands have +15 matching-position confirmations, but this is
passive motor-reported telemetry, not independent mechanical
verification.

**No new DMM voltage measurement, current measurement,
firmware change, recharge, or remote device command** reported
in this snapshot. Continue observing #3 independently
from kitchen right blind #1's v42.0-52 test.

## Voltage calibration context

- Initial multimeter **HW-954 input**: 3598 mV; nRF raw VDDH 3500 mV;
  firmware corrected 3593 mV. User previously measured **battery terminals**
  3687 mV under related conditions. Do not equate battery terminals with
  HW-954 input rail.
- Current firmware formula: corrected = round(raw × 3598 / 3505).
- This is a one-point empirical calibration. Variation with voltage,
  temperature or hardware is not independently verified. Do **not**
  substitute kitchen #1 correction of RAW +15 mV.

## First available v42.0-50 diagnostic snapshot

- `Battery` MCU DP13: 40%; RAW SAADC VDDH: 3500 mV;
  firmware calibrated: 3593 mV.
- `saadc_samples`: 1, `saadc_valid_mask`: 3, last ADC error: 0.
- `tuya_frames_ok`: 77, `tuya_frames_rejected`: 0,
  `rx_framing_errors`: 0, `ppi_fallbacks`: 0.
- This is a post-flash baseline and **not** necessarily start of a
  battery-only autonomy test.

## Next snapshot — 2026-11-29 (user-supplied; wall-clock minute unspecified)

| Metric | First snapshot | New snapshot | Difference |
|---|---:|---:|---:|
| Motor MCU DP13 Battery | 40% | 20% | -20 percentage points |
| RAW SAADC VDDH | 3500 mV | **3435 mV** | **-65 mV** |
| Firmware corrected estimate (for #3) | 3593 mV | **3526 mV** | -67 mV |
| nRF VDD | not recorded | 3376 mV | n/a |
| SAADC samples | 1 | **175** | +174 |
| SAADC last uptime | near 30 s at first snapshot | **104,430,537 ms** | ~29 hours from boot |
| SAADC valid mask / last error | 3 / 0 | 3 / 0 | good |
| Tuya frames OK / rejected | 77 / 0 | **1334 / 1** | +1257 / +1 |
| RX framing / ring overflow | 0 / 0 | 0 / 0 | unchanged |
| UART handoff / HW errors | not recorded | **0 / 4** | 4 cumulative HW errors |
| PPI enabled / starts / fallbacks / late IRQs | enabled / not recorded / 0 / not recorded | **1 / 390 / 0 / 0** | no PPI fallback |
| HW direct enters / exits / active | not recorded | **16 / 16 / 0** | RX returns idle |
| STOP-guard / goal-silence / watchdog exits | not recorded | **6 / 8 / 2** | 2 watchdogs cumulative |
| Session total | not recorded | 16 | all sessions exited |
| TX queued / OK / failed | not recorded | **15 / 15 / 0** | all sent |
| Position reported / STOP reported | not recorded | **14 / 0** | |
| Command timeout no report / no target | not recorded | **0 / 1** | one target not confirmed |
| Linkquality | not recorded | 80 | |

Latest RX session ID 16: `last_reason=5` (fresh target DP3 plus
3 s silence); `last_target=100`, `last_dp3=100`,
`last_goal=1`, `last_stop=0`, `last_silence_ms=3006`;
104 valid Tuya frames, 1497 observed bytes.

### Physical motion confirmation (user report)

- User confirms **all recent blind #3 movements physically reached the commanded positions**, without stops or undershoot.
- Consequently `cmd_timeout_no_target=1` is an **unconfirmed target in the firmware's passive 180-second reporting window**, not observed physical motion failure. Could be delayed/missing/mismatched DP3 reporting; not yet diagnosed.
- Keep tracking the counter and verify physical movement when it increases. Four UART hardware errors and two RX watchdog exits remain separate cumulative diagnostic observations, not proof of movement fault.

### Assessment / action

- Firmware still receiving motor frames and returning to low-power
  UART idle (`hw_direct_active=0`).
- **Do not call this entirely error-free**: 1 rejected Tuya frame,
  4 cumulative UART hardware errors, 2 cumulative 120-second watchdog
  exits and 1 timeout with response but not the requested target.
- Unknown when errors occurred, whether related to low MCU battery
  estimate or one motor movement; counters are cumulative since boot.
- Continue to inspect counter **deltas**, verify real motion to target,
  and consider a multimeter measurement at HW-954 input while idle,
  charger disconnected. Avoid unnecessary stress testing if motor
  underpowered. MCU battery % can lag and is not direct capacity.
- No firmware change or remote device action was performed to record
  this snapshot.

## Converter compatibility observation — 51-field UI with four N/A fields on #3

User supplied an immediately subsequent Zigbee2MQTT UI snapshot for
**test blind #3**, which has most recently been confirmed operating
**firmware v42.0-50**. All numerical historical UART/battery
readings were **identical** to the earlier 2026-12-06 ~122-hour
checkpoint: 4478 accepted / 2 rejected Tuya frames, 731 ADC samples,
438,032,125 ms last SAADC uptime, raw VDDH 3845 mV,
calibrated #3 board input 3947 mV, Battery display 100%,
53 sessions, 54 successful motor UART TX, 53 matched target
reports, 0 watchdog, 0 hardware UART errors, 0 framing errors.
The only fresh UI change was **51 diagnostic fields in 11 Zigbee
batches** instead of the usual v42.0-50 **47 fields in 10 batches**,
and these extra four values showed **N/A**:

- `ppi_armed` (`0xF19B`) = N/A
- `ppi_orphan_recoveries` (`0xF19C`) = N/A
- `timer_sample_ms` (`0xF19D`) = N/A
- `uarte_enabled_ms` (`0xF19E`) = N/A

Source verification: v42.0-50 `src/main.c` declares SWBuildID
`42.0-50` and **does not declare any of those four attributes**.
v42.0-52 source adds them. Their absence on #3 is thus
**expected for a truly v42.0-50 device**, NOT a runtime RX fault.

Current shared external converter on v42.0-52 branch should
conditionally expose 51 fields only when
`device.softwareBuildID` matches `42.0-51` or later,
and 47 for v42.0-50. Showing 51 fields on #3 is a
**UI/version-metadata mismatch** (possible stale cached device
info/exposes or converter context); exact root cause is not
confirmed. Read **#3's own** Basic `swBuildId`
`0x4000` and check its saved Firmware ID before altering
code or re-interviewing. No firmware update for #3 was
reported, and its unchanged long uptime/counters do not support
a reflash in the interval.

Do **not** add these four N/A values to power-diagnostics
interpretation, do not treat them as physical zero values,
and do not add another discharge data point for this
identical telemetry snapshot. No device action performed.

## Follow-up after 51-field converter refresh — #3 returns four non-N/A counters

**Important correction to prior observation:** After the user showed
51-field UI with four N/A entries on test blind **#3**, the **next
snapshot** from the *same device* had the following **numeric values**
for all four newly exposed fields. These are not missing anymore:

| Field (Basic cluster) | Previous UI | New UI |
|---|---:|---:|
| `ppi_armed` (0xF19B) | N/A | **1** |
| `ppi_orphan_recoveries` (0xF19C) | N/A | **0** |
| `timer_sample_ms` (0xF19D) | N/A | **1170 ms** |
| `uarte_enabled_ms` (0xF19E) | N/A | **1,007,525 ms** |

At latest ADC uptime **441,032,140 ms** (**122 h 30 m 32.140 s
from boot**, approximately **5d 2h30m**), since previous
438,032,125 ms: **+3,000,015 ms = +50m 0.015s**.
The ~30s initial diagnostic sample from 2026-12-01 means
elapsed since that initial sample ~122h30m2s, not necessarily
the exact charge disconnection time.

| Diagnostic | Previous #3 | Latest #3 | Delta |
|---|---:|---:|---:|
| Position | 0% | **0%** | none |
| Displayed MCU Battery | 100% | **100%** | none |
| Raw SAADC VDDH | 3845 mV | **3850 mV** | **+5mV** |
| #3 corrected input rail | 3947 mV | **3952 mV** | **+5mV** |
| nRF VDD | 3375 mV | **3376 mV** | +1mV |
| SAADC samples | 731 | **736** | +5 |
| SAADC last uptime | 438,032,125 | **441,032,140** | +3,000,015ms |
| Tuya accepted/rejected | 4478/2 | **4478/2** | no change |
| Soft framing / ring overflow / HW UART errors | 0/0/0 | **0/0/0** | no change |
| RX GPIO starts reported idle | 1158 | **1158** | no change |
| PPI enabled / starts / fallbacks / late IRQs | 1/1157/1/0 | **1/1157/1/0** | no change |
| Full HW RX sessions enter/exit | 53/53 | **53/53** | no change |
| STOP / goal-silence / watchdog exits | 23/30/0 | **23/30/0** | no change |
| Commands TX OK / position matched / timeouts | 54/53/0 | **54/53/0** | no change |
| LQI | 109 | **134** | normal fluctuation |

Estimated UARTE0 time ratio from cumulative counters:
`1007525 / 441032140 * 100 ≈ 0.22845%`. The TIMER3
software-sample total is `1170ms` (~0.000265% of uptime);
**neither field measures electric current or battery energy**.
They include periods of movement and other UART activity.

**Firmware identity anomaly must be resolved, not silently
assumed:** Historical user testing identifies #3 as firmware
**v42.0-50**. The official v42.0-50 branch `src/main.c`
sets SWBuildID `42.0-50` and **does not declare**
`0xF19B, 0xF19C, 0xF19D, 0xF19E`. Official v42.0-52 branch
does declare these. Converter v42.0-52 exposes 51 fields only
for `device.softwareBuildID >= 42.0-51`.

Therefore, four numeric fields **are inconsistent with an
unmodified v42.0-50 binary under normal direct Basic-cluster
read semantics**. Potential explanations include different
on-device firmware or metadata than historically recorded,
newly refreshed cached/previously published values, or
an unusual converter/device state inconsistency. Do NOT
infer that #3 was reflashed: counters/uptime have continued
monotonically, and no new firmware installation was
reported.

**Needed verification:** read and note the *current device #3*
Firmware ID in Zigbee2MQTT and preferably obtain a direct
Basic-cluster read response for `0xF19B..0xF19E` with its
actual device IEEE address. If that reports 42.0-50 while
these attributes read directly, investigate the exact flashed
UF2/source hash; do not conclude automatically that the old
branch is the deployed binary. If a read fails but the UI
still shows numerical values, these may be stale Zigbee2MQTT
cached state.

**Autonomy and reliability:** The last 50m ADC voltage
changed +5mV (likely normal transient measurement/load
variation), not proof of charging. No new motor traffic,
errors, watchdog, or reset are visible. Continue
#3 endurance trial without changing firmware. No device
action or config edit performed in recording this entry.


## 2026-12-07 ledger correction — test #3 is v42.0-52, not v42.0-50

The user explicitly corrected the assistant: **"42.0-52 мы 5 дней
тестируем эту прошивку"**, referring to test blind #3. This
overrides the assistant's older version label, which was mistakenly
repeated in daily report summaries and interpretations of the
shared converter. The 51-field diagnostics, including
`ppi_armed=1`, `ppi_orphan_recoveries=0`,
`timer_sample_ms=1170` and `uarte_enabled_ms=1007525`
are consistent with the correctly identified v42.0-52
firmware. Past diagnoses of "unexpected 51 attributes
on v42.0-50", stale metadata, or hypothetical recent
reflashing of #3 are **retracted**.

For the corrected five-day source data and battery trend
use the [canonical v42.0-52 #3 endurance log](https://github.com/asustek1978/zigbee-blind-nrf52840/blob/experiment/v42-0-52-event-rx-poll-6s/docs/v42-0-52-test-blind-3-timed-endurance-log.md).
The source original as a historical archive is intentionally
preserved to avoid silently rewriting measurement observations.
