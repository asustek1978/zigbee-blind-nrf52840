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
