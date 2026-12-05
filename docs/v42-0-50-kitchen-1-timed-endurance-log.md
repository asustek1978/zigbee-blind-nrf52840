# P3 kitchen blind #1 — timed battery/endurance test, v42.0-50

## Start and scope

- **Record opened:** 2026-11-28 21:21 UTC+03:00 (18:21 UTC).
- **Actual discharge T0:** time when external charger is DISCONNECTED and
  the blind is left on battery power; if later than the record timestamp,
  note the later timestamp for an accurate runtime.
- **Device:** #1 kitchen right P3, nRF52840 HW-954, experimental firmware
  v42.0-50. #2 kitchen left stays on v41.3.

- **Battery nominal capacity confirmed by user (later clarification): 2000 mAh for #1**. Test blind #3 has a different **1800 mAh** nominal pack. These are rated, not independently measured usable capacities; do not infer consumed mAh from DP13% directly.

- **Objective:** battery runtime and receive/control reliability under
  NORMAL daily operation, not a 16-command/day stress test.
- **Test regime:** normal existing Home Assistant open/close automations
  (nominally two motions/day) and manual interactions only when needed.
  No extra synthetic commands, re-flashes or charging during the run.
- **Checkpoints:** ~24 h, ~48 h, then daily up to 14 days, and at
  first 90%, 80%, 50%, 20%, 10%, or loss of motor/communication.
  End when low battery or stable power loss requires recharging; do
  not deep-discharge a lithium pack.

## Baseline (last user supplied readings before test start)

| Measure | Baseline | Note |
|---|---:|---|
| MCU DP13 Battery | 100% | Coarse motor estimate, may lag |
| Cover position | 20% | Last posted, can change by automation |
| Multimeter at HW-954 input | 3884 mV | User measurement |
| nRF raw VDDH | 3870 mV | Independent SAADC |
| nRF v42.0-50 displayed calibrated VDDH | 3973 mV | **Invalid correction for board #1** |
| Experimental board #1 estimate from raw | ~3885 mV | 3870 + 15 mV, offline analysis only |
| nRF VDD | 3325 mV | Regulated rail, NOT battery |
| SAADC samples | 39 | 10-min low-duty sampling |
| SAADC last uptime | 23,430,118 ms | Stored in firmware, time since power-on |
| SAADC last error | 0 | Mask 3 (both channels valid) |
| Tuya frames OK / rejected | 888 / 0 | Since last boot |
| RX framing errors, ring overflows | 0 / 0 | |
| UART handoff errors, hardware errors | 0 / 0 | |
| PPI starts / fallbacks / late IRQs | 287 / 0 / 0 | |
| HW direct enters / exits / active | 9 / 9 / 0 | |
| Session total | 9 | |
| STOP-guard / goal-silence / watchdog exits | 5 / 2 / **2** | Two watchdogs before T0: monitor delta |
| Commands queued / TX OK / TX failed | 14 / 14 / 0 | |
| Position reported / STOP reported | 7 / 2 | |
| Command timeout no report / no target | 0 / 0 | |
| LQI | 142 | Snapshot |

### What to collect at each checkpoint

- Current timestamp and days/hours since T0
- Battery % (original P3 MCU DP13) and actual curtain position
- `saadc_vddh_mv` RAW and `saadc_samples`; fresh sample needed to
  compare voltage (sample every 10 minutes), `saadc_valid_mask` and
  `saadc_last_error`.
- Optional multimeter **at INPUT of HW-954** with charger disconnected,
  motor stopped, timed near latest SAADC sample.
- `session_total`, `session_stop_guard_exits`,
  `session_goal_silence_exits`, `session_watchdog_exits`,
  `hw_direct_active`, `hw_direct_enters`, `hw_direct_exits`;
  `tuya_frames_ok`, `tuya_frames_rejected`, `rx_framing_errors`,
  `rx_ring_overflows`, `ppi_fallbacks`, `uart_hardware_errors`,
  `cmd_tx_ok`, `cmd_tx_failed`, `cmd_timeout_no_report`,
  `cmd_timeout_no_target`.
