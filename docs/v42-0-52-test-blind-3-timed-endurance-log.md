# P3 test blind #3 — confirmed v42.0-52 endurance test

> **Firmware correction (user-confirmed): Test blind #3 has been running
> v42.0-52 for the entire current five-day endurance test, beginning
> approximately 2026-12-01 at 21:45 UTC+03:00.** Prior assistant logs
> incorrectly classified #3 as v42.0-50. This record supersedes that
> interpretation. Do not mix with kitchen right blind #1 (separate
> v42.0-52 test beginning Dec 5), or kitchen left blind #2 (v41.3).

## Device and trial baseline

- Device: **test blind #3**; nRF52840 HW-954 with P3 motor MCU.
- **Firmware: v42.0-52 throughout this five-day test**, per user's
  explicit correction. No mid-test reflash reported.
- Battery capacity: **1800 mAh nominal** (different from blind #1's 2000mAh).
- **Full charge then start of endurance trial:** around
  **2026-12-01 21:45 UTC+03:00**, as previously confirmed by user.
  The clock reference is approximate, while SAADC device-uptime
  samples permit precise between-sample deltas.
- DMM baseline: at battery terminals **4157 mV**, at HW-954 input
  **4071 mV** (86mV separate path difference). SAADC raw VDDH
  **3965 mV**, board #3 one-point calibrated diagnostic
  **4070 mV**; MCU battery DP13 display **100%**.
- This board #3 calibration (`raw * 3598 / 3505`) was validated
  against its own DMM readings. It is not applicable to blind #1.
  The calibrated output estimates the **HW-954 supply input**, not
  the battery terminal voltage and not remaining charge capacity.

## Continuous trial — checkpoints (v42.0-52, #3 only)

| Observation | Device uptime relative to first ~30s sample | RAW SAADC VDDH | #3 calibrated board input | MCU Battery | Position confirms / motor TX OK |
|---|---:|---:|---:|---:|---:|
| Dec 1 initial | 0 | 3965mV | **4070mV** | 100% | 0 / 0 |
| Dec 2 | ~24h20m | 3900mV | **4003mV** | 100% | 12 / 12 |
| Dec 3 | ~49h20m | 3870mV | **3973mV** | 100% | 23 / 24 |
| Dec 5 | ~88h50m | 3855mV | **3957mV** | 100% | 38 / 39 |
| Dec 6 first | ~121h40m | 3845mV | **3947mV** | 100% | 53 / 54 |
| Dec 6 follow-up | ~122h30m | 3850mV | **3952mV** | 100% | 53 / 54 |

The latest follow-up SAADC sample uptime is **441,032,140 ms**
(122h30m32.140s since reboot, 122h30m02.134s since first
ADC 30,006ms sample). Previous sample uptime
**438,032,125 ms**, so **50m0.015s** between samples.
The latest 5mV apparent recovery is small and **not evidence
of charging**. Total change vs initial board-input baseline:
**4070→3952mV = -118mV**, a voltage trend rather than
a measurement of consumed mAh; lithium voltage is nonlinear.

## Latest full diagnostics — Dec 6 follow-up (~122h30m after boot)

| Metric | Latest cumulative value |
|---|---:|
| Position UI | 0% |
| Motor-reported battery | 100% (coarse/unverified as SoC) |
| Tuya frames OK / rejected | 4478 / 2 |
| Software UART framing errors / ring overflows | **0 / 0** |
| RX bad STOP within 30s after UARTE exit | 0 |
| Accepted GPIO starts reported idle | 1158 |
| UART handoff / HW errors | **0 / 0** |
| Full hardware RX enters / exits / active now | 53 / 53 / 0 |
| Full RX sessions STOP guard / GoalSilence / watchdog | 23 / 30 / **0** |
| PPI enabled / starts / fallbacks / late IRQs | 1 / 1157 / 1 / 0 |
| **PPI armed / orphan recoveries** | **1 / 0** |
| **TIMER3 cumulative sample time** | **1170 ms** |
| **UARTE0 cumulative enabled time** | **1,007,525 ms** |
| SAADC samples / last uptime | 736 / 441,032,140 ms |
| SAADC nRF regulated VDD / valid mask / error | 3376mV / 3 / 0 |
| Motor commands queued / TX OK / failed | 54 / 54 / **0** |
| Matching position reports / command timeouts | 53 / **0** |
| LQI | 134 |

The 53 RX sessions are fully accounted for by **23 STOP**
and **30 DP3-goal/3s-silence** exits, with **zero watchdog**.
Motor target matches are received MCU reports, not an
independent position measurement. The last session #53
had fresh goal DP3=100, last target=100 and reason 5
(GoalSilence); cover UI reports 0% due to covering-position
transformation/inversion.

UARTE0 enabled proportion: `1,007,525 / 441,032,140
≈ 0.002284`, i.e. **~0.228% of device uptime**. This
is a **time ratio**, not measured standby electrical current
or a complete radio/peripheral energy budget.
`ppi_orphan_recoveries=0` means no recorded orphan
TIMER3/GPIO listener restorations.

## Resolved converter/firmware interpretation

After installation of the shared v42.0-52-compatible
`p3_nrf52840.mjs`, Zigbee2MQTT displayed **51 diagnostics
in 11 batches**. The four newly introduced indicators
`ppi_armed` (0xF19B), `ppi_orphan_recoveries` (0xF19C),
`timer_sample_ms` (0xF19D), `uarte_enabled_ms`
(0xF19E) initially appeared as **N/A**, then returned
the real values **1, 0, 1170ms, 1,007,525ms**.
The latest values are **expected for v42.0-52**, and
**must not be treated as an inconsistency with v42.0-50**:
the old v50 assignment was the assistant's bookkeeping mistake.

The older archive
[`v42-0-50-test-blind-3-observation-log.md`](../../blob/experiment/v42-0-50-vddh-calibration/docs/v42-0-50-test-blind-3-observation-log.md)
contains raw historical measurements but **its Dec 1–6
firmware identification is superseded by this log**.
It may also include observations **before Dec 1**;
do not infer those were also v42.0-52 without evidence.

## Next check / limits

Continue **#3** endurance trial without unnecessary reflash.
Track `saadc_last_ms` + RAW + #3 calibrated voltage, Tuya
rejections, STOP/framing errors, watchdog, PPI fallbacks
and cumulative UARTE0 enabled time. No charging or current
measurement occurred during this latest snapshot.
The displayed MCU **100% battery** after five days
does not independently prove a full cell or forecast
remaining duration; no precise time-to-empty claim.
Neither test blind #3 nor kitchen blind #1 should be
treated as a substitute for the other's calibration
or battery capacity.

*Reconciled from user-reported measurements and explicit
firmware correction; no connected hardware, code or
Zigbee2MQTT settings were changed.*

## 2026-12-09 — ~8-day endurance checkpoint (7073 Tuya frames, 80% MCU)

**User-provided Zigbee2MQTT UI label:** **"Штора Илья правая"**;
the cumulative-counter sequence unambiguously extends the dataset
previously recorded in this journal as **test blind #3** (same
continuous uptime, SAADC samples, UART session and frame history).
**Device numbering and UI label have been inconsistently assigned
in earlier assistant messages**: the name was at one point called
kitchen right blind #1. The present report is attributed by
**counter continuity** to this #3 trial, rather than silently
merging it with the separate post-Dec5 #1 epoch (which had
only 582 Tuya frames and SAADC uptime ~119m ms on Dec6).
Do not conflate battery capacity or calibration of two
devices without an explicit IEEE match.

