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