- Battery runtime ends when the battery is too low to operate the
  motor normally or safely, not solely when DP13 reaches zero.

## Checkpoint 1 — approximately +30 minutes device uptime

User supplied the following fresh Zigbee2MQTT `Refresh bench diagnostics` snapshot
after the baseline. This is +1,800,009 ms (30 min) in `saadc_last_ms`;
the wall-clock sample time and actual charger-disconnection time were not
independently confirmed. No new multimeter reading was taken.

| Parameter | Baseline | Checkpoint 1 | Change |
|---|---:|---:|---:|
| DP13 battery | 100% | 100% | 0 pp |
| Cover position | 20% | 20% | unchanged |
| Raw SAADC VDDH | 3870 mV | 3870 mV | 0 mV |
| Displayed v50 board-#3 calibration | 3973 mV | 3973 mV | unchanged, INVALID for #1 |
| **Offline estimated board-#1 input (RAW+15)** | **3885 mV** | **3885 mV** | **0 mV** |
| SAADC samples | 39 | 42 | +3 |
| SAADC last uptime | 23,430,118 ms | 25,230,127 ms | +1,800,009 ms |
| SAADC valid mask / error | 3 / 0 | 3 / 0 | unchanged |
| Tuya frames OK / rejected | 888 / 0 | 888 / 0 | no new UART frames |
| HW direct enters / exits / active | 9 / 9 / 0 | 9 / 9 / 0 | unchanged |
| Session total | 9 | 9 | unchanged |
| STOP / goal-silence / watchdog exits | 5 / 2 / 2 | 5 / 2 / 2 | no new watchdog |
| PPI starts / fallbacks / late IRQs | 287 / 0 / 0 | 287 / 0 / 0 | unchanged |
| UART framing / overflow / hardware errors | 0 / 0 / 0 | 0 / 0 / 0 | unchanged |
| Commands TX OK / failed | 14 / 0 | 14 / 0 | unchanged |
| Linkquality | 142 | 142 | unchanged |

Interpretation: stable short idle snapshot and fresh SAADC measurements,
not an estimate of current draw or long-term runtime. Firmware remains
v42.0-50 and **no firmware calibration constant was changed**.

## Checkpoint 2 — 2026-11-29, approx. 19:07 UTC+03:00

User sent a new Zigbee2MQTT 47-field diagnostic snapshot. From the
first baseline: last ADC sample uptime increased **79,800,391 ms
(22 h 10 m)**; from checkpoint 1 increased **78,000,382 ms (21 h 40 m)**.
Exact charger-disconnect time is still unconfirmed; ADC uptime is
not itself proof of unplugged-battery runtime. No independent new
multimeter measurement.