**Date:** 2026-12-09, user-supplied snapshot; source of
clock ~22:37 UTC+03:00 from conversation locale. Firmware
**v42.0-52**, as explicitly user-confirmed for the five-day
trial and supported by 51 working diagnostic attributes.

### Uptime and measured voltage

| Metric | Last snapshot | Current | Delta |
|---|---:|---:|---:|
| SAADC device uptime | 441,032,140ms | **694,233,350ms** | **+253,201,210ms = 2d 22h 20m 1.210s** |
| Uptime since reboot | 5d 2h30m32s | **8d 0h50m33s** | continuous |
| SAADC samples | 736 | **1158** | +422 (10min cadence) |
| Raw SAADC VDDH | **3850mV** | **3765mV** | **-85mV** |
| #3 calibrated HW-954 input (not cell BAT terminals) | 3952mV | **3865mV** | **-87mV** |
| nRF regulated VDD | 3376mV | **3375mV** | -1mV |
| SAADC valid mask / error | 3 / 0 | **3 / 0** | valid |
| Motor MCU battery display | 100% | **80%** | -20 percentage points |
| Cover position UI | 0% | **0%** | unchanged |

Nominal battery **1800mAh**, as previously confirmed for
this test series. First fully-charged baseline on Dec1 was
HW-954 calibrated input **4070mV**, so today's estimate
**3865mV = -205mV** relative to baseline. Last ~70h20m
change was **-87mV**, distinct from direct mAh consumption
or remaining battery capacity. Coarse motor MCU DP13% finally
shows 80%; it does not yield a linear SoC curve or reliable
remaining-day prediction.

