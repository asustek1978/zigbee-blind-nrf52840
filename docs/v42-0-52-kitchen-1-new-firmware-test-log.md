# P3 kitchen right blind #1 — v42.0-52 experimental endurance and UART log

This is **kitchen right blind #1 (nominal 2000 mAh battery)**, NOT test
blind #3 (1800 mAh) or kitchen left blind #2 (stable firmware v41.3).

## Firmware transition from v42.0-50 to v42.0-52

- **User-confirmed action:** installed **v42.0-52** on blind #1.
  Calendar observation: **2026-12-05** (exact flash time not given).
- **Firmware code branch:** `experiment/v42-0-52-event-rx-poll-6s`.
  Verified source: `src/main.c` defines
  `P3_ZIGBEE_POLL_INTERVAL_MS 6000U` and applies
  `zb_zdo_pim_set_long_poll_interval()` following successful
  reboot/join.
- Idle UART receive loop is event-oriented, using
  `p3_rx_idle_wait_ms()` with a **5000 ms diagnostic deadline**
  instead of old 100 ms timeout; `p3_soft_uart_read()` still services
  active UARTE at 3 ms cadence. GPIO/PPI handling and a passive
  timer recovery path are retained. The change is intended to lower
  standby current, **not yet measured**.
- A **new reboot and diagnostic-counter epoch** began with the new
  firmware: cumulative counters from v42.0-50 must not be subtracted
  from the new ones. The old v42.0-50 trial no longer constitutes an
  unmodified firmware comparison after this date.
- **Battery charging state at the transition was NOT given.** The
  user did not state they recharged before or after flashing; do not
  mark this as a fresh fully charged discharge test.

Older v42.0-50 trial:
[docs/v42-0-50-kitchen-1-timed-endurance-log.md](v42-0-50-kitchen-1-timed-endurance-log.md).

## Initial post-flash baseline — 2026-12-05, ~10.5 minutes uptime

User supplied Zigbee2MQTT `Refresh bench diagnostics` values.

| Metric | Baseline after v42.0-52 installation |
|---|---:|
| UI cover position | 100% |
| Motor-reported battery DP13 | **10%** |
| UART RX ready | 1 |
| Tuya frames OK / rejected | **219 / 0** |
| RX software framing errors / ring overflows | **0 / 0** |
| RX bad STOP within 30s after UARTE exit | 0 |
| RX starts reported idle | 0 |
| UART handoff errors / HW errors | **0 / 0** |
| HW direct active / enters / exits | **0 / 2 / 2** |
| HW direct prearm timeouts / 120s watchdog | **0 / 0** |
| SAADC raw VDDH | **3835 mV** |
| SAADC calibrated VDDH, displayed | **3937 mV** — coefficient belongs to board #3, NOT reliable for #1 |
| #1 *offline* input estimate (raw +15mV) | **~3850 mV** |
| nRF regulated VDD | **3321 mV** |
| SAADC mask / attempts / last uptime / error | **3 / 2 / 630009 ms / 0** |
| PPI enabled / starts / fallbacks / late IRQs | **1 / 2 / 0 / 0** |
| Session last ID / last valid frames / last bytes | **2 / 110 / 1587** |
| Session total / active ID | **2 / 0** |
| Session STOP / watchdog / goal-silence exits | **0 / 0 / 2** |
| Last session target / DP3 / goal matched | **0 / 0 / 1** |
| Last session STOP / reason / silence | **0 / 5 (goal + silence) / 3008 ms** |
| Commands queued / TX OK / failed | **4 / 4 / 0** |
| Cmd position reported / STOP reported | **2 / 0** |
| Cmd timeout no report / no target | **0 / 0** |
| Linkquality | 116 LQI |

### Interpretation and measurement integrity

- Motor MCU reports **10%**, but this is a coarse Tuya DP13
  estimate and **not validated as true 10% state-of-charge**.
  Earlier user multimeter #1 observation was **4.070 V at battery
  terminals, 3.837 V at nRF board input** (233 mV between points);
  these are **prior**, not simultaneous readings. New raw SAADC
  3.835 V is near earlier board-input DMM 3.837 V, but do not
  claim precise calibration from asynchronous spot checks.
- Old v42.0-50 last post had **raw SAADC 3.360 V with DP13 30%**;
  now v42.0-52 has raw 3.835 V and DP13 10%. These are different
  times and reboot epochs; the apparently higher input voltage
  at lower MCU battery percentage requires confirmation of charging,
  battery-terminal voltage and acquisition conditions. **Do not
  construct an uninterrupted discharge curve across this transition.**