| Parameter | Baseline | Checkpoint 1 | Checkpoint 2 | Change since #1 |
|---|---:|---:|---:|---:|
| DP13 motor battery | 100% | 100% | 100% | unchanged |
| Cover position | 20% | 20% | 20% | unchanged |
| Raw SAADC VDDH | 3870 mV | 3870 mV | **3765 mV** | **-105 mV** |
| Displayed v50 board-#3 calibration | 3973 mV | 3973 mV | 3865 mV | wrong for #1 |
| Offline #1 estimate raw +15 mV | 3885 mV | 3885 mV | **3780 mV** | **-105 mV** |
| SAADC samples | 39 | 42 | 172 | +130 |
| SAADC last uptime, ms | 23,430,118 | 25,230,127 | 103,230,509 | +78,000,382 |
| SAADC valid mask / last error | 3 / 0 | 3 / 0 | 3 / 0 | good |
| nRF VDD | 3325 mV | 3325 mV | 3324 mV | -1 mV |
| Tuya frames OK / rejected | 888 / 0 | 888 / 0 | 1091 / 0 | +203 / 0 |
| RX framing errors / overflow | 0 / 0 | 0 / 0 | 0 / 0 | unchanged |
| UART handoff / HW errors | 0 / 0 | 0 / 0 | 0 / 0 | unchanged |
| PPI starts / fallbacks / late IRQs | 287 / 0 / 0 | 287 / 0 / 0 | 338 / 0 / 0 | +51 / 0 / 0 |
| HW direct enters / exits / active | 9 / 9 / 0 | 9 / 9 / 0 | 11 / 11 / 0 | +2 / +2 / 0 |
| Session total | 9 | 9 | 11 | +2 |
| STOP / goal-silence / watchdog exits | 5 / 2 / 2 | 5 / 2 / 2 | 6 / 3 / 2 | +1 / +1 / **0** |
| Commands queued / TX OK / failed | 14 / 14 / 0 | 14 / 14 / 0 | 16 / 16 / 0 | +2 / +2 / 0 |
| Position reported / STOP reported | 7 / 2 | 7 / 2 | 9 / 2 | +2 / 0 |
| Command timeouts no report / no target | 0 / 0 | 0 / 0 | 0 / 0 | unchanged |
| Linkquality | 142 | 142 | 134 | -8 |

Last completed session: ID 11, `last_reason=1` STOP guard,
`last_stop=1`, `last_goal=1`, target=80%, DP3=80%, 50 valid frames,
735 EasyDMA bytes, last silence 54 ms.

Interpretation: no *new* watchdog exits or errors, two new successful TX
and position reports, idle UART returned to low-power state. Raw VDDH
is 105 mV lower than baseline, while motor MCU still shows 100%.
Cannot infer capacity or steady-state drain from two voltage points:
post-charge voltage relaxation, load/temperature and battery gauge
reporting are confounders. Continue normal automated use; no firmware
or voltage-correction changes during the trial.

## Checkpoint 3 — 2026-12-02, ~97 h 30 min after baseline ADC sample

New user-supplied 47-field Zigbee2MQTT diagnostic snapshot for kitchen
right blind **#1** on experimental v42.0-50 (no evidence of a firmware
reflash since baseline). Time since original ADC sample based on device
uptime: **374,431,862 − 23,430,118 = 351,001,744 ms =
97 h 30 min 1.744 s (4 d 1 h 30 m)**. The actual battery-only
interval is approximate unless charger disconnect time is established.