### UART / PPI / command counters

| Counter | Previous | Current | Delta |
|---|---:|---:|---:|
| Tuya accepted/rejected | 4478 / 2 | **7073 / 3** | +2595 / +1 |
| RX software framing errors / ring overflow | 0 / 0 | **0 / 0** | 0 |
| UART handoff errors / HW errors | 0 / 0 | **0 / 0** | 0 |
| GPIO accepted starts while reported idle | 1158 | **1771** | +613 |
| PPI starts | 1157 | **1770** | +613 |
| PPI fallbacks / late IRQs | 1 / 0 | **1 / 0** | 0 |
| PPI armed / orphan recovery | 1 / 0 | **1 / 0** | stable |
| Full HW RX enters / exits / active now | 53 / 53 / 0 | **83 / 83 / 0** | +30 / +30 |
| RX sessions total | 53 | **83** | +30 |
| STOP guard exits | 23 | **35** | +12 |
| Goal+Silence exits | 30 | **48** | +18 |
| 120s watchdog exits | 0 | **0** | 0 |
| Cmd queued / successfully TX / failed | 54 / 54 / 0 | **84 / 84 / 0** | +30 / +30 / 0 |
| Target position reports | 53 | **83** | +30 |
| Cmd no-report / no-target timeouts | 0 / 0 | **0 / 0** | 0 |
| `timer_sample_ms` | 1170 | **1796** | +626ms |
| `uarte_enabled_ms` | 1,007,525 | **1,603,110** | **+595,585ms** |
| LQI | 134 | **112** | link varies |

- Last full RX session ID **83** with 1497 EasyDMA bytes
  and 104 valid Tuya frames; `last_goal=1`,
  `last_stop=0`, `last_target=100`, last MCU
  `DP3=100`, exit reason **5 (Goal+Silence)** after
  3008 ms without RXDRDY. UI position=0% is transformed
  from motor reported raw DP3, not evidence of failure.
- Cumulative UARTE0 enabled proportion
  `1,603,110 / 694,233,350 * 100 ≈ 0.2309%`;
  over last 70h20m interval
  `595,585 / 253,201,210 * 100 ≈ 0.2352%`.
  UARTE0 cumulative enabled time includes hybrid
  warmup and full RX; **not direct total power usage**
  or evidence of sub-milliamp system standby current.
- `ppi_orphan_recoveries=0`, `ppi_late_irqs=0`,
  no growth in `ppi_fallbacks`, no framing or hardware
  UART faults, no command timeouts, no watchdog.
  Only **one additional rejected Tuya frame** in
  2595 accepted, without demonstrated loss of action.
  All **30 additional command transmissions have
  30 additional target-position matches** (motor-
  reported, not physically independently verified).
- This snapshot is a **new data point for #3** in the
  v42.0-52 trial, not an update to #1's separate
  ~33h observation. Existing device name/number
  ambiguity should be resolved from IEEE metadata
  if future reports show a conflicting serial sequence.

No firmware, converter, Home Assistant or Zigbee2MQTT changes,
motor commands, or battery charging were performed by the
assistant to write this log.
