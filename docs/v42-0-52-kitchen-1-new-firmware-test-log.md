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


## genPowerCfg readback after 10%→100% displayed Battery anomaly

User used Zigbee2MQTT Dev console and obtained real **readResponse**
values from kitchen blind #1 under v42.0-52:

```text
zhc:tz: Read result of 'genPowerCfg': {"batteryPercentageRemaining":200}
zhc:tz: Read result of 'genPowerCfg': {"batteryVoltage":255}
```

Interpretation: Standard Zigbee battery percentage is stored in
**half-percent units**, therefore `200 = 100%`. Standard Zigbee
voltage `255 = 0xFF` means **unknown** (no populated
standard voltage value); it is not 25.5 V.

Verified branch source `src/main.c` at lines 952-958:
`CONFIG_P3_ZCL_BATTERY_ENABLE=y` (confirmed `prj.conf`) and,
when `state.battery_valid`, writes
`state.battery * 2` to
`genPowerCfg.batteryPercentageRemaining`.
This state comes from the motor MCU diagnostic DP13.
Firmware initializes that ZCL battery attribute to `0xFF`
at boot and thereafter writes via this mapping upon processing valid
motor battery state. It initializes `battery_voltage=0xFF`
and does not populate it from SAADC.

**Correction to earlier tentative explanation:** readback proves
the actual **Zigbee device is returning 100% from its standard
PowerConfig attribute**; this is not merely a local Z2M cache artifact.
Z2M's external converter can also map `genBasic.motor_dp_battery`
(`0xF109`) to displayed `battery`, so presentation order or an older
10% value can still explain the apparent 10→100 change. No new Tuya
frames occurred across the two previous diagnostic snapshots, so
the firmware ZCL value may already have been 100% while Zigbee2MQTT
presented the earlier 10%; exact source of the initial 10% is not
proven. Checking `genBasic` attribute **0xF109**
(`motor_dp_battery`) now can test whether it also equals 100;
if it differs, inspect Z2M event history and timing. Neither
measurement validates actual lithium-cell SOC or physical battery
health, and SAADC input-rail diagnostics remain separate.

No firmware or Z2M converter modifications made; this entry is
diagnostic interpretation of user-provided data.


## Pre-upgrade current measurements — correction (measured on v42.0-50)

**The user confirmed that the clamp-meter video and 0.5 A motor
measurement were taken on firmware v42.0-50, before v42.0-52 was
installed.** Therefore these observations are **NOT measurements
of v42.0-52 current draw or power savings**.

- On v42.0-50: **~0.5 A** during motor movement (user report);
  the video showed ~0.03–0.08 A during non-moving moments.
- The clamp encircled **one battery conductor** (user confirmed).
  Accuracy of the very small DC current readings and whether they
  represent sustained standby draw remain to be independently verified.