| Parameter | Start | Previous #2 | Now #3 | Delta vs #2 |
|---|---:|---:|---:|---:|
| Motor MCU DP13 Battery | 100% | 100% | **50%** | -50 pp |
| Cover position | 20% | 20% | 20% | 0 pp |
| RAW SAADC VDDH | 3870 mV | 3765 mV | **3415 mV** | **-350 mV** |
| Displayed firmware calibration (wrong for #1) | 3973 mV | 3865 mV | **3506 mV** | -359 mV |
| **Offline estimated #1 input RAW +15 mV** | **3885 mV** | **3780 mV** | **3430 mV** | **-350 mV** |
| nRF VDD | 3325 mV | 3324 mV | 3328 mV | +4 mV |
| SAADC samples | 39 | 172 | **623** | +451 |
| SAADC last uptime, ms | 23,430,118 | 103,230,509 | **374,431,862** | +271,201,353 ms (~75h20m) |
| SAADC valid mask / last error | 3 / 0 | 3 / 0 | 3 / 0 | good |
| Tuya frames OK / rejected | 888 / 0 | 1091 / 0 | **1700 / 1** | +609 / +1 |
| RX framing errors | 0 | 0 | **4** | +4 |
| RX bad STOP post exit 30s | 0 | 0 | **4** | +4 |
| RX ring overflows | 0 | 0 | 0 | no new errors |
| UART handoff / HW errors | 0 / 0 | 0 / 0 | **0 / 3** | +0 / +3 |
| PPI starts / fallbacks / late IRQs | 287 / 0 / 0 | 338 / 0 / 0 | **494 / 2 / 0** | +156 / +2 / 0 |
| HW direct enters / exits / active | 9 / 9 / 0 | 11 / 11 / 0 | **17 / 17 / 0** | +6 / +6 / 0 |
| Session total | 9 | 11 | **17** | +6 |
| STOP / goal-silence / watchdog exits | 5 / 2 / 2 | 6 / 3 / 2 | **9 / 6 / 2** | +3 / +3 / **0** |
| Cmd queued / TX OK / failed | 14 / 14 / 0 | 16 / 16 / 0 | **22 / 22 / 0** | +6 / +6 / 0 |
| Position reported / STOP reported | 7 / 2 | 9 / 2 | **15 / 2** | +6 / 0 |
| Command timeouts no report / no target | 0 / 0 | 0 / 0 | 0 / 0 | no new timeouts |
| Linkquality | 142 | 134 | 120 | -14 |

Latest session #17: last reason STOP guard (1), last STOP=1,
last goal=1, last target=80, DP3=80, 50 valid frames, 735 DMA bytes,
54 ms last silence.

### Interpretation

- **Battery gauge now 50%,** accompanied by a large drop of the #1
  estimated board-input voltage from 3885 mV at start to 3430 mV now
  (−455 mV). Follow near-term voltage, motor torque, low-power cutoffs
  and command success; do not linearly extrapolate time to zero.
- **New UART RX anomalies:** 4 software invalid STOP bits (all marked
  post-exit within 30 s), 3 UART hardware errors, 2 PPI fallback starts
  and 1 Tuya rejected frame. This breaks the earlier zero-error trend,
  but does not by itself prove a motor control failure. Capture deltas
  and correlation with movements/voltage. No overflows or handoff
  errors.
- **No new 120s watchdog** since baseline: remains 2. New 6 RX sessions
  all closed with 3 STOP guard and 3 Goal + Silence; direct RX idle.
- All six additional motor UART TX succeeded and all six resulted in
  passive matched position reports; no command timeout was recorded.
- Firmware's `saadc_vddh_calibrated_mv=3506` remains **invalid for board
  #1**: still using board #3's coefficient. For cross-check use RAW
  **3415 mV +15 = ~3430 mV** as *unverified current meter estimate*.
  Last DMM spot-check #1 was at much higher voltage; no simultaneous
  meter measurement with this new reading.
- Continue **normal usage**, not artificial extra movements; recharge
  before unsafe overdischarge or when the motor fails. Consider
  verifying voltage with DMM directly at HW-954 input, if convenient,
  to validate that +15 mV remains appropriate at the low point.
- This test uses manual Zigbee2MQTT snapshots; these figures were
  provided by the user, not fetched directly from Home Assistant.

## Power optimization audit — 2026-12-02, user considers 4 days to 50% inadequate

The user explicitly states **four days to reported 50% battery is much
too short**; prior comparison with original WBR3 1–2 days is not an
acceptable target. Aim for multiweek endurance where feasible, after
measuring actual electrical loads. **Do not assume 50% gauge maps to
50% remaining stored energy.**

Read **actual v42.0-50 source** on experimental branch:

1. `src/main.c` defines
   `P3_ZIGBEE_POLL_INTERVAL_MS 1000U` and applies it with
   `zb_zdo_pim_set_long_poll_interval()` following successful
   reboot/rejoin. **This branch is NOT running the previously discussed
   6000 ms interval**, even though the user had requested 6s for battery
   experiments. 1s means nominally 86,400 long polls/day vs 14,400
   at 6s (subject to ZBOSS scheduling and bursts).
2. The main RX loop calls `p3_soft_uart_read(&received,
   K_MSEC(100))`. In `src/p3_soft_uart.c` idle mode
   `k_sem_take(&p3_soft_rx_sem, timeout)` waits at most 100 ms,
   i.e. **up to ten periodic wakeups per second** and
   ~864,000/day, even without MCU traffic. The active UARTE
   branch uses a shorter 3ms service wait. Evaluate replacing idle
   periodic timeouts with an event-driven (or markedly longer)
   wait, keeping RX event servicing and packet correctness intact.
3. `prj.conf` has `CONFIG_TICKLESS_KERNEL=y` and
   `CONFIG_PM_DEVICE=y`, but tickless alone does not demonstrate
   microamp sleep or guarantee no regulator/MCU/board current draw.
4. `src/p3_power_diag.c` measures SAADC every 600,000 ms
   (10 minutes), unlikely to explain the entire drain without
   measured evidence.

Potential confounders:
- The #1 trial started with **3.884 V at HW-954 input**, while
  #3 after a documented full charge was **4.071 V at board input**
  and **4.157 V at the battery terminals**. These are different
  devices; do not infer identical charger cutoff or battery chemistry
  without direct #1 battery-terminal measurement. #1 MCU reported
  100% at start but this was not independent verification of
  full cell charge.
- #1 now has RAW SAADC 3415 mV, estimated HW-954 input **3430 mV**,
  DP13 50%; voltage-to-SoC inference unreliable without battery
  chemistry/load/measurements.
- Four RX framing errors, three UART hardware errors and two
  PPI fallbacks appeared since prior snapshot; possible physical
  noise/no voltage margin, but no proof of energy causation.

**Next steps:** Keep current v42.0-50 endurance test as baseline;
record battery voltage, percentage, motion confirmation and
error deltas. For the NEXT controlled test firmware, change one
thing at a time: (a) consider ZB long poll 6000ms in a test build
with command latency validation; (b) reduce or eliminate the
100ms idle RX-loop timeout without breaking RX service and
hardware-motion watchdog; (c) measure **actual standby current
at battery, nRF board and motor electronics**, preferably with
a suitable shunt/measurement system, with motor idle versus
moving and Zigbee joined versus disconnected. Verify physical
position calibration after restart. **No code change, reflash
or Home Assistant command executed during this audit.**

## Checkpoint 4 — 2026-12-03, ~122 h 20 min after baseline ADC sample

New manually provided Zigbee2MQTT diagnostic for kitchen **blind #1**
running v42.0-50. Device ADC uptime rose from 374,431,862 ms in
checkpoint 3 to **463,832,327 ms**: **89,400,465 ms (24h 50m 0.465s)**.
Since baseline ADC at 23,430,118 ms, the elapsed uptime is
**440,402,209 ms (122h 20m 2.209s; ~5d 2h 20m)**.
This is uptime between telemetry snapshots, *not* independently metered
current or exact charger-disconnection time.

| Parameter | Start | Previous #3 | Now #4 | Delta vs #3 |
|---|---:|---:|---:|---:|
| Motor MCU DP13 Battery | 100% | 50% | **30%** | **-20 pp** |
| Cover position | 20% | 20% | 20% | unchanged |
| RAW SAADC VDDH | 3870 mV | 3415 mV | **3360 mV** | **-55 mV** |
| Firmware v50 board-#3 calibration (NOT valid for #1) | 3973 mV | 3506 mV | **3449 mV** | -57 mV |
| **Offline estimated #1 input RAW +15 mV** | **3885 mV** | **3430 mV** | **3375 mV** | **-55 mV** |
| nRF VDD | 3325 mV | 3328 mV | **3326 mV** | -2 mV |
| SAADC samples | 39 | 623 | **772** | +149 |
| SAADC last uptime, ms | 23,430,118 | 374,431,862 | **463,832,327** | +89,400,465 |
| SAADC valid mask / last error | 3 / 0 | 3 / 0 | **3 / 0** | valid |
| Tuya frames OK / rejected | 888 / 0 | 1700 / 1 | **1903 / 1** | +203 / 0 |
| RX software framing errors | 0 | 4 | **8** | **+4** |
| RX bad STOP within 30s after exit | 0 | 4 | **8** | **+4** |
| RX ring overflows | 0 | 0 | **0** | no errors |
| UART handoff / HW errors | 0 / 0 | 0 / 3 | **0 / 3** | 0 / 0 |
| PPI starts / fallbacks / late IRQs | 287 / 0 / 0 | 494 / 2 / 0 | **550 / 4 / 0** | +56 / **+2** / 0 |
| HW direct enters / exits / active | 9 / 9 / 0 | 17 / 17 / 0 | **19 / 19 / 0** | +2 / +2 / 0 |
| Session total | 9 | 17 | **19** | +2 |
| STOP / goal-silence / watchdog exits | 5 / 2 / 2 | 9 / 6 / 2 | **10 / 7 / 2** | +1 / +1 / **0** |
| Commands queued / TX OK / failed | 14 / 14 / 0 | 22 / 22 / 0 | **24 / 24 / 0** | +2 / +2 / 0 |
| Position reported / STOP reported | 7 / 2 | 15 / 2 | **17 / 2** | +2 / 0 |
| Command timeouts no report / no target | 0 / 0 | 0 / 0 | **0 / 0** | unchanged |
| Linkquality | 142 | 120 | **131** | +11 |

Latest session #19: `last_reason=1` STOP guard, `last_stop=1`,
`last_goal=1`, target=80, DP3=80, `last_silence_ms=142`,
49 valid parser frames, 720 EasyDMA bytes. Session exit causes
account for all 19: 10 STOP + 7 GoalSilence + 2 watchdog.

**Assessment:** reported battery has fallen from 50% to **30%** in
the latest ~24h50m, and board-input voltage estimate is **3375 mV**.
There is not enough evidence to extrapolate run time to empty: DP13
gauge may be coarse/nonlinear, initial #1 "100%" was not necessarily
fully charged (initial board rail only ~3885 mV), and voltage under
motor load may sag. This is poor autonomy for the intended multiweek
goal. Motor MCU still confirms both newly transmitted targets,
all full RX sessions exited, and there are no new watchdogs, handoff
errors, hardware errors or command timeouts.

**New RX issues:** software framing STOP errors increased 4→8, all
classified within 30s of RX exit, and PPI fallback count 2→4.
These are real diagnostic observations, not proof of motion failure
or cause of battery drain. Observe whether their incidence worsens
as supply declines.

**Recommended user action:** maintain normal operation only if motor
is behaving; check battery-terminal and HW-954-input voltage using
multimeter at rest (charger disconnected), monitor next checkpoint
at 20% or within a day, avoid repeated stress movements and
excessive Li-ion discharge, and terminate/recharge if motion weakens
or supply falls abnormally. No reflash or automation change during
the baseline endurance test. v42.0-50 still has 1000ms Zigbee poll and
100ms idle RX-loop timeout; proposed software optimizations are for
a later *separate* tested build, not for modifying the current test.

## Fresh multimeter measurement — battery 4.070 V, nRF input 3.837 V (user follow-up)

User supplied an independent two-point voltage check on kitchen blind
**#1**: **4.070 V at the battery terminals** and **3.837 V at the
nRF52840 board**. Assuming measurements were at roughly the same
time and the board reading denotes its power input rather than a
regulated 3.3 V rail, the difference is
**4.070 - 3.837 = 0.233 V (233 mV, 5.72% of cell voltage)**.

This is NOT a simultaneous SAADC-vs-multimeter calibration
check. The preceding #1 snapshot at 30% MCU gauge recorded raw SAADC
**3.360 V** and offline HW-954 input estimate **3.375 V**.
The latest board-input multimeter **3.837 V** is
**462 mV higher** than that previous offline board-input estimate,
and 477 mV above the previous raw SAADC. The samples were taken
at different times and possibly under different charging/load
conditions; this is **not a credible continuing monotonic
discharge slope** without explanation. Do not silently overwrite
the previous 30% time-series point or assume a recharge was made.
Likewise, neither the previous MCU `Battery=30%` nor the new
4.070 V battery-terminal reading alone establishes true state of
charge or usable remaining capacity.

**Key question for further measurement:** Was the charger connected
or the battery recently charged between the previous telemetry
and these DMM readings? Verify the two DMM readings were nearly
simultaneous with the motor idle, charging disconnected, and
identify the exact nRF test point. For diagnostic localization,
repeat the cell and board input voltages under motor motion if
safe; compare the power path/components and wiring for a
consistent ~233 mV voltage drop. The drop is NOT the previously
derived SAADC calibration offset (+15 mV) and should not be
compensated in code. The differential may be from a diode,
protection circuit, connectors, wiring or load; the actual
circuit and current have not been independently measured.

**Action:** observation logged only; no firmware/charger/motor
action or test status assumption. Before projecting #1
battery duration, reconcile charging state and fresh concurrent
Zigbee diagnostic.

## Clamp-meter current check — attributed to v42.0-50 (user correction, 2026-12-05)

**Important provenance correction:** The user explicitly clarified
that the video and current measurements were taken on **firmware
v42.0-50**, BEFORE upgrading to v42.0-52. Do **not** attribute these
values to the v42.0-52 six-second Zigbee poll or event-driven idle
loop, and do not use them to evaluate the effect of those changes.

- User-reported motor-running current: **~0.5 A (500 mA)**.
- Clamp-meter video (GD168B, DC mode): apparent no-visible-motion
  readings around **0.03–0.08 A (30–80 mA)**; these are observations
  on the older v42.0-50 setup, not confirmed precision standby current.
- User also **explicitly confirmed that the clamp was around one
  battery conductor only**, not positive and negative together.
  Do not repeat that question or suggest both wires were in the jaws.
- The remaining uncertainty is whether the idle-looking readings
  reflect actual sustained supply current. DC clamp-meter offset,
  resolution, zero stability and placement at low currents still
  matter; a precision series current/low-burden shunt measurement
  could independently confirm.
- For a 2000mAh nominal pack, two 30-second daily moves at 0.5A
  would cost ~8.33mAh/day; by contrast hypothetical continuous
  30–80mA idle would be 720–1920mAh/day. This illustrates why
  standby current is the priority, but **do not claim a verified
  constant 30–80mA load**.
- This is not a controlled A/B comparison between v42.0-50 and
  v42.0-52. A *new* current measurement under v42.0-52, using
  the same meter/procedure and battery load, would be needed
  before claiming an improvement or deterioration.

The earlier record in v42.0-52's test log has been corrected to
reference these measurements as **pre-upgrade baseline only**.
No new code, motor command or firmware change was performed in
making this provenance correction.

## Calibration caveat

- #3 reference coefficient is 3598/3505 (~+2.65%). The same coefficient
  gave +72 mV error at 3.331 V and +89 mV error at 3.884 V on #1.
- #1 RAW vs meter errors: -16 mV (3315 vs 3331), -14 mV
  (3870 vs 3884). Estimated suitable #1 calibration: +15 mV.
- **No new firmware with +15 mV was flashed in this record.**
  Do not treat displayed `saadc_vddh_calibrated_mv` as accurate for #1.
  Use RAW +15 mV in post-processing during this test.
- This is estimated INPUT voltage on HW-954, not BAT+ voltage.

## Stop / investigate conditions

- Motor stops operating, position calibration lost after normal reset,
  spontaneous resets, errors or watchdog count persistently increases,
  or sustained current draw is unexpectedly high.
- One watchdog exit does not prove motor failure; record session
  circumstances and compare delta, not raw cumulative values.
- Test does not independently collect Zigbee telemetry: manual
  snapshots from Zigbee2MQTT are needed unless external monitoring is
  separately installed.