- SAADC display `saadc_vddh_calibrated_mv=3937` is labeled
  `Experimental v42.0-50` by existing Zigbee2MQTT external converter
  (in the v42.0-52 branch); this label does not prove that v42.0-50
  firmware is installed. It is the same one-point coefficient
  `3598/3505` calibrated for #3, whereas #1 is analyzed using
  its earlier two-point empiric raw +15 mV offset.
- Diagnostics currently healthy: 219 valid Tuya frames, no rejected
  frame or RX/UART fault, full UARTE2 enters/2 exits, two sessions
  both close on Goal+Silence with 0 watchdog.
  Four queued/sent commands vs two confirmed target reports is
  insufficient to diagnose missing motor motion without command
  chronology and any outstanding 180s report window.
- **Firmware behavior observed, battery savings NOT yet measured.**
  For useful autonomy comparison, record whether/when #1 was
  recharged and battery DMM + board DMM simultaneously, as well
  as future measured standby current or at least input-rail trend
  under equivalent movement usage.
- Verify real Zigbee command latency under 6s parent long poll,
  particularly STOP during an active movement, before declaring
  firmware fully validated.
- Logging only: **no code change, reflash, Home Assistant actuation,
  or charging initiated by the assistant**.

## Second post-flash snapshot — 20.5 min uptime (same v42.0-52 epoch)

User pasted follow-up Zigbee2MQTT state after **600,003 ms (~10m)** beyond the
initial 630,009 ms ADC point. At this snapshot `saadc_last_ms=1,230,012`
and `saadc_samples=3`, so **no reset is evident**. All UART TX/RX/session
counters remained unchanged.

| Metric | First snapshot | Second snapshot | Delta |
|---|---:|---:|---:|
| UI cover position | 100% | 100% | unchanged |
| **Displayed Battery** | **10%** | **100%** | **+90 percentage points** |
| SAADC VDDH raw | 3835 mV | **3840 mV** | **+5 mV** |
| Displayed v42.0-50 coefficient (INVALID for #1) | 3937 mV | **3942 mV** | +5 mV |
| #1 offline input estimate raw +15 mV | 3850 mV | **3855 mV** | +5 mV |
| Regulated nRF VDD | 3321 mV | 3321 mV | unchanged |
| SAADC valid mask / error | 3 / 0 | 3 / 0 | valid |
| SAADC samples / last uptime | 2 / 630,009 ms | **3 / 1,230,012 ms** | +1 / +600,003 ms |
| Tuya frames OK / rejected | 219 / 0 | **219 / 0** | **0 / 0** |
| Software framing / ring overflow | 0 / 0 | 0 / 0 | unchanged |
| Hardware UART / handoff errors | 0 / 0 | 0 / 0 | unchanged |
| HW direct RX enters / exits / active | 2 / 2 / 0 | 2 / 2 / 0 | unchanged |
| Watchdog / goal-silence exits | 0 / 2 | 0 / 2 | unchanged |
| PPI starts / fallbacks / late IRQs | 2 / 0 / 0 | 2 / 0 / 0 | unchanged |
| Commands queued / TX OK / failed | 4 / 4 / 0 | 4 / 4 / 0 | unchanged |
| Matching position reports / timeouts | 2 / 0 | 2 / 0 | unchanged |
| LQI | 116 | **131** | +15 |

### Battery discrepancy: important

**Battery increased from 10% to 100% without a single new accepted MCU Tuya frame
or receive session, and with essentially unchanged nRF input voltage.**
Therefore it cannot be attributed to an observed *new* Tuya MCU battery
report within the ten-minute interval. Neither value can be treated
as verified state-of-charge. A fresh charger action also has not been
reported in the conversation.

Inspection of v42.0-52 converter shows **two potential feeds into the same
displayed `battery` field**:
1. `diagnosticFromZigbee` maps Basic-cluster `motor_dp_battery` (`0xF109`,
   last accepted MCU DP13) into `battery`.
2. `fz.battery` is also registered on `genPowerCfg` with
   `reporting.batteryPercentageRemaining(endpoint)`.

The source of the displayed 10→100 jump is **not identified** without a
corresponding Zigbee2MQTT raw inbound message/history. Could reflect
a ZCL attribute report, a read of cached DP13, or state ordering.
In `src/main.c`, the generic ZCL battery attribute is initialized as
unknown (`0xFF`); DP13 is copied from accepted MCU state into Basic
attribute `0xF109`. Hence the diagnostic `motor_dp_battery` raw value
and a timestamped Z2M message are useful to attribute this event.

**Do not reset or rewrite the battery endurance baseline because
the displayed percentage changed.** New v42.0-52 epoch
remains 20.5 minutes into firmware uptime with the same unknown
charge state; actual battery-terminal voltage and confirmation of
whether charging occurred would be needed. Energy-saving benefit
cannot be calculated from 10 minutes and 5 mV jitter.

No changes to firmware, cover position, charging, or HA state made
when preparing this report.