- Historical measurement details belong in the older
  [v42.0-50 blind #1 endurance log](../docs/v42-0-50-kitchen-1-timed-endurance-log.md)
  on the `experiment/v42-0-50-vddh-calibration` branch.
- **Post-upgrade v42.0-52 clamp indication now supplied**: 0.02–0.08 A;
  see the subsequent entry. It does not by itself establish accurate standby-current savings.


## First clamp-current observation on v42.0-52 — 2026-12-05 ~15:41 UTC+03:00

User provided follow-up current range **0.02–0.08 A (20–80 mA)**
after explicitly clarifying that the *previous* clamp readings were on
v42.0-50. The conversational context makes this the **new v42.0-52
observation for kitchen right blind #1**, taken with the same clamp
meter approach; the user did not separately supply instrument resolution,
zero-offset drift, an exact sampling duration, or a continuous logger
trace.

| Device firmware | Apparent no-motion clamp indication |
|---|---|
| v42.0-50 (older video) | **0.03–0.08 A** (30–80 mA) |
| v42.0-52 (new user report) | **0.02–0.08 A** (20–80 mA) |

The lowest displayed reading decreased by **10 mA**, while the upper
reading stayed **80 mA**. **Do not conclude an actual standby current
reduction from these ranges**, and do not claim new v42.0-52
current consumption was measured to microamp precision. A clamp meter
at tens of milliamps DC can have nontrivial zero-offset drift and
resolution error; the user has already confirmed that **exactly one
battery conductor** was encircled. No need to ask again.

Illustration *if* 20–80mA were constant battery current (NOT verified):
- 20mA -> 480mAh/day, ideal 2000mAh/20mA = 100h = 4.17 days.
- 80mA -> 1920mAh/day, ideal 2000mAh/80mA = 25h = 1.04 days.
These hypothetical values illustrate that tens of milliamps
continuously would be too high for a multiweek target,
not proof of actual endurance for either firmware.

For a valid v50 vs v52 comparison, prioritize **stable motor-stopped
battery current measured with a low-offset in-series ammeter
or appropriately sized shunt logger**, same hardware and charging
conditions; log minimum, stable average, peaks and a few minutes of
time series. Motor-running ~0.5A was recorded **only on v42.0-50**.
No new motor commands or firmware changes were made to record this.


## New endurance snapshot — ~32h30m uptime, #1 v42.0-52 (2026-12-06)

User supplied complete Zigbee2MQTT `Refresh bench diagnostics` values
for **kitchen right blind #1**, nominal **2000 mAh** battery, on
**v42.0-52**. There is no evident controller reset between the earlier
20m30s uptime checkpoint and this one:

- Previous SAADC sample uptime: `1,230,012 ms`.
- Current SAADC sample uptime: `117,030,577 ms`.
- **Elapsed between samples: `115,800,565 ms = 32 h 10 m 0.565 s`.**
- Current uptime at ADC sample: **32 h 30 m 30.577 s**.
- As with previous snapshots, actual charging/disconnect status
  has not been independently established; do not treat this as
  a known fully charged-to-empty test.

| Diagnostic metric | Previous ~20.5m | Current ~32.5h | Delta |
|---|---:|---:|---:|
| Cover UI position | 100% | **20%** | moved |
| Displayed MCU/Z2M battery percentage | 100% | **90%** | -10pp (not accurate measured SoC) |
| Raw SAADC VDDH | 3840 mV | **3700 mV** | **-140 mV** |
| Firmware #3 coefficient displayed correction (wrong for #1) | 3942 mV | **3798 mV** | -144 mV |
| **Offline estimated #1 board input raw+15mV** | **3855 mV** | **3715 mV** | **-140 mV** |
| Regulated nRF VDD | 3321 mV | 3321 mV | unchanged |
| SAADC samples / last uptime | 3 / 1,230,012 ms | **196 / 117,030,577 ms** | +193 / +115,800,565 ms |
| SAADC valid mask / last error | 3 / 0 | **3 / 0** | valid |
| Tuya frames OK / rejected | 219 / 0 | **582 / 0** | +363 / 0 |
| RX framing errors | 0 | **5** | **+5** |
| RX bad STOP within 30s after exit | 0 | **0** | unchanged: all 5 NOT classified post-exit within 30s |
| RX ring overflows | 0 | 0 | unchanged |
| RX GPIO starts reported idle | 0 | **165** | +165 |
| UART handoff / HW errors | 0 / 0 | **0 / 0** | unchanged |
| HW direct active / enters / exits | 0 / 2 / 2 | **0 / 5 / 5** | +3 enters/+3 exits |
| HW prearm timeouts / 120s watchdog | 0 / 0 | **0 / 0** | unchanged |
| PPI enabled / starts / fallbacks / late IRQs | 1 / 2 / 0 / 0 | **1 / 208 / 2 / 0** | starts+206 / fallback+2 |
| Sessions total / active ID | 2 / 0 | **5 / 0** | +3 / idle |
| STOP / goal-silence / watchdog exits | 0 / 2 / 0 | **2 / 3 / 0** | +2 / +1 / 0 |
| Cmd queued / TX OK / failed | 4 / 4 / 0 | **7 / 7 / 0** | +3 / +3 / 0 |
| Cmd position reported / STOP reported | 2 / 0 | **5 / 0** | +3 / 0 |
| Cmd timeout no report / no target | 0 / 0 | **0 / 0** | no changes |
| LQI | 131 | **149** | +18 |

Last session #5 had **STOP guard exit reason 1**, 11 valid MCU
frames, 150 DMA bytes, `last_stop=1`, `last_goal=1`,
last transmitted motor target 80%, last DP3 80%,
54 ms last silence; `hw_direct_active=0`.
Session exits reconcile: 2 STOP + 3 GoalSilence = 5, no watchdog.

### Interpretation

- **Voltage drop of 140 mV in ~32h10m** on #1 board-input estimate
  despite v42.0-52 Zigbee 6-second long poll and event-oriented UART
  idle. That is a measured voltage change, **NOT a measured mAh
  discharge or proof of a specific energy saving/loss**. The first
  state after flashing was marked 10% then 100% due to competing
  battery data sources, so current displayed 90% alone has weak
  SoC credibility.
- **Five new software bad STOP bits** (`rx_framing_errors=5`)
  but **zero** `rx_bad_stop_post_exit_30s`; these differ
  diagnostically from #1's older v42.0-50 errors after hardware
  RX exit. There were also **two PPI fallbacks** without any
  recorded `ppi_late_irqs`. Source/correlation requires more
  diagnostics, not a diagnosis of bad motor motion.
- UART command path remains functional based on passive reports:
  3 additional UART TX successes and 3 additional target matches,
  no new command failures, timeouts, hardware UART faults or
  120-second watchdog exits. Not independently confirmed actual
  physical position.
- An earlier user clamp measurement on v42.0-52 gave apparent
  **0.02–0.08 A (20–80mA)** with a single battery conductor properly
  clamped. It has insufficient low-current precision or time
  resolution to establish sustained current. A genuine continuously
  flowing 80mA would require >2Ah over this 32h interval, which
  is inconsistent with a 2000mAh nominal pack operating
  independently without charging; do not assume 80mA is steady.
- To compare endurance v42.0-50 and v42.0-52 confidently:
  confirm whether accumulator was recharged before firmware
  transition; record simultaneous multimeter **BAT terminal**,
  **HW-954 supply input**, and motor-idle amperage with a
  suitable shunt/low-burden meter at known states. Preserve the
  current version as-is until power budget is understood.
- **No new flash, motor movement, HA action or config edit** was
  performed by the assistant to log this snapshot.


## SWBuildID=42.0-52 read confirmed, but Zigbee2MQTT UI still 47 fields

**User confirmation (2026-12-06):** the device reports **`42.0-52`**
when SWBuildID was requested, but the Zigbee2MQTT device exposes UI
still says **"47 power/UART/PPI/session/command fields in 10 Zigbee
batches"** (not 51 / 11 batches) and does not display
`ppi_armed`, `ppi_orphan_recoveries`, `timer_sample_ms`,
`uarte_enabled_ms`.

- From firmware source `src/main.c` line 413: ZCL Basic `0x4000`
  is `42.0-52` and all four `0xF19B..0xF19E` attributes
  are declared at lines 725..728.
- From the **intended** v42.0-52 external converter:
  `powerRecoverySupported(device)` at lines 323..325 requires
  `/^42\\.0-(\\d+)$/` matching **`device.softwareBuildID`**
  with suffix `>=51`, otherwise intentionally generates 47-field
  UI. A manual read of ZCL SWBuildID alone does **not guarantee**
  the converter's cached per-device `softwareBuildID` field has
  been updated.
- Alternative possible explanation: the live Zigbee2MQTT instance
  is still using an older converter, or its device `exposes`
  UI has not refreshed since replacing the file. The 47-field
  description appears in the latest converter too, so **description
  alone does not distinguish an old file from cached metadata**.
- Investigate with **device re-interview** after firmware upgrade,
  inspect `zigbee2mqtt/bridge/devices` entry for this exact
  IEEE address and its stored `software_build_id` /
  `softwareBuildID`, verify the **loaded code** via
  `zigbee2mqtt/bridge/converters` or Settings → Dev console →
  External converters; restart Zigbee2MQTT after replacing file
  if necessary. **Do not delete/re-pair device or reflash firmware**.
- The current pasted counters are **not a new endurance event**:
  SAADC raw VDDH **3700mV unchanged**, corrected #1 estimate
  ~3715mV; SAADC sample count **196→198** and last sample uptime
  **117,030,577→118,230,583ms** (+20m0.006s); nRF regulated
  VDD **3321→3324mV** (+3mV); Tuya 582 OK / 0 rejected;
  RX framing errors 5; PPI fallback 2; 5 completed sessions,
  7 TX OK, 0 watchdog, 0 UART hardware errors, 0 timeouts;
  UI position 20%, Battery 90%. LQI 149→123; RF LQI
  fluctuation alone does not indicate fault.

**No repository converter modification or actual Zigbee2MQTT
reconfiguration was performed** in this diagnostic note.

## v42.0-52 converter verified: all 51 power/UART/PPI diagnostics shown

**User supplied current Zigbee2MQTT UI snapshot:** The device
**"Штора Илья правая"**, IEEE `0xf4ce36a8b9d45ab0`, confirmed
Basic SWBuildID/Firmware ID `42.0-52`, now exposes **51 diagnostic
fields across 11 Zigbee read batches**. This demonstrates that the
previous 47-field converter/stale metadata issue is **resolved**.
No new firmware flash was necessary.

### Four newly visible firmware diagnostic fields

| Attribute | Zigbee ID | Reported value |
|---|---:|---:|
| `ppi_armed` | `0xF19B` | **1** (software route armed, not direct hardware CHEN register) |
| `ppi_orphan_recoveries` | `0xF19C` | **0** |
| `timer_sample_ms` | `0xF19D` | **231 ms** cumulative (software TIMER3 sampling only) |
| `uarte_enabled_ms` | `0xF19E` | **185,584 ms** cumulative (UARTE0 enabled including hybrid + full RX) |

Current sample uptime `saadc_last_ms = 119,430,589 ms` =
**33h 10m 30.589s** since device boot (ADC sample epoch).
As an *approximate time ratio only*,
`185584 / 119430589 = 0.00155397` =
**0.1554%** of elapsed uptime recorded as UARTE0 enabled.
`231 / 119430589 ≈ 0.000193%` elapsed time spent in
software sampling. These are **not direct power/current metrics**,
and do not include other peripherals, Zigbee radio work, MCU motor
electronics, or an exact HFCLK-on interval. The timer field
is coarse because it accumulates `k_uptime_get_32`-based
millisecond differences for short samples.

Review of v42.0-52 source `src/p3_soft_uart.c`:
`p3_soft_uart_ppi_orphan_recoveries()` reads an incrementing
counter for GPIO listener restore or unowned TIMER3 compare
recovery; value 0 means no such recorded recoveries.
`p3_soft_uart_ppi_armed()` reports the internally tracked
PPI arm state. Cumulative `timer_sample_ms` is based on
TIMER3 sample start/stop tracking, while `uarte_enabled_ms`
is time elapsed with `uart_prepared`. These support that full
UARTE0 receive is not continuously left enabled, but are
**insufficient to infer total idle battery current**.

### Changes from previous snapshot (same reboot epoch)

| Metric | Prior | Current | Delta |
|---|---:|---:|---:|
| SAADC last uptime | 118,230,583 ms | 119,430,589 ms | +1,200,006 ms = **20m 0.006s** |
| SAADC samples | 198 | **200** | +2 |
| Raw SAADC VDDH | 3700 mV | **3700 mV** | unchanged |
| **#1 offline HW-954 input** | ~3715 mV | **~3715 mV** | unchanged |
| Displayed #3 calibration, NOT valid for #1 | 3798 mV | **3798 mV** | unchanged |
| nRF regulated VDD | 3324 mV | **3320 mV** | -4 mV |
| Cover position / Battery display | 20% / 90% | **20% / 90%** | unchanged |
| Tuya frames OK / rejected | 582 / 0 | **582 / 0** | unchanged |
| RX software framing errors | 5 | **5** | unchanged |
| PPI starts / fallbacks / late IRQs | 208 / 2 / 0 | **208 / 2 / 0** | unchanged |
| Hardware RX enters / exits / active | 5 / 5 / 0 | **5 / 5 / 0** | unchanged |
| RX sessions total / watchdog | 5 / 0 | **5 / 0** | unchanged |
| Commands TX OK / position reported | 7 / 5 | **7 / 5** | unchanged |
| Command timeouts | 0 | **0** | unchanged |
| LQI | 123 | **142** | variable |

**Assessment:** Correctly exposing 51 fields after converter update
addresses software observability; PPI is armed and orphan recovery
count 0, with stable idle-time UART metrics. No new errors or
motor commands are recorded. The existing five soft-UART framing
errors and two PPI fallbacks remain historical and need later
monitoring. Battery drain conclusions are **unchanged** without
precise steady-state power measurement. Do not mix #1 data
with test blind #3 (still v42.0-50). No device/firmware
action taken as part of this logging.
