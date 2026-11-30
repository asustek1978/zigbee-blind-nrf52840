/*
 * SPDX-License-Identifier: MIT
 *
 * P3 Zigbee Window Covering prototype — sleepy End Device.
 * Experimental v42.0-36: independent UARTE1 motor TX is enabled for
 * explicit Zigbee commands, while UARTE0/TIMER3 low-power RX remains.
 * Bootloader/SoftDevice map is not verified for other hardware.
 */
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/pm/device.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>
#include <zephyr/settings/settings.h>
#include <string.h>

#include "tuya_uart.h"
#include "tuya_frame.h"
#include "p3_soft_uart.h"
#include "p3_session_diag.h"
#include "p3_power_diag.h"

/* Select HA Window Covering device definition before ZBOSS header import. */
#define ZB_HA_DEFINE_DEVICE_WINDOW_COVERING
#include <zboss_api.h>
#include <zboss_api_zcl.h>
#include <zboss_api_addons.h>
#include <zb_nrf_platform.h>
#include <zigbee/zigbee_app_utils.h>
#include <zigbee/zigbee_error_handler.h>

#include "p3_rx_idle_policy.h"

#define BLIND_ENDPOINT 10
#define BLIND_REPORT_RECORDS 8
/* v42.0-52 bench: 6s long poll for lower radio duty. Parent indirect
 * message retention and STOP latency MUST be checked on actual Zigbee.
 * Sleepy End Device remains enabled; fast-poll policy is untouched.
 */
#define P3_ZIGBEE_POLL_INTERVAL_MS 6000U

/* LocalDIY read-only Basic-cluster diagnostics. Standard lift/battery
 * reporting remains disabled until the physical motor semantics are proven.
 * These private attribute IDs are accessed without a manufacturer header.
 */
#define P3_DIAG_RX_BYTES 0xF100U
#define P3_DIAG_VALID_FRAMES 0xF101U
#define P3_DIAG_REJECTED 0xF102U
#define P3_DIAG_DROPPED 0xF103U
#define P3_DIAG_REPORTS 0xF104U
#define P3_DIAG_LAST_COMMAND 0xF105U
#define P3_DIAG_LAST_FORMAT 0xF106U
#define P3_DIAG_DP1 0xF107U
#define P3_DIAG_DP3 0xF108U
#define P3_DIAG_DP13 0xF109U
#define P3_DIAG_RX_READY 0xF10AU
#define P3_DIAG_STARTUP_SENT 0xF10BU
#define P3_DIAG_STARTUP_DONE 0xF10CU
#define P3_CAL_COMMAND 0xF10DU
#define P3_CAL_BOTTOM 0xF10EU
#define P3_CAL_TOP 0xF10FU
#define P3_CAL_VALID 0xF110U
#define P3_HW_CAL_COMMAND 0xF111U /* 1 reset, 2 start, 3 finish */
#define P3_HW_CAL_PHASE 0xF112U /* 0 idle, 1 reset, 2 training */
#define P3_DIAG_TX_FRAMES 0xF113U
#define P3_DIAG_QUEUE_TO_TX_MS 0xF114U
#define P3_DIAG_UART_TX_MS 0xF115U
#define P3_DIAG_RX_AFTER_TX_MS 0xF116U
#define P3_ZB_COMMANDS 0xF117U
#define P3_ZB_CALLBACK_TO_TX_MS 0xF118U
#define P3_BUTTON_PRESS_COUNT 0xF119U
#define P3_BUTTON_LAST_EVENT 0xF11AU
#define P3_LOCAL_FINISH_PRESSES 0xF11BU
#define P3_LOCAL_FINISH_QUEUED 0xF11CU
#define P3_LOCAL_FINISH_TX 0xF11DU
#define P3_LOCAL_FINISH_TX_DELAY_MS 0xF11EU
#define P3_UART_INIT_RC 0xF11FU
#define P3_UART_DEINIT_RC 0xF120U
#define P3_UART_TEST_PHASE 0xF121U
#define P3_UART_RESUME_RC 0xF122U
#define P3_UART_SUSPEND2_RC 0xF123U
#define P3_UART_RX_RC 0xF124U
#define P3_UART_RX_BYTE 0xF125U
#define P3_UART_RX_ATTEMPTS 0xF126U
#define P3_UART_RX_WAIT_MS 0xF127U
#define P3_STRESS_CYCLES 0xF128U
#define P3_STRESS_OK 0xF129U
#define P3_STRESS_FAILED 0xF12AU
#define P3_STRESS_TX_BYTES 0xF12BU
#define P3_STRESS_RX_BYTES 0xF12CU
#define P3_STRESS_MISMATCH 0xF12DU
#define P3_STRESS_RX_TIMEOUT 0xF12EU
#define P3_STRESS_RESUME_ERR 0xF12FU
#define P3_STRESS_SUSPEND_ERR 0xF130U
#define P3_STRESS_MAX_RX_MS 0xF131U
#define P3_STRESS_ELAPSED_S 0xF132U
#define P3_TUYA_FRAMES_OK 0xF133U
#define P3_TUYA_FRAMES_REJECTED 0xF134U
#define P3_RX_EDGE_COUNT 0xF135U
#define P3_RX_WAKE_COUNT 0xF136U
#define P3_RX_HEADER_COUNT 0xF137U
#define P3_RX_ERROR_COUNT 0xF138U
#define P3_RX_FIRST4 0xF139U
#define P3_RX_NEXT4 0xF13AU
#define P3_RX_LAST_ERROR 0xF13BU
/* v42.0-39: dedicated, read-only RX failure breakdown.
 * Previously rx_error_count combined these independent sources.
 */
#define P3_RX_FRAMING_ERRORS 0xF13CU
#define P3_RX_RING_OVERFLOWS 0xF13DU
#define P3_RX_SOFTWARE_STARTS 0xF13EU
#define P3_RX_SOFTWARE_NONHEADER 0xF13FU
#define P3_UART_LAST_ERRORSRC 0xF140U
/* v42.0-40: passive source/timestamp classification for software STOP faults.
 * Times use k_uptime_get_32() (ms since boot), not microsecond UART timing.
 * MCU DP1 state: 0 or 2 = reported movement, 1 = reported stop, 3 = unknown.
 */
#define P3_RX_GPIO_START_EVENTS 0xF141U
#define P3_RX_LAST_GPIO_START_MS 0xF142U
#define P3_RX_BAD_STOP_GPIO 0xF143U
#define P3_RX_BAD_STOP_CHAINED 0xF144U
#define P3_RX_BAD_STOP_REPORTED_IDLE 0xF145U
#define P3_RX_BAD_STOP_REPORTED_MOVING 0xF146U
#define P3_RX_BAD_STOP_MOTION_UNKNOWN 0xF147U
#define P3_RX_LAST_BAD_STOP_MS 0xF148U
#define P3_RX_LAST_BAD_STOP_BYTE 0xF149U
#define P3_RX_REPORTED_MOTION 0xF14AU
#define P3_RX_GPIO_STARTS_REPORTED_IDLE 0xF14BU
#define P3_RX_GPIO_STARTS_REPORTED_MOVING 0xF14CU
#define P3_RX_GPIO_STARTS_MOTION_UNKNOWN 0xF14DU
/* v42.0-41: read-only diagnosis of software, DMA handoff and UARTE faults. */
#define P3_RX_BAD_STOP_GPIO_LAST_MS 0xF14EU
#define P3_RX_BAD_STOP_CHAINED_LAST_MS 0xF14FU
#define P3_RX_HANDOFF_UNPREPARED 0xF150U
#define P3_RX_HANDOFF_RXTO_TIMEOUT 0xF151U
#define P3_RX_HANDOFF_AMOUNT_OVERSIZE 0xF152U
#define P3_RX_HANDOFF_NO_RXSTARTED 0xF153U
#define P3_RX_HANDOFF_ZERO_AMOUNT 0xF154U
#define P3_RX_HANDOFF_LAST_MS 0xF155U
#define P3_RX_HANDOFF_LAST_REASON 0xF156U
#define P3_RX_HW_FRAMING_EVENTS 0xF157U
#define P3_RX_HW_OVERRUN_EVENTS 0xF158U
#define P3_RX_HW_BREAK_EVENTS 0xF159U
#define P3_RX_HW_PARITY_EVENTS 0xF15AU
#define P3_RX_HW_LAST_MS 0xF15BU
#define P3_RX_HW_LAST_AMOUNT 0xF15CU
/* v42.0-42: hardware-UART-during-motion experiment (volatile, read-only). */
#define P3_HW_DIRECT_ACTIVE 0xF15DU
#define P3_HW_DIRECT_ENTERS 0xF15EU
#define P3_HW_DIRECT_EXITS 0xF15FU
#define P3_HW_DIRECT_BYTES 0xF160U
#define P3_HW_DIRECT_RESTARTS 0xF161U
#define P3_HW_DIRECT_MAX_TIMEOUTS 0xF162U
#define P3_HW_DIRECT_PREARM_TIMEOUTS 0xF163U
#define P3_HW_DIRECT_LAST_SWITCH_MS 0xF164U
#define P3_HW_DIRECT_HW_ERRORS 0xF165U
#define P3_HW_DIRECT_EMPTY_DMA 0xF166U
#define P3_HW_DIRECT_RXTO_TIMEOUTS 0xF167U
/* v42.0-43: non-renewable session anchor and MCU motion report lockout. */
#define P3_HW_DIRECT_SESSION_START_MS 0xF168U
#define P3_HW_DIRECT_MOTION_LOCKOUT 0xF169U
/* v42.0-44: supply rails (NOT verified battery), passive idle RX diagnostics */
#define P3_SAADC_VDDH_MV 0xF16AU
#define P3_SAADC_VDD_MV 0xF16BU
#define P3_SAADC_VALID_MASK 0xF16CU
#define P3_SAADC_SAMPLES 0xF16DU
#define P3_SAADC_LAST_MS 0xF16EU
#define P3_SAADC_LAST_ERROR 0xF16FU
#define P3_RX_IDLE_FAULT_EPISODES 0xF170U
#define P3_RX_BAD_STOP_POST_EXIT_30S 0xF171U
#define P3_RX_BAD_STOP_LATE_OR_NO_EXIT 0xF172U
#define P3_RX_LAST_BAD_STOP_GPIO_AGE_MS 0xF173U
#define P3_HW_DIRECT_LAST_EXIT_MS 0xF174U
/* v42.0-45: one position-evidenced physical movement wake per STOP/command */
#define P3_POSITION_WAKE_COUNT 0xF175U
#define P3_POSITION_WAKE_SUPPRESSED 0xF176U
#define P3_POSITION_WAKE_LAST_MS 0xF177U
#define P3_POSITION_WAKE_LATCHED 0xF178U
/* v42.0-46: passive per-command outcome counters; NEVER motor acknowledgements. */
#define P3_CMD_QUEUED 0xF179U
#define P3_CMD_TX_OK 0xF17AU
#define P3_CMD_TX_FAILED 0xF17BU
#define P3_CMD_MCU_REPORT 0xF17CU
#define P3_CMD_POSITION_REPORTED 0xF17DU
#define P3_CMD_STOP_REPORTED 0xF17EU
#define P3_CMD_TIMEOUT_NO_REPORT 0xF17FU
#define P3_CMD_TIMEOUT_NO_TARGET 0xF180U
#define P3_CMD_SUPERSEDED 0xF181U
#define P3_CMD_PENDING 0xF182U
#define P3_CMD_LAST_KIND 0xF183U
#define P3_CMD_LAST_TARGET 0xF184U
#define P3_CMD_LAST_RESULT 0xF185U
#define P3_CMD_LAST_REPORT_DELAY_MS 0xF186U
#define P3_PPI_ENABLED 0xF187U
#define P3_PPI_STARTS 0xF188U
#define P3_PPI_FALLBACKS 0xF189U
#define P3_PPI_LATE_IRQS 0xF18AU
/* v42.0-48: immutable per-session RX snapshot plus cumulative exit outcomes. */
#define P3_SESSION_LAST_ID 0xF18BU
#define P3_SESSION_LAST_BYTES 0xF18CU
#define P3_SESSION_LAST_FRAMES 0xF18DU
#define P3_SESSION_LAST_STOP 0xF18EU
#define P3_SESSION_LAST_GOAL 0xF18FU
#define P3_SESSION_LAST_TARGET 0xF190U
#define P3_SESSION_LAST_DP3 0xF191U
#define P3_SESSION_LAST_SILENCE_MS 0xF192U
#define P3_SESSION_LAST_REASON 0xF193U
#define P3_SESSION_ACTIVE_ID 0xF194U
#define P3_SESSION_TOTAL 0xF195U
#define P3_SESSION_STOP_EXITS 0xF196U
#define P3_SESSION_WATCHDOG_EXITS 0xF197U
#define P3_SESSION_WATCHDOG_GOAL_NO_STOP 0xF198U
#define P3_SESSION_GOAL_SILENCE_EXITS 0xF199U
/* v42.0-50: software-only input-rail estimate from SAADC VDDH; NOT BAT+. */
#define P3_SAADC_VDDH_CALIBRATED_MV 0xF19AU
#define P3_PPI_ARMED 0xF19BU
#define P3_PPI_ORPHAN_RECOVERIES 0xF19CU
#define P3_TIMER_SAMPLE_MS 0xF19DU
#define P3_UARTE_ENABLED_MS 0xF19EU

LOG_MODULE_REGISTER(zigbee_blind, LOG_LEVEL_INF);

struct blind_device_context {
    zb_zcl_basic_attrs_t basic_attr;
    zb_zcl_identify_attrs_t identify_attr;
    zb_zcl_groups_attrs_t groups_attr;
    zb_zcl_scenes_attrs_t scenes_attr;

    zb_uint8_t covering_type;
    zb_uint8_t covering_config_status;
    zb_uint8_t position_lift_pct;
    zb_uint8_t position_tilt_pct;
    zb_uint16_t open_limit_lift;
    zb_uint16_t closed_limit_lift;
    zb_uint16_t open_limit_tilt;
    zb_uint16_t closed_limit_tilt;
    zb_uint8_t covering_mode;

    zb_uint8_t battery_voltage;       /* 0xFF: unknown, no ADC measurement */
    zb_uint8_t battery_remaining_half;/* 0xFF: unknown, ZCL unit 0.5% */

    /* Raw, volatile UART receiver diagnostics (Basic 0xF100..0xF10A). */
    zb_uint32_t diag_rx_bytes;
    zb_uint32_t diag_tx_frames;
    zb_uint32_t diag_zigbee_commands;
    zb_uint32_t diag_button_press_count;
    zb_uint8_t diag_button_last_event;
    zb_uint32_t diag_local_finish_presses;
    zb_uint32_t diag_local_finish_queued;
    zb_uint32_t diag_local_finish_tx;
    zb_uint32_t diag_local_finish_tx_delay_ms;
    zb_uint32_t diag_zigbee_to_tx_ms;
    zb_uint32_t diag_queue_to_tx_ms;
    zb_uint32_t diag_uart_tx_ms;
    zb_uint32_t uart_init_rc;
    zb_uint32_t uart_deinit_rc;
    zb_uint32_t uart_resume_rc;
    zb_uint32_t uart_suspend2_rc;
    zb_uint32_t uart_rx_rc;
    zb_uint8_t uart_rx_byte;
    zb_uint32_t uart_rx_attempts;
    zb_uint32_t uart_rx_wait_ms;
    zb_uint32_t stress_cycles;
    zb_uint32_t stress_ok;
    zb_uint32_t stress_failed;
    zb_uint32_t stress_tx_bytes;
    zb_uint32_t stress_rx_bytes;
    zb_uint32_t stress_mismatch;
    zb_uint32_t stress_rx_timeout;
    zb_uint32_t stress_resume_err;
    zb_uint32_t stress_suspend_err;
    zb_uint32_t stress_max_rx_ms;
    zb_uint32_t stress_elapsed_s;
    zb_uint32_t tuya_frames_ok;
    zb_uint32_t tuya_frames_rejected;
    zb_uint32_t rx_edge_count;
    zb_uint32_t rx_wake_count;
    zb_uint32_t rx_header_count;
    zb_uint32_t rx_error_count;
    zb_uint32_t rx_first4;
    zb_uint32_t rx_next4;
    zb_uint32_t rx_last_error;
    zb_uint32_t rx_framing_errors;
    zb_uint32_t rx_ring_overflows;
    zb_uint32_t rx_software_starts;
    zb_uint32_t rx_software_nonheader;
    zb_uint32_t uart_last_errorsrc;
    zb_uint32_t rx_gpio_start_events;
    zb_uint32_t rx_last_gpio_start_ms;
    zb_uint32_t rx_bad_stop_gpio;
    zb_uint32_t rx_bad_stop_chained;
    zb_uint32_t rx_bad_stop_reported_idle;
    zb_uint32_t rx_bad_stop_reported_moving;
    zb_uint32_t rx_bad_stop_motion_unknown;
    zb_uint32_t rx_last_bad_stop_ms;
    zb_uint32_t rx_last_bad_stop_byte;
    zb_uint32_t rx_reported_motion;
    zb_uint32_t rx_gpio_starts_reported_idle;
    zb_uint32_t rx_gpio_starts_reported_moving;
    zb_uint32_t rx_gpio_starts_motion_unknown;
    zb_uint32_t rx_bad_stop_gpio_last_ms;
    zb_uint32_t rx_bad_stop_chained_last_ms;
    zb_uint32_t rx_handoff_unprepared;
    zb_uint32_t rx_handoff_rxto_timeout;
    zb_uint32_t rx_handoff_amount_oversize;
    zb_uint32_t rx_handoff_no_rxstarted;
    zb_uint32_t rx_handoff_zero_amount;
    zb_uint32_t rx_handoff_last_ms;
    zb_uint32_t rx_handoff_last_reason;
    zb_uint32_t rx_hw_framing_events;
    zb_uint32_t rx_hw_overrun_events;
    zb_uint32_t rx_hw_break_events;
    zb_uint32_t rx_hw_parity_events;
    zb_uint32_t rx_hw_last_ms;
    zb_uint32_t rx_hw_last_amount;
    zb_uint32_t hw_direct_active;
    zb_uint32_t hw_direct_enters;
    zb_uint32_t hw_direct_exits;
    zb_uint32_t hw_direct_bytes;
    zb_uint32_t hw_direct_restarts;
    zb_uint32_t hw_direct_max_timeouts;
    zb_uint32_t hw_direct_prearm_timeouts;
    zb_uint32_t hw_direct_last_switch_ms;
    zb_uint32_t hw_direct_hw_errors;
    zb_uint32_t hw_direct_empty_dma;
    zb_uint32_t hw_direct_rxto_timeouts;
    zb_uint32_t hw_direct_session_start_ms;
    zb_uint32_t hw_direct_motion_lockout;
    zb_uint32_t saadc_vddh_mv;
    zb_uint32_t saadc_vddh_calibrated_mv;
    zb_uint32_t saadc_vdd_mv;
    zb_uint32_t saadc_valid_mask;
    zb_uint32_t saadc_samples;
    zb_uint32_t saadc_last_ms;
    zb_uint32_t saadc_last_error;
    zb_uint32_t rx_idle_fault_episodes;
    zb_uint32_t rx_bad_stop_post_exit_30s;
    zb_uint32_t rx_bad_stop_late_or_no_exit;
    zb_uint32_t rx_last_bad_stop_gpio_age_ms;
    zb_uint32_t hw_direct_last_exit_ms;
    zb_uint32_t position_wake_count;
    zb_uint32_t position_wake_suppressed;
    zb_uint32_t position_wake_last_ms;
    zb_uint32_t position_wake_latched;
    zb_uint32_t cmd_queued;
    zb_uint32_t cmd_tx_ok;
    zb_uint32_t cmd_tx_failed;
    zb_uint32_t cmd_mcu_report;
    zb_uint32_t cmd_position_reported;
    zb_uint32_t cmd_stop_reported;
    zb_uint32_t cmd_timeout_no_report;
    zb_uint32_t cmd_timeout_no_target;
    zb_uint32_t cmd_superseded;
    zb_uint32_t cmd_pending;
    zb_uint32_t cmd_last_kind;
    zb_uint32_t cmd_last_target;
    zb_uint32_t cmd_last_result;
    zb_uint32_t cmd_last_report_delay_ms;
    zb_uint32_t ppi_enabled;
    zb_uint32_t ppi_starts;
    zb_uint32_t ppi_fallbacks;
    zb_uint32_t ppi_late_irqs;
    zb_uint32_t ppi_armed;
    zb_uint32_t ppi_orphan_recoveries;
    zb_uint32_t timer_sample_ms;
    zb_uint32_t uarte_enabled_ms;
    zb_uint32_t session_last_id;
    zb_uint32_t session_last_bytes;
    zb_uint32_t session_last_valid_frames;
    zb_uint32_t session_last_stop;
    zb_uint32_t session_last_goal;
    zb_uint32_t session_last_target;
    zb_uint32_t session_last_dp3;
    zb_uint32_t session_last_silence_ms;
    zb_uint32_t session_last_reason;
    zb_uint32_t session_active_id;
    zb_uint32_t session_total;
    zb_uint32_t session_stop_guard_exits;
    zb_uint32_t session_watchdog_exits;
    zb_uint32_t session_watchdog_goal_no_stop;
    zb_uint32_t session_goal_silence_exits;
    zb_uint8_t uart_test_phase;
    zb_uint32_t diag_rx_after_tx_ms;
    zb_uint32_t diag_valid_frames;
    zb_uint32_t diag_rejected_frames;
    zb_uint32_t diag_dropped_bytes;
    zb_uint32_t diag_accepted_reports;
    zb_uint8_t diag_last_command;
    zb_uint8_t diag_last_format;
    zb_uint8_t diag_dp1_raw;
    zb_uint8_t diag_dp3_raw;
    zb_uint8_t diag_dp13_raw;
    zb_uint8_t diag_rx_ready;
    zb_uint8_t diag_startup_requests_sent;
    zb_uint8_t diag_startup_finished;
    zb_uint8_t cal_command;
    zb_uint8_t cal_bottom;
    zb_uint8_t cal_top;
    zb_uint8_t cal_valid;
    zb_uint8_t hw_cal_command;
    zb_uint8_t hw_cal_phase;
};

static struct blind_device_context blind_ctx;
/* Zigbee strings use a one-byte LENGTH followed by UTF-8 ASCII bytes. */
static zb_uint8_t blind_manufacturer[] = {8, 'L','o','c','a','l','D','I','Y'};
static zb_uint8_t blind_model[] = {11, 'P','3','-','N','R','F','5','2','8','4','0'};
/* ZCL Basic SWBuildID (0x4000), length-prefixed ZCL character string. */
static zb_uint8_t blind_sw_build_id[] = {7, '4', '2', '.', '0', '-', '5', '2'};
static atomic_t zigbee_started;
static atomic_t p3_update_pending;
/* Local button counters must be declared before Zigbee attribute refresh. */
static atomic_t p3_button_press_count;
static atomic_t p3_button_last_event;
static atomic_t p3_local_finish_presses;

/* Software travel endpoints in raw DP3 units, NOT hardware limit programming.
 * mask bit 0 = bottom, bit 1 = top. Minimum span 5%.
 * Without both valid endpoints, fall back to proven build 35 mapping.
 */
struct p3_calibration { zb_uint8_t bottom, top, mask, magic; };
static struct p3_calibration p3_cal;
#define P3_CAL_MAGIC 0x36U
void p3_zcl_schedule_sync(void);
static zb_uint8_t p3_hw_cal_phase;
static atomic_t p3_cal_dirty;
static void p3_cal_save_work_fn(struct k_work *work);
K_WORK_DEFINE(p3_cal_save_work, p3_cal_save_work_fn);

static bool p3_cal_complete(void)
{
    return (p3_cal.mask & 3U) == 3U &&
        ((int)p3_cal.bottom >= (int)p3_cal.top + 5 ||
         (int)p3_cal.top >= (int)p3_cal.bottom + 5);
}

static zb_uint8_t p3_raw_to_zcl(zb_uint8_t raw)
{
    int out;
    if (!p3_cal_complete()) {
        return IS_ENABLED(CONFIG_P3_ZCL_POSITION_INVERT) ? 100U - raw : raw;
    }
    out = ((int)raw - (int)p3_cal.top) * 100 /
        ((int)p3_cal.bottom - (int)p3_cal.top);
    return (zb_uint8_t)CLAMP(out, 0, 100);
}

static zb_uint8_t p3_zcl_to_raw(zb_uint8_t target)
{
    int raw;
    if (!p3_cal_complete()) {
        return IS_ENABLED(CONFIG_P3_ZCL_POSITION_INVERT) ? 100U - target : target;
    }
    raw = (int)p3_cal.top +
        ((int)p3_cal.bottom - (int)p3_cal.top) * (int)target / 100;
    return (zb_uint8_t)CLAMP(raw, 0, 100);
}

/* Do not block the Zigbee callback on flash I/O. */
static void p3_cal_save_work_fn(struct k_work *work)
{
    struct p3_calibration copy;
    int err;
    ARG_UNUSED(work);
    if (!atomic_set(&p3_cal_dirty, 0)) return;
    copy = p3_cal;
    copy.magic = P3_CAL_MAGIC;
    err = settings_save_one("p3/calibration", &copy, sizeof(copy));
    if (err != 0) LOG_ERR("P3 calibration save error %d", err);
}

static void p3_cal_load(void)
{
    struct p3_calibration saved = {0};
    ssize_t n = settings_load_one("p3/calibration", &saved, sizeof(saved));
    if (n == sizeof(saved) && saved.magic == P3_CAL_MAGIC &&
        saved.bottom <= 100U && saved.top <= 100U &&
        !(saved.mask & ~3U)) {
        p3_cal = saved;
    }
}

static bool p3_cal_apply_command(zb_uint8_t command)
{
    struct tuya_motor_state state;
    struct p3_calibration proposed = p3_cal;
    if (command == 3U) {
        memset(&proposed, 0, sizeof(proposed));
    } else if (command == 1U || command == 2U) {
        tuya_uart_get_state(&state);
        if (!state.position_valid || state.position > 100U) return false;
        if (command == 1U) {
            proposed.bottom = state.position;
            proposed.mask |= 1U;
        } else {
            proposed.top = state.position;
            proposed.mask |= 2U;
        }
        if ((proposed.mask & 3U) == 3U &&
            ((int)proposed.bottom < (int)proposed.top + 5 &&
             (int)proposed.top < (int)proposed.bottom + 5)) return false;
    } else return false;
    p3_cal = proposed;
    atomic_set(&p3_cal_dirty, 1);
    k_work_submit(&p3_cal_save_work);
    p3_zcl_schedule_sync();
    return true;
}


/* The programmable BLUE status LED is active-low at nRF52840 P0.15
 * on nice!nano-compatible boards. Do not touch charger LED hardware.
 * Zigbee joined/rejoined => LED off, unjoined => LED on.
 */
static const struct gpio_dt_spec p3_status_led =
    GPIO_DT_SPEC_GET(DT_ALIAS(status_led), gpios);
static bool p3_status_led_ready;



static void set_join_status_led(bool joined)
{
    if (p3_status_led_ready) {
        /* GPIO logical 0 means physically HIGH => LED OFF. */
        int err = gpio_pin_set_dt(&p3_status_led, joined ? 0 : 1);
        if (err != 0) {
            LOG_WRN("P3 status LED write failed: %d", err);
        }
    }
}

ZB_ZCL_START_DECLARE_ATTRIB_LIST_CLUSTER_REVISION(basic_attr_list, ZB_ZCL_BASIC)
ZB_ZCL_SET_ATTR_DESC(ZB_ZCL_ATTR_BASIC_ZCL_VERSION_ID, &blind_ctx.basic_attr.zcl_version)
ZB_ZCL_SET_ATTR_DESC(ZB_ZCL_ATTR_BASIC_POWER_SOURCE_ID, &blind_ctx.basic_attr.power_source)
ZB_ZCL_SET_ATTR_DESC(ZB_ZCL_ATTR_BASIC_MANUFACTURER_NAME_ID, blind_manufacturer)
ZB_ZCL_SET_ATTR_DESC(ZB_ZCL_ATTR_BASIC_MODEL_IDENTIFIER_ID, blind_model)
ZB_ZCL_SET_ATTR_DESC_M(0x4000U, blind_sw_build_id,
    ZB_ZCL_ATTR_TYPE_CHAR_STRING, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_DIAG_RX_BYTES, &blind_ctx.diag_rx_bytes,
    ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_DIAG_VALID_FRAMES, &blind_ctx.diag_valid_frames,
    ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_DIAG_REJECTED, &blind_ctx.diag_rejected_frames,
    ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_DIAG_DROPPED, &blind_ctx.diag_dropped_bytes,
    ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_DIAG_REPORTS, &blind_ctx.diag_accepted_reports,
    ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_DIAG_LAST_COMMAND, &blind_ctx.diag_last_command,
    ZB_ZCL_ATTR_TYPE_U8, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_DIAG_LAST_FORMAT, &blind_ctx.diag_last_format,
    ZB_ZCL_ATTR_TYPE_U8, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_DIAG_DP1, &blind_ctx.diag_dp1_raw,
    ZB_ZCL_ATTR_TYPE_U8, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_DIAG_DP3, &blind_ctx.diag_dp3_raw,
    ZB_ZCL_ATTR_TYPE_U8, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_DIAG_DP13, &blind_ctx.diag_dp13_raw,
    ZB_ZCL_ATTR_TYPE_U8, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_DIAG_RX_READY, &blind_ctx.diag_rx_ready,
    ZB_ZCL_ATTR_TYPE_U8, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_DIAG_STARTUP_SENT, &blind_ctx.diag_startup_requests_sent,
    ZB_ZCL_ATTR_TYPE_U8, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_DIAG_STARTUP_DONE, &blind_ctx.diag_startup_finished,
    ZB_ZCL_ATTR_TYPE_U8, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_CAL_COMMAND, &blind_ctx.cal_command,
    ZB_ZCL_ATTR_TYPE_U8, ZB_ZCL_ATTR_ACCESS_WRITE_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_CAL_BOTTOM, &blind_ctx.cal_bottom,
    ZB_ZCL_ATTR_TYPE_U8, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_CAL_TOP, &blind_ctx.cal_top,
    ZB_ZCL_ATTR_TYPE_U8, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_CAL_VALID, &blind_ctx.cal_valid,
    ZB_ZCL_ATTR_TYPE_U8, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_HW_CAL_COMMAND, &blind_ctx.hw_cal_command,
    ZB_ZCL_ATTR_TYPE_U8, ZB_ZCL_ATTR_ACCESS_WRITE_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_HW_CAL_PHASE, &blind_ctx.hw_cal_phase,
    ZB_ZCL_ATTR_TYPE_U8, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_DIAG_TX_FRAMES, &blind_ctx.diag_tx_frames,
    ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_DIAG_QUEUE_TO_TX_MS, &blind_ctx.diag_queue_to_tx_ms,
    ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_DIAG_UART_TX_MS, &blind_ctx.diag_uart_tx_ms,
    ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_DIAG_RX_AFTER_TX_MS, &blind_ctx.diag_rx_after_tx_ms,
    ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_ZB_COMMANDS, &blind_ctx.diag_zigbee_commands,
    ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_ZB_CALLBACK_TO_TX_MS, &blind_ctx.diag_zigbee_to_tx_ms,
    ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_BUTTON_PRESS_COUNT, &blind_ctx.diag_button_press_count,
    ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_BUTTON_LAST_EVENT, &blind_ctx.diag_button_last_event,
    ZB_ZCL_ATTR_TYPE_U8, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_LOCAL_FINISH_PRESSES, &blind_ctx.diag_local_finish_presses, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_LOCAL_FINISH_QUEUED, &blind_ctx.diag_local_finish_queued, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_LOCAL_FINISH_TX, &blind_ctx.diag_local_finish_tx, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_LOCAL_FINISH_TX_DELAY_MS, &blind_ctx.diag_local_finish_tx_delay_ms, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_UART_INIT_RC, &blind_ctx.uart_init_rc, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_UART_DEINIT_RC, &blind_ctx.uart_deinit_rc, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_UART_TEST_PHASE, &blind_ctx.uart_test_phase, ZB_ZCL_ATTR_TYPE_U8, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_UART_RESUME_RC, &blind_ctx.uart_resume_rc, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_UART_SUSPEND2_RC, &blind_ctx.uart_suspend2_rc, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_UART_RX_RC, &blind_ctx.uart_rx_rc, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_UART_RX_BYTE, &blind_ctx.uart_rx_byte, ZB_ZCL_ATTR_TYPE_U8, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_UART_RX_ATTEMPTS, &blind_ctx.uart_rx_attempts, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_UART_RX_WAIT_MS, &blind_ctx.uart_rx_wait_ms, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_STRESS_CYCLES, &blind_ctx.stress_cycles, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_STRESS_OK, &blind_ctx.stress_ok, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_STRESS_FAILED, &blind_ctx.stress_failed, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_STRESS_TX_BYTES, &blind_ctx.stress_tx_bytes, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_STRESS_RX_BYTES, &blind_ctx.stress_rx_bytes, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_STRESS_MISMATCH, &blind_ctx.stress_mismatch, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_STRESS_RX_TIMEOUT, &blind_ctx.stress_rx_timeout, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_STRESS_RESUME_ERR, &blind_ctx.stress_resume_err, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_STRESS_SUSPEND_ERR, &blind_ctx.stress_suspend_err, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_STRESS_MAX_RX_MS, &blind_ctx.stress_max_rx_ms, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_STRESS_ELAPSED_S, &blind_ctx.stress_elapsed_s, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_TUYA_FRAMES_OK, &blind_ctx.tuya_frames_ok, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_TUYA_FRAMES_REJECTED, &blind_ctx.tuya_frames_rejected, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_EDGE_COUNT, &blind_ctx.rx_edge_count, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_WAKE_COUNT, &blind_ctx.rx_wake_count, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_HEADER_COUNT, &blind_ctx.rx_header_count, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_ERROR_COUNT, &blind_ctx.rx_error_count, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_FIRST4, &blind_ctx.rx_first4, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_NEXT4, &blind_ctx.rx_next4, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_LAST_ERROR, &blind_ctx.rx_last_error, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_FRAMING_ERRORS, &blind_ctx.rx_framing_errors, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_RING_OVERFLOWS, &blind_ctx.rx_ring_overflows, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_SOFTWARE_STARTS, &blind_ctx.rx_software_starts, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_SOFTWARE_NONHEADER, &blind_ctx.rx_software_nonheader, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_UART_LAST_ERRORSRC, &blind_ctx.uart_last_errorsrc, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_GPIO_START_EVENTS, &blind_ctx.rx_gpio_start_events, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_LAST_GPIO_START_MS, &blind_ctx.rx_last_gpio_start_ms, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_BAD_STOP_GPIO, &blind_ctx.rx_bad_stop_gpio, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_BAD_STOP_CHAINED, &blind_ctx.rx_bad_stop_chained, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_BAD_STOP_REPORTED_IDLE, &blind_ctx.rx_bad_stop_reported_idle, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_BAD_STOP_REPORTED_MOVING, &blind_ctx.rx_bad_stop_reported_moving, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_BAD_STOP_MOTION_UNKNOWN, &blind_ctx.rx_bad_stop_motion_unknown, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_LAST_BAD_STOP_MS, &blind_ctx.rx_last_bad_stop_ms, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_LAST_BAD_STOP_BYTE, &blind_ctx.rx_last_bad_stop_byte, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_REPORTED_MOTION, &blind_ctx.rx_reported_motion, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_GPIO_STARTS_REPORTED_IDLE, &blind_ctx.rx_gpio_starts_reported_idle, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_GPIO_STARTS_REPORTED_MOVING, &blind_ctx.rx_gpio_starts_reported_moving, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_GPIO_STARTS_MOTION_UNKNOWN, &blind_ctx.rx_gpio_starts_motion_unknown, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_BAD_STOP_GPIO_LAST_MS, &blind_ctx.rx_bad_stop_gpio_last_ms, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_BAD_STOP_CHAINED_LAST_MS, &blind_ctx.rx_bad_stop_chained_last_ms, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_HANDOFF_UNPREPARED, &blind_ctx.rx_handoff_unprepared, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_HANDOFF_RXTO_TIMEOUT, &blind_ctx.rx_handoff_rxto_timeout, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_HANDOFF_AMOUNT_OVERSIZE, &blind_ctx.rx_handoff_amount_oversize, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_HANDOFF_NO_RXSTARTED, &blind_ctx.rx_handoff_no_rxstarted, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_HANDOFF_ZERO_AMOUNT, &blind_ctx.rx_handoff_zero_amount, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_HANDOFF_LAST_MS, &blind_ctx.rx_handoff_last_ms, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_HANDOFF_LAST_REASON, &blind_ctx.rx_handoff_last_reason, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_HW_FRAMING_EVENTS, &blind_ctx.rx_hw_framing_events, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_HW_OVERRUN_EVENTS, &blind_ctx.rx_hw_overrun_events, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_HW_BREAK_EVENTS, &blind_ctx.rx_hw_break_events, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_HW_PARITY_EVENTS, &blind_ctx.rx_hw_parity_events, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_HW_LAST_MS, &blind_ctx.rx_hw_last_ms, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_HW_LAST_AMOUNT, &blind_ctx.rx_hw_last_amount, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_HW_DIRECT_ACTIVE, &blind_ctx.hw_direct_active, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_HW_DIRECT_ENTERS, &blind_ctx.hw_direct_enters, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_HW_DIRECT_EXITS, &blind_ctx.hw_direct_exits, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_HW_DIRECT_BYTES, &blind_ctx.hw_direct_bytes, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_HW_DIRECT_RESTARTS, &blind_ctx.hw_direct_restarts, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_HW_DIRECT_MAX_TIMEOUTS, &blind_ctx.hw_direct_max_timeouts, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_HW_DIRECT_PREARM_TIMEOUTS, &blind_ctx.hw_direct_prearm_timeouts, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_HW_DIRECT_LAST_SWITCH_MS, &blind_ctx.hw_direct_last_switch_ms, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_HW_DIRECT_HW_ERRORS, &blind_ctx.hw_direct_hw_errors, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_HW_DIRECT_EMPTY_DMA, &blind_ctx.hw_direct_empty_dma, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_HW_DIRECT_RXTO_TIMEOUTS, &blind_ctx.hw_direct_rxto_timeouts, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_HW_DIRECT_SESSION_START_MS, &blind_ctx.hw_direct_session_start_ms, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_HW_DIRECT_MOTION_LOCKOUT, &blind_ctx.hw_direct_motion_lockout, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_SAADC_VDDH_MV, &blind_ctx.saadc_vddh_mv, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_SAADC_VDD_MV, &blind_ctx.saadc_vdd_mv, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_SAADC_VALID_MASK, &blind_ctx.saadc_valid_mask, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_SAADC_SAMPLES, &blind_ctx.saadc_samples, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_SAADC_LAST_MS, &blind_ctx.saadc_last_ms, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_SAADC_LAST_ERROR, &blind_ctx.saadc_last_error, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_IDLE_FAULT_EPISODES, &blind_ctx.rx_idle_fault_episodes, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_BAD_STOP_POST_EXIT_30S, &blind_ctx.rx_bad_stop_post_exit_30s, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_BAD_STOP_LATE_OR_NO_EXIT, &blind_ctx.rx_bad_stop_late_or_no_exit, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_RX_LAST_BAD_STOP_GPIO_AGE_MS, &blind_ctx.rx_last_bad_stop_gpio_age_ms, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_HW_DIRECT_LAST_EXIT_MS, &blind_ctx.hw_direct_last_exit_ms, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_POSITION_WAKE_COUNT, &blind_ctx.position_wake_count, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_POSITION_WAKE_SUPPRESSED, &blind_ctx.position_wake_suppressed, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_POSITION_WAKE_LAST_MS, &blind_ctx.position_wake_last_ms, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_POSITION_WAKE_LATCHED, &blind_ctx.position_wake_latched, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_CMD_QUEUED, &blind_ctx.cmd_queued, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_CMD_TX_OK, &blind_ctx.cmd_tx_ok, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_CMD_TX_FAILED, &blind_ctx.cmd_tx_failed, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_CMD_MCU_REPORT, &blind_ctx.cmd_mcu_report, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_CMD_POSITION_REPORTED, &blind_ctx.cmd_position_reported, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_CMD_STOP_REPORTED, &blind_ctx.cmd_stop_reported, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_CMD_TIMEOUT_NO_REPORT, &blind_ctx.cmd_timeout_no_report, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_CMD_TIMEOUT_NO_TARGET, &blind_ctx.cmd_timeout_no_target, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_CMD_SUPERSEDED, &blind_ctx.cmd_superseded, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_CMD_PENDING, &blind_ctx.cmd_pending, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_CMD_LAST_KIND, &blind_ctx.cmd_last_kind, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_CMD_LAST_TARGET, &blind_ctx.cmd_last_target, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_CMD_LAST_RESULT, &blind_ctx.cmd_last_result, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_CMD_LAST_REPORT_DELAY_MS, &blind_ctx.cmd_last_report_delay_ms, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_PPI_ENABLED, &blind_ctx.ppi_enabled, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_PPI_STARTS, &blind_ctx.ppi_starts, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_PPI_FALLBACKS, &blind_ctx.ppi_fallbacks, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_PPI_LATE_IRQS, &blind_ctx.ppi_late_irqs, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_SESSION_LAST_ID, &blind_ctx.session_last_id, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_SESSION_LAST_BYTES, &blind_ctx.session_last_bytes, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_SESSION_LAST_FRAMES, &blind_ctx.session_last_valid_frames, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_SESSION_LAST_STOP, &blind_ctx.session_last_stop, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_SESSION_LAST_GOAL, &blind_ctx.session_last_goal, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_SESSION_LAST_TARGET, &blind_ctx.session_last_target, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_SESSION_LAST_DP3, &blind_ctx.session_last_dp3, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_SESSION_LAST_SILENCE_MS, &blind_ctx.session_last_silence_ms, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_SESSION_LAST_REASON, &blind_ctx.session_last_reason, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_SESSION_ACTIVE_ID, &blind_ctx.session_active_id, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_SESSION_TOTAL, &blind_ctx.session_total, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_SESSION_STOP_EXITS, &blind_ctx.session_stop_guard_exits, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_SESSION_WATCHDOG_EXITS, &blind_ctx.session_watchdog_exits, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_SESSION_WATCHDOG_GOAL_NO_STOP, &blind_ctx.session_watchdog_goal_no_stop, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_SESSION_GOAL_SILENCE_EXITS, &blind_ctx.session_goal_silence_exits, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_SAADC_VDDH_CALIBRATED_MV, &blind_ctx.saadc_vddh_calibrated_mv, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_PPI_ARMED, &blind_ctx.ppi_armed, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_PPI_ORPHAN_RECOVERIES, &blind_ctx.ppi_orphan_recoveries, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_TIMER_SAMPLE_MS, &blind_ctx.timer_sample_ms, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(P3_UARTE_ENABLED_MS, &blind_ctx.uarte_enabled_ms, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_FINISH_DECLARE_ATTRIB_LIST;

ZB_ZCL_DECLARE_IDENTIFY_ATTRIB_LIST(
    identify_attr_list,
    &blind_ctx.identify_attr.identify_time);

ZB_ZCL_DECLARE_GROUPS_ATTRIB_LIST(
    groups_attr_list,
    &blind_ctx.groups_attr.name_support);

ZB_ZCL_DECLARE_SCENES_ATTRIB_LIST(
    scenes_attr_list,
    &blind_ctx.scenes_attr.scene_count,
    &blind_ctx.scenes_attr.current_scene,
    &blind_ctx.scenes_attr.current_group,
    &blind_ctx.scenes_attr.scene_valid,
    &blind_ctx.scenes_attr.name_support);

/* Build 36: advertise CURRENT_POSITION_LIFT_PERCENTAGE as reportable.
 * The SDK's generic ZB_ZCL_SET_ATTR_DESC hides the reporting-access flag;
 * explicit access enables coordinator ConfigureReporting -> change reports.
 */
ZB_ZCL_START_DECLARE_ATTRIB_LIST_CLUSTER_REVISION(covering_attr_list, ZB_ZCL_WINDOW_COVERING)
ZB_ZCL_SET_ATTR_DESC(ZB_ZCL_ATTR_WINDOW_COVERING_WINDOW_COVERING_TYPE_ID,
    &blind_ctx.covering_type)
ZB_ZCL_SET_ATTR_DESC(ZB_ZCL_ATTR_WINDOW_COVERING_CONFIG_STATUS_ID,
    &blind_ctx.covering_config_status)
ZB_ZCL_SET_ATTR_DESC_M(
    ZB_ZCL_ATTR_WINDOW_COVERING_CURRENT_POSITION_LIFT_PERCENTAGE_ID,
    &blind_ctx.position_lift_pct, ZB_ZCL_ATTR_TYPE_U8,
    ZB_ZCL_ATTR_ACCESS_READ_ONLY | ZB_ZCL_ATTR_ACCESS_REPORTING)
ZB_ZCL_SET_ATTR_DESC(ZB_ZCL_ATTR_WINDOW_COVERING_CURRENT_POSITION_TILT_PERCENTAGE_ID,
    &blind_ctx.position_tilt_pct)
ZB_ZCL_SET_ATTR_DESC(ZB_ZCL_ATTR_WINDOW_COVERING_INSTALLED_OPEN_LIMIT_LIFT_ID,
    &blind_ctx.open_limit_lift)
ZB_ZCL_SET_ATTR_DESC(ZB_ZCL_ATTR_WINDOW_COVERING_INSTALLED_CLOSED_LIMIT_LIFT_ID,
    &blind_ctx.closed_limit_lift)
ZB_ZCL_SET_ATTR_DESC(ZB_ZCL_ATTR_WINDOW_COVERING_INSTALLED_OPEN_LIMIT_TILT_ID,
    &blind_ctx.open_limit_tilt)
ZB_ZCL_SET_ATTR_DESC(ZB_ZCL_ATTR_WINDOW_COVERING_INSTALLED_CLOSED_LIMIT_TILT_ID,
    &blind_ctx.closed_limit_tilt)
ZB_ZCL_SET_ATTR_DESC(ZB_ZCL_ATTR_WINDOW_COVERING_MODE_ID,
    &blind_ctx.covering_mode)
ZB_ZCL_FINISH_DECLARE_ATTRIB_LIST;

/* Read-only BatteryVoltage is deliberately unavailable (0xff). A voltage
 * was measured with a multimeter once, but that is not an ADC sensor.
 * BatteryRemainingPercentage stays unknown until separately enabled.
 */
ZB_ZCL_START_DECLARE_ATTRIB_LIST_CLUSTER_REVISION(power_config_attr_list,
                                                    ZB_ZCL_POWER_CONFIG)
ZB_ZCL_SET_ATTR_DESC_M(ZB_ZCL_ATTR_POWER_CONFIG_BATTERY_VOLTAGE_ID,
                       &blind_ctx.battery_voltage, ZB_ZCL_ATTR_TYPE_U8,
                       ZB_ZCL_ATTR_ACCESS_READ_ONLY)
ZB_ZCL_SET_ATTR_DESC_M(ZB_ZCL_ATTR_POWER_CONFIG_BATTERY_PERCENTAGE_REMAINING_ID,
                       &blind_ctx.battery_remaining_half, ZB_ZCL_ATTR_TYPE_U8,
                       ZB_ZCL_ATTR_ACCESS_READ_ONLY | ZB_ZCL_ATTR_ACCESS_REPORTING)
ZB_ZCL_FINISH_DECLARE_ATTRIB_LIST;

/* Custom six-server-cluster Window Covering endpoint: the SDK's predefined
 * HA helper has only FIVE clusters and would omit Power Configuration.
 */
zb_zcl_cluster_desc_t blind_cluster_list[] = {
    ZB_ZCL_CLUSTER_DESC(ZB_ZCL_CLUSTER_ID_IDENTIFY,
                        ZB_ZCL_ARRAY_SIZE(identify_attr_list, zb_zcl_attr_t),
                        identify_attr_list, ZB_ZCL_CLUSTER_SERVER_ROLE,
                        ZB_ZCL_MANUF_CODE_INVALID),
    ZB_ZCL_CLUSTER_DESC(ZB_ZCL_CLUSTER_ID_BASIC,
                        ZB_ZCL_ARRAY_SIZE(basic_attr_list, zb_zcl_attr_t),
                        basic_attr_list, ZB_ZCL_CLUSTER_SERVER_ROLE,
                        ZB_ZCL_MANUF_CODE_INVALID),
    ZB_ZCL_CLUSTER_DESC(ZB_ZCL_CLUSTER_ID_WINDOW_COVERING,
                        ZB_ZCL_ARRAY_SIZE(covering_attr_list, zb_zcl_attr_t),
                        covering_attr_list, ZB_ZCL_CLUSTER_SERVER_ROLE,
                        ZB_ZCL_MANUF_CODE_INVALID),
    ZB_ZCL_CLUSTER_DESC(ZB_ZCL_CLUSTER_ID_SCENES,
                        ZB_ZCL_ARRAY_SIZE(scenes_attr_list, zb_zcl_attr_t),
                        scenes_attr_list, ZB_ZCL_CLUSTER_SERVER_ROLE,
                        ZB_ZCL_MANUF_CODE_INVALID),
    ZB_ZCL_CLUSTER_DESC(ZB_ZCL_CLUSTER_ID_GROUPS,
                        ZB_ZCL_ARRAY_SIZE(groups_attr_list, zb_zcl_attr_t),
                        groups_attr_list, ZB_ZCL_CLUSTER_SERVER_ROLE,
                        ZB_ZCL_MANUF_CODE_INVALID),
    ZB_ZCL_CLUSTER_DESC(ZB_ZCL_CLUSTER_ID_POWER_CONFIG,
                        ZB_ZCL_ARRAY_SIZE(power_config_attr_list, zb_zcl_attr_t),
                        power_config_attr_list, ZB_ZCL_CLUSTER_SERVER_ROLE,
                        ZB_ZCL_MANUF_CODE_INVALID)
};

ZB_DECLARE_SIMPLE_DESC(6, 0);
ZB_AF_SIMPLE_DESC_TYPE(6, 0) simple_desc_blind_endpoint = {
    BLIND_ENDPOINT,
    ZB_AF_HA_PROFILE_ID,
    ZB_HA_WINDOW_COVERING_DEVICE_ID,
    ZB_HA_DEVICE_VER_WINDOW_COVERING,
    0,
    6,
    0,
    {
        ZB_ZCL_CLUSTER_ID_BASIC,
        ZB_ZCL_CLUSTER_ID_IDENTIFY,
        ZB_ZCL_CLUSTER_ID_WINDOW_COVERING,
        ZB_ZCL_CLUSTER_ID_SCENES,
        ZB_ZCL_CLUSTER_ID_GROUPS,
        ZB_ZCL_CLUSTER_ID_POWER_CONFIG
    }
};

ZBOSS_DEVICE_DECLARE_REPORTING_CTX(blind_reporting, BLIND_REPORT_RECORDS);
ZB_AF_DECLARE_ENDPOINT_DESC(
    blind_endpoint, BLIND_ENDPOINT, ZB_AF_HA_PROFILE_ID,
    0, NULL,
    ZB_ZCL_ARRAY_SIZE(blind_cluster_list, zb_zcl_cluster_desc_t),
    blind_cluster_list,
    (zb_af_simple_desc_1_1_t *)&simple_desc_blind_endpoint,
    BLIND_REPORT_RECORDS, blind_reporting,
    0, NULL);

ZBOSS_DECLARE_DEVICE_CTX_1_EP(blind_device_ctx, blind_endpoint);

static void initialize_attributes(void)
{
    blind_ctx.basic_attr.zcl_version = ZB_ZCL_VERSION;
    blind_ctx.basic_attr.power_source = ZB_ZCL_BASIC_POWER_SOURCE_BATTERY;
    blind_ctx.identify_attr.identify_time =
        ZB_ZCL_IDENTIFY_IDENTIFY_TIME_DEFAULT_VALUE;

    blind_ctx.covering_type = ZB_ZCL_ATTR_WINDOW_COVERING_TYPE_ROLLERSHADE;
    blind_ctx.covering_config_status = 0; /* Disabled until report and TX qualified */
    blind_ctx.position_lift_pct =
        ZB_ZCL_WINDOW_COVERING_CURRENT_POSITION_LIFT_PERCENTAGE_DEFAULT_VALUE;
    blind_ctx.position_tilt_pct = 0xffU; /* No tilt motor */
    blind_ctx.open_limit_lift =
        ZB_ZCL_WINDOW_COVERING_INSTALLED_OPEN_LIMIT_LIFT_DEFAULT_VALUE;
    blind_ctx.closed_limit_lift =
        ZB_ZCL_WINDOW_COVERING_INSTALLED_CLOSED_LIMIT_LIFT_DEFAULT_VALUE;
    blind_ctx.open_limit_tilt =
        ZB_ZCL_WINDOW_COVERING_INSTALLED_OPEN_LIMIT_TILT_DEFAULT_VALUE;
    blind_ctx.closed_limit_tilt =
        ZB_ZCL_WINDOW_COVERING_INSTALLED_CLOSED_LIMIT_TILT_DEFAULT_VALUE;
    blind_ctx.covering_mode = 0;

    blind_ctx.battery_voltage = 0xffU;
    blind_ctx.battery_remaining_half = 0xffU;
    blind_ctx.diag_last_command = 0xffU;
    blind_ctx.diag_last_format = 0xffU;
    blind_ctx.diag_dp1_raw = 0xffU;
    blind_ctx.diag_dp3_raw = 0xffU;
    blind_ctx.diag_dp13_raw = 0xffU;
    blind_ctx.groups_attr.name_support = 0;
    blind_ctx.scenes_attr.scene_count = 0;
    blind_ctx.scenes_attr.current_scene = 0;
    blind_ctx.scenes_attr.current_group = 0;
    blind_ctx.scenes_attr.scene_valid = ZB_FALSE;
    blind_ctx.scenes_attr.name_support = 0;
}

static void apply_p3_zcl_state(zb_uint8_t dummy)
{
    struct tuya_motor_state state;
    struct tuya_uart_diagnostics diag;
    zb_uint8_t value;

    ARG_UNUSED(dummy);
    atomic_set(&p3_update_pending, 0);
    tuya_uart_get_state(&state);
    tuya_uart_get_diagnostics(&diag);

    /* Attribute storage belongs to ZBOSS; update it only in its context.
     * Every value is read-only and obtainable with standard ZCL Read.
     */
    blind_ctx.diag_rx_bytes = diag.rx_bytes;
    blind_ctx.diag_tx_frames = diag.tx_frames;
    blind_ctx.diag_zigbee_commands = diag.zigbee_commands;
    blind_ctx.cmd_queued = diag.command_monitor.queue_accepted;
    blind_ctx.cmd_tx_ok = diag.command_monitor.tx_success;
    blind_ctx.cmd_tx_failed = diag.command_monitor.tx_failed;
    blind_ctx.cmd_mcu_report = diag.command_monitor.mcu_report_after_tx;
    blind_ctx.cmd_position_reported = diag.command_monitor.position_reached_reported;
    blind_ctx.cmd_stop_reported = diag.command_monitor.stop_reported;
    blind_ctx.cmd_timeout_no_report = diag.command_monitor.timed_out_no_report;
    blind_ctx.cmd_timeout_no_target = diag.command_monitor.timed_out_no_target;
    blind_ctx.cmd_superseded = diag.command_monitor.superseded;
    blind_ctx.cmd_pending = diag.command_monitor.pending ? 1U : 0U;
    blind_ctx.cmd_last_kind = diag.command_monitor.last_kind;
    blind_ctx.cmd_last_target = diag.command_monitor.last_target;
    blind_ctx.cmd_last_result = diag.command_monitor.last_result;
    blind_ctx.cmd_last_report_delay_ms = diag.command_monitor.last_report_delay_ms;
    blind_ctx.diag_button_press_count = (zb_uint32_t)atomic_get(&p3_button_press_count);
    blind_ctx.diag_button_last_event = (zb_uint8_t)atomic_get(&p3_button_last_event);
    blind_ctx.diag_local_finish_presses = (zb_uint32_t)atomic_get(&p3_local_finish_presses);
    blind_ctx.diag_local_finish_queued = diag.local_finish_queued;
    blind_ctx.diag_local_finish_tx = diag.local_finish_transmitted;
    blind_ctx.diag_local_finish_tx_delay_ms = diag.local_finish_queue_to_tx_ms;
    blind_ctx.diag_zigbee_to_tx_ms = diag.last_zigbee_to_tx_ms;
    blind_ctx.diag_queue_to_tx_ms = diag.last_queue_to_tx_ms;
    blind_ctx.diag_uart_tx_ms = diag.last_uart_tx_ms;
    blind_ctx.diag_rx_after_tx_ms = diag.last_rx_after_tx_ms;
    blind_ctx.diag_valid_frames = diag.valid_frames;
    blind_ctx.diag_rejected_frames = diag.rejected_frames;
    blind_ctx.diag_dropped_bytes = diag.dropped_bytes;
    blind_ctx.diag_accepted_reports = state.report_count;
    blind_ctx.diag_last_command = diag.last_command;
    blind_ctx.diag_last_format = diag.last_format;
    blind_ctx.diag_dp1_raw = state.motion_valid ? state.motion : 0xffU;
    blind_ctx.diag_dp3_raw = state.position_valid ? state.position : 0xffU;
    blind_ctx.diag_dp13_raw = state.battery_valid ? state.battery : 0xffU;
    blind_ctx.diag_rx_ready = diag.rx_ready;
    blind_ctx.diag_startup_requests_sent = diag.diag_startup_requests_sent;
    blind_ctx.diag_startup_finished = diag.diag_startup_finished;
    blind_ctx.cal_bottom = (p3_cal.mask & 1U) ? p3_cal.bottom : 0xffU;
    blind_ctx.cal_top = (p3_cal.mask & 2U) ? p3_cal.top : 0xffU;
    blind_ctx.cal_valid = p3_cal_complete() ? 1U : 0U;
    blind_ctx.hw_cal_phase = p3_hw_cal_phase;

    if (IS_ENABLED(CONFIG_P3_ZCL_POSITION_ENABLE) && state.position_valid) {
        value = p3_raw_to_zcl(state.position);
        ZB_ZCL_SET_ATTRIBUTE(BLIND_ENDPOINT, ZB_ZCL_CLUSTER_ID_WINDOW_COVERING,
            ZB_ZCL_CLUSTER_SERVER_ROLE,
            ZB_ZCL_ATTR_WINDOW_COVERING_CURRENT_POSITION_LIFT_PERCENTAGE_ID,
            &value, ZB_FALSE);
    }

    if (IS_ENABLED(CONFIG_P3_ZCL_BATTERY_ENABLE) && state.battery_valid) {
        value = (zb_uint8_t)(state.battery * 2U);
        ZB_ZCL_SET_ATTRIBUTE(BLIND_ENDPOINT, ZB_ZCL_CLUSTER_ID_POWER_CONFIG,
            ZB_ZCL_CLUSTER_SERVER_ROLE,
            ZB_ZCL_ATTR_POWER_CONFIG_BATTERY_PERCENTAGE_REMAINING_ID,
            &value, ZB_FALSE);
    }

    if (IS_ENABLED(CONFIG_P3_UART_TX_ENABLE) &&
        IS_ENABLED(CONFIG_P3_ZCL_POSITION_ENABLE) && state.position_valid) {
        value = ZB_ZCL_ATTR_WINDOW_COVERING_CONFIG_OPERATIONAL |
                ZB_ZCL_ATTR_WINDOW_COVERING_CONFIG_ONLINE;
    } else {
        value = 0;
    }
    ZB_ZCL_SET_ATTRIBUTE(BLIND_ENDPOINT, ZB_ZCL_CLUSTER_ID_WINDOW_COVERING,
        ZB_ZCL_CLUSTER_SERVER_ROLE,
        ZB_ZCL_ATTR_WINDOW_COVERING_CONFIG_STATUS_ID,
        &value, ZB_FALSE);
}

/* From UART RX Zephyr thread: schedule work on ZBOSS context, never call
 * zb_zcl_set_attr_val() directly from the UART thread. Coalesce updates.
 */
void p3_zcl_schedule_sync(void)
{
    if (!atomic_get(&zigbee_started)) {
        return;
    }
    if (atomic_cas(&p3_update_pending, 0, 1)) {
        if (ZB_SCHEDULE_APP_CALLBACK(apply_p3_zcl_state, 0) != RET_OK) {
            atomic_set(&p3_update_pending, 0);
            LOG_WRN("ZBOSS scheduler full; P3 report not submitted");
        }
    }
}

static bool p3_hw_cal_execute(zb_uint8_t command)
{
    if (!IS_ENABLED(CONFIG_P3_HW_CALIBRATION_ENABLE)) return false;
    if (command == 1U) {
        if (!tuya_uart_submit_hw_calibration(command)) return false;
        p3_hw_cal_phase = 1U;
    } else if (command == 2U) {
        if (p3_hw_cal_phase != 1U ||
            !tuya_uart_submit_hw_calibration(command)) return false;
        p3_hw_cal_phase = 2U;
    } else if (command == 3U) {
        if (p3_hw_cal_phase != 2U ||
            !tuya_uart_submit_hw_calibration(command)) return false;
        p3_hw_cal_phase = 0U;
    } else return false;
    p3_zcl_schedule_sync();
    return true;
}

/* Build 41: local motor-limit learning control. The first debounced press
 * during training finishes it immediately; DO NOT wait for multiclick timeout.
 * The GPIO number is a board-specific bench proposal, verify before wiring.
 */
static const struct gpio_dt_spec p3_cal_button =
    GPIO_DT_SPEC_GET(DT_ALIAS(calibration_button), gpios);
static atomic_t p3_cal_button_ready;
/* v42.0-10: GPIO edge wakes the button thread; no 20 ms idle polling. */
K_SEM_DEFINE(p3_button_edge_sem, 0, 1);
static struct gpio_callback p3_button_gpio_cb;

static void p3_button_gpio_isr(const struct device *port,
                               struct gpio_callback *cb, uint32_t pins)
{
    ARG_UNUSED(port);
    ARG_UNUSED(cb);
    ARG_UNUSED(pins);
    k_sem_give(&p3_button_edge_sem);
}


static void p3_button_event(uint8_t event)
{
    atomic_set(&p3_button_last_event, event);
    p3_zcl_schedule_sync();
}

static void p3_cal_button_thread(void *a, void *b, void *c)
{
    bool stable_pressed = false, candidate_pressed = false;
    uint32_t candidate_since = 0U, press_start = 0U, last_release = 0U;
    uint8_t clicks = 0U;
    bool finish_on_press = false;
    bool training_motion_started = false;
    ARG_UNUSED(a); ARG_UNUSED(b); ARG_UNUSED(c);
    /* Initial delay lets the board and input settle before reading. */
    while (!atomic_get(&p3_cal_button_ready)) k_msleep(50);

    for (;;) {
        /* Wait indefinitely when idle. During an active press or click
         * sequence, retain the original 20 ms debounce and timing logic.
         * GPIO edges wake the thread for the first press.
         */
        if (!stable_pressed && !candidate_pressed && clicks == 0U) {
            k_sem_take(&p3_button_edge_sem, K_FOREVER);
        }
        const int read = gpio_pin_get_dt(&p3_cal_button);
        const uint32_t now = k_uptime_get_32();
        if (read < 0) { k_msleep(20); continue; }
        const bool raw_pressed = read > 0;

        if (raw_pressed != candidate_pressed) {
            candidate_pressed = raw_pressed;
            candidate_since = now;
        }
        if (candidate_pressed != stable_pressed &&
            (uint32_t)(now - candidate_since) >= 40U) {
            stable_pressed = candidate_pressed;
            if (stable_pressed) {
                atomic_inc(&p3_button_press_count);
                p3_button_event(1U); /* each electrically debounced press */
                finish_on_press = (p3_hw_cal_phase == 2U);
                press_start = now;
                if (finish_on_press) {
                    clicks = 0U;
                    /* Most time-sensitive action: never wait for multiclick. */
                    /* Bench finding: double-click DP102=0 arms training,
                     * an additional press DP102=1 starts the motor,
                     * then ordinary DP1 STOP stops and stores position.
                     * Never auto-append DP102=1 to STOP.
                     */
                    if (!training_motion_started) {
                        if (tuya_uart_submit_hw_calibration(3U)) {
                            training_motion_started = true;
                            p3_button_event(8U); /* movement-start sequence */
                            LOG_INF("P3 LOCAL training motion trigger DP102=1 queued");
                        } else {
                            p3_button_event(6U);
                        }
                    } else {
                        atomic_inc(&p3_local_finish_presses);
                        if (tuya_uart_submit_local_finish()) {
                        p3_hw_cal_phase = 0U;
                        p3_zcl_schedule_sync();
                        p3_button_event(5U);
                        LOG_INF("P3 LOCAL ordinary DP1 STOP queued");
                        training_motion_started = false;
                        } else {
                            p3_button_event(6U);
                            LOG_ERR("P3 local STOP rejected; disconnect power if moving");
                        }
                    }
                }
            } else {
                if (!finish_on_press) {
                    uint32_t held = now - press_start;
                    if (held >= 5000U) {
                        /* Explicitly allow a new reset from any phase except
                         * live training; pressing during training already
                         * finishes on the first edge. */
                        if (p3_hw_cal_execute(1U)) {
                            training_motion_started = false;
                            p3_button_event(4U);
                            LOG_WRN("P3 LOCAL motor endpoints RESET");
                        } else {
                            p3_button_event(6U);
                        }
                        clicks = 0U;
                    } else if (held >= 40U && held < 800U) {
                        clicks++;
                        last_release = now;
                    }
                }
                finish_on_press = false;
                press_start = 0U;
            }
        }
        if (!stable_pressed && clicks && (uint32_t)(now - last_release) >= 450U) {
            if (clicks == 2U && p3_hw_cal_phase == 1U) {
                if (p3_hw_cal_execute(2U)) {
                    training_motion_started = false;
                    p3_button_event(3U);
                }
                else p3_button_event(6U);
            } else if (clicks == 1U) {
                p3_button_event(2U);
            } else if (clicks == 3U) {
                p3_button_event(7U);
            } else {
                p3_button_event(6U);
            }
            clicks = 0U;
        }
        if (stable_pressed || candidate_pressed || clicks != 0U) {
            k_msleep(20);
        }
    }
}
K_THREAD_DEFINE(p3_button_tid, 1024, p3_cal_button_thread,
                NULL, NULL, NULL, K_PRIO_PREEMPT(9), 0, 500);

/* Initialize local input before Zigbee; absent wiring remains inactive. */
static void p3_cal_button_init(void)
{
    if (!gpio_is_ready_dt(&p3_cal_button)) {
        LOG_ERR("P3 local calibration GPIO controller unavailable");
        return;
    }
    if (gpio_pin_configure_dt(&p3_cal_button, GPIO_INPUT) != 0) {
        LOG_ERR("P3 local calibration GPIO configuration failed");
        return;
    }
    gpio_init_callback(&p3_button_gpio_cb, p3_button_gpio_isr,
                       BIT(p3_cal_button.pin));
    if (gpio_add_callback(p3_cal_button.port, &p3_button_gpio_cb) != 0 ||
        gpio_pin_interrupt_configure_dt(&p3_cal_button,
                                        GPIO_INT_EDGE_BOTH) != 0) {
        LOG_ERR("P3 local calibration GPIO interrupt setup failed");
        return;
    }
    atomic_set(&p3_cal_button_ready, 1);
    LOG_INF("P3 local calibration input active (GPIO edge wake)");
}

static void covering_device_callback(zb_bufid_t bufid)
{
    zb_zcl_device_callback_param_t *param =
        ZB_BUF_GET_PARAM(bufid, zb_zcl_device_callback_param_t);
    enum tuya_motor_action action;
    bool queued = false;

    if (param->endpoint != BLIND_ENDPOINT) {
        return;
    }
    switch (param->device_cb_id) {
    case ZB_ZCL_SET_ATTR_VALUE_CB_ID:
        if (param->cb_param.set_attr_value_param.cluster_id == ZB_ZCL_CLUSTER_ID_BASIC &&
            param->cb_param.set_attr_value_param.attr_id == P3_HW_CAL_COMMAND) {
            param->status = p3_hw_cal_execute(
                param->cb_param.set_attr_value_param.values.data8) ? RET_OK : RET_ERROR;
            return;
        }
        if (param->cb_param.set_attr_value_param.cluster_id == ZB_ZCL_CLUSTER_ID_BASIC &&
            param->cb_param.set_attr_value_param.attr_id == P3_CAL_COMMAND) {
            param->status = p3_cal_apply_command(
                param->cb_param.set_attr_value_param.values.data8) ? RET_OK : RET_ERROR;
        }
        return;
    case ZB_ZCL_WINDOW_COVERING_UP_OPEN_CB_ID:
        action = TUYA_MOTOR_OPEN;
        tuya_uart_mark_zigbee_command();
        queued = tuya_uart_submit_action(action);
        break;
    case ZB_ZCL_WINDOW_COVERING_DOWN_CLOSE_CB_ID:
        action = TUYA_MOTOR_CLOSE;
        tuya_uart_mark_zigbee_command();
        queued = tuya_uart_submit_action(action);
        break;
    case ZB_ZCL_WINDOW_COVERING_STOP_CB_ID:
        action = TUYA_MOTOR_STOP;
        tuya_uart_mark_zigbee_command();
        queued = tuya_uart_submit_action(action);
        break;
    case ZB_ZCL_WINDOW_COVERING_GO_TO_LIFT_PERCENTAGE_CB_ID: {
        /* Build 35: guarded DP2 position test on the experimental P3 only.
         * ZCL position is 0=open, 100=closed. Reverse only when configured.
         * Never set the reported position optimistically: wait for DP3 RX.
         */
        const zb_zcl_go_to_lift_percentage_req_t *req =
            ZB_ZCL_DEVICE_CMD_PARAM_IN_GET(
                bufid, zb_zcl_go_to_lift_percentage_req_t);
        zb_uint8_t percent;

        if (req == NULL || req->percentage_lift_value > 100U ||
            !IS_ENABLED(CONFIG_P3_POSITION_TARGET_ENABLE)) {
            param->status = RET_ERROR;
            return;
        }
        percent = p3_zcl_to_raw(req->percentage_lift_value);
        tuya_uart_mark_zigbee_command();
        queued = tuya_uart_submit_position(percent);
        LOG_INF("P3 position target ZCL=%u DP2=%u queued=%u",
                req->percentage_lift_value, percent, queued);
        break;
    }
    case ZB_ZCL_WINDOW_COVERING_GO_TO_TILT_PERCENTAGE_CB_ID:
        param->status = RET_ERROR; /* P3 is a lift-only blind */
        return;
    default:
        return;
    }

    /* Success means queued into UART, NOT motor movement completed.
     * If disabled, not initialized, or full queue: explicit error.
     */
    param->status = queued ? RET_OK : RET_ERROR;
    if (!queued) {
        LOG_WRN("Window Covering action rejected (RX not ready or TX queue full)");
    }
}

void zboss_signal_handler(zb_bufid_t bufid)
{
    zb_zdo_app_signal_hdr_t *signal_hdr = NULL;
    zb_zdo_app_signal_type_t signal = zb_get_app_signal(bufid, &signal_hdr);
    zb_ret_t signal_status = ZB_GET_APP_SIGNAL_STATUS(bufid);

    /* Keep Nordic's commissioning/rejoin handler intact. */
    ZB_ERROR_CHECK(zigbee_default_signal_handler(bufid));

    if (signal == ZB_BDB_SIGNAL_DEVICE_REBOOT ||
        signal == ZB_BDB_SIGNAL_STEERING) {
        if (signal_status == RET_OK) {
            /* v42.0-37: Zigbee parent buffers incoming commands while
             * this battery End Device sleeps. Poll at 6-second intervals,
             * the minimum ZBOSS long poll; always reapply after rejoin.
             * Once a command arrives, k_msgq_put wakes the UARTE1 TX
             * worker without waiting for an additional UART poll.
             */
            zb_zdo_pim_set_long_poll_interval(P3_ZIGBEE_POLL_INTERVAL_MS);
            set_join_status_led(true);  /* Joined/rejoined: blue LED OFF */
        } else {
            set_join_status_led(false); /* Not joined: show status */
        }
    } else if (signal == ZB_ZDO_SIGNAL_LEAVE &&
               signal_status == RET_OK) {
        set_join_status_led(false);
    }

    if (bufid) {
        zb_buf_free(bufid);
    }
}

int main(void)
{
    LOG_INF("Starting P3 Zigbee Window Covering sleepy End Device");

    /* Do not interfere with USB UF2 bootloader behavior; this runs only
     * after the application starts. If the clone has no compatible LED
     * on P0.15, initialization failure leaves Zigbee operation intact.
     */
    if (gpio_is_ready_dt(&p3_status_led)) {
        int err = gpio_pin_configure_dt(&p3_status_led, GPIO_OUTPUT_ACTIVE);
        if (err == 0) {
            p3_status_led_ready = true;
            set_join_status_led(false);
        } else {
            LOG_WRN("P3 status LED setup failed: %d", err);
        }
    } else {
        LOG_WRN("P3 status LED GPIO unavailable");
    }

    {
        int settings_err = settings_subsys_init();
        if (settings_err == 0) {
            p3_cal_load();
        } else {
            LOG_ERR("P3 calibration settings unavailable: %d", settings_err);
        }
    }
    blind_ctx.uart_init_rc = 0x7FFFFFFFU;
    blind_ctx.uart_deinit_rc = 0x7FFFFFFFU;
    blind_ctx.uart_resume_rc = 0x7FFFFFFFU;
    blind_ctx.uart_suspend2_rc = 0x7FFFFFFFU;
    blind_ctx.uart_rx_rc = 0x7FFFFFFFU;
    blind_ctx.uart_rx_byte = 0U;
    blind_ctx.uart_rx_attempts = 0U;
    blind_ctx.uart_rx_wait_ms = 0U;
    blind_ctx.uart_test_phase = 0U;
    p3_cal_button_init();
    ZB_AF_REGISTER_DEVICE_CTX(&blind_device_ctx);
    initialize_attributes();
    ZB_ZCL_REGISTER_DEVICE_CB(covering_device_callback);

    zb_set_ed_timeout(ED_AGING_TIMEOUT_64MIN);
    zb_set_keepalive_timeout(ZB_MILLISECONDS_TO_BEACON_INTERVAL(30000));
    /* Keep sleepy End Device; use 6s long poll on successful join. */
    zigbee_configure_sleepy_behavior(true);
    LOG_INF("P3 v42.0-52: Zigbee poll 6s, event-driven UART idle");

    zigbee_enable();
    atomic_set(&zigbee_started, 1);
    p3_zcl_schedule_sync();

    LOG_INF("Endpoint %d live; P3 TX=%u, position=%u, battery=%u",
            BLIND_ENDPOINT, IS_ENABLED(CONFIG_P3_UART_TX_ENABLE),
            IS_ENABLED(CONFIG_P3_ZCL_POSITION_ENABLE),
            IS_ENABLED(CONFIG_P3_ZCL_BATTERY_ENABLE));
    /* v42.0-37: start low-power RX immediately, NOT 30 seconds after
     * boot. The v42.0-36 startup delay rejected early Zigbee commands.
     * TIMER3 remains on GPIO wake; UARTE0 sleeps between MCU frames.
     * UARTE1 is armed by the command queue only after RX is ready.
     */
    blind_ctx.uart_test_phase = 1U;
    int rc = p3_soft_uart_start();
    blind_ctx.uart_init_rc = (uint32_t)(int32_t)rc;
    if (rc != 0) { blind_ctx.uart_test_phase = 5U; return 0; }
    tuya_uart_set_rx_ready(true);
    blind_ctx.uart_test_phase = 7U;
    struct tuya_parser parser;
    struct tuya_frame decoded = {0};
    tuya_parser_init(&parser);
    const uint32_t started = k_uptime_get_32();
    uint8_t previous = 0U;
    uint32_t sample_count = 0U;
    uint32_t previous_rejected = 0U;
    uint32_t last_progress = started;
    /* v42.0-37: continuous RX plus independent Zigbee-woken UARTE1 TX. Never stop after
     * 1200 s; UARTE itself is still disabled after every idle burst.
     * Keep the same proven timer->UARTE handoff as v42.0-34.
     */
    while (true) {
        uint8_t received = 0U;
        blind_ctx.uart_rx_attempts++;
        /* GPIO/TIMER byte delivery and command requests give the RX
         * semaphore. In idle, the only scheduled wake is the existing
         * diagnostics deadline (also bounds unowned TIMER3 recovery).
         * p3_soft_uart_read keeps the 3ms service cadence while UARTE is on.
         */
        const uint32_t idle_wait_ms =
            p3_rx_idle_wait_ms(k_uptime_get_32(), last_progress);
        rc = p3_soft_uart_read(&received, K_MSEC(idle_wait_ms));
        if (rc == 1) {
            blind_ctx.stress_rx_bytes++;
            tuya_uart_note_rx_byte();
            blind_ctx.uart_rx_byte = received;
            blind_ctx.uart_rx_rc = 0U;
            if (sample_count < 4U) {
                blind_ctx.rx_first4 |= (uint32_t)received << (sample_count * 8U);
            } else if (sample_count < 8U) {
                blind_ctx.rx_next4 |= (uint32_t)received << ((sample_count - 4U) * 8U);
            }
            if (sample_count < 8U) sample_count++;
            if (previous == 0x55U && received == 0xAAU) {
                blind_ctx.rx_header_count++;
            }
            previous = received;
            if (tuya_parser_feed(&parser, received, &decoded)) {
                blind_ctx.tuya_frames_ok++;
                blind_ctx.diag_valid_frames++;
                p3_session_diag_note_valid_frame();
                blind_ctx.diag_last_command = decoded.command;
                blind_ctx.diag_last_format = decoded.format;
                tuya_uart_accept_report(&decoded);
            }
            if (parser.rejected != previous_rejected) {
                blind_ctx.tuya_frames_rejected += parser.rejected - previous_rejected;
                previous_rejected = parser.rejected;
                tuya_uart_set_rejected_count(parser.rejected);
            }
        } else if (rc == 0) {
            /* No byte: command wake, idle deadline or active RX service. */
        } else {
            blind_ctx.rx_error_count++;
            blind_ctx.rx_last_error = (uint32_t)(int32_t)rc;
            blind_ctx.uart_rx_rc = (uint32_t)(int32_t)rc;
            k_sleep(K_MSEC(1));
        }
        uint32_t now = k_uptime_get_32();
        if (p3_rx_idle_wait_ms(now, last_progress) == 0U) {
            blind_ctx.stress_cycles++;
            blind_ctx.stress_ok++;
            blind_ctx.stress_elapsed_s = (now - started) / 1000U;
            /* v42.0-32: report software UART errors during the test,
             * not only at the end of the 20-minute window.
             */
            /* Same aggregate as v42.0-37, plus individual sources. No
             * locks, UART wakeups, or timing changes in the hot RX loop.
             */
            blind_ctx.rx_framing_errors = p3_soft_uart_framing_errors();
            blind_ctx.rx_ring_overflows = p3_soft_uart_overflows();
            blind_ctx.rx_software_starts = p3_soft_uart_starts();
            blind_ctx.rx_software_nonheader = p3_soft_uart_software_nonheader_bytes();
            blind_ctx.uart_last_errorsrc = p3_soft_uart_last_hw_errorsrc();
            blind_ctx.rx_gpio_start_events = p3_soft_uart_gpio_start_events();
            blind_ctx.rx_last_gpio_start_ms = p3_soft_uart_last_gpio_start_ms();
            blind_ctx.rx_bad_stop_gpio = p3_soft_uart_bad_stop_gpio();
            blind_ctx.rx_bad_stop_chained = p3_soft_uart_bad_stop_chained();
            blind_ctx.rx_bad_stop_reported_idle = p3_soft_uart_bad_stop_reported_idle();
            blind_ctx.rx_bad_stop_reported_moving = p3_soft_uart_bad_stop_reported_moving();
            blind_ctx.rx_bad_stop_motion_unknown = p3_soft_uart_bad_stop_motion_unknown();
            blind_ctx.rx_last_bad_stop_ms = p3_soft_uart_last_bad_stop_ms();
            blind_ctx.rx_last_bad_stop_byte = p3_soft_uart_last_bad_stop_byte();
            blind_ctx.rx_reported_motion = p3_soft_uart_reported_motion();
            blind_ctx.rx_gpio_starts_reported_idle = p3_soft_uart_gpio_starts_reported_idle();
            blind_ctx.rx_gpio_starts_reported_moving = p3_soft_uart_gpio_starts_reported_moving();
            blind_ctx.rx_gpio_starts_motion_unknown = p3_soft_uart_gpio_starts_motion_unknown();
            blind_ctx.rx_bad_stop_gpio_last_ms = p3_soft_uart_bad_stop_gpio_last_ms();
            blind_ctx.rx_bad_stop_chained_last_ms = p3_soft_uart_bad_stop_chained_last_ms();
            blind_ctx.rx_handoff_unprepared = p3_soft_uart_handoff_unprepared();
            blind_ctx.rx_handoff_rxto_timeout = p3_soft_uart_handoff_rxto_timeout();
            blind_ctx.rx_handoff_amount_oversize = p3_soft_uart_handoff_amount_oversize();
            blind_ctx.rx_handoff_no_rxstarted = p3_soft_uart_handoff_no_rxstarted();
            blind_ctx.rx_handoff_zero_amount = p3_soft_uart_handoff_zero_amount();
            blind_ctx.rx_handoff_last_ms = p3_soft_uart_handoff_last_ms();
            blind_ctx.rx_handoff_last_reason = p3_soft_uart_handoff_last_reason();
            blind_ctx.rx_hw_framing_events = p3_soft_uart_hw_framing_events();
            blind_ctx.rx_hw_overrun_events = p3_soft_uart_hw_overrun_events();
            blind_ctx.rx_hw_break_events = p3_soft_uart_hw_break_events();
            blind_ctx.rx_hw_parity_events = p3_soft_uart_hw_parity_events();
            blind_ctx.rx_hw_last_ms = p3_soft_uart_hw_last_ms();
            blind_ctx.rx_hw_last_amount = p3_soft_uart_hw_last_amount();
            blind_ctx.hw_direct_active = p3_soft_uart_hw_direct_active();
            blind_ctx.hw_direct_enters = p3_soft_uart_hw_direct_enters();
            blind_ctx.hw_direct_exits = p3_soft_uart_hw_direct_exits();
            blind_ctx.hw_direct_bytes = p3_soft_uart_hw_direct_bytes();
            blind_ctx.hw_direct_restarts = p3_soft_uart_hw_direct_restarts();
            blind_ctx.hw_direct_max_timeouts = p3_soft_uart_hw_direct_max_timeouts();
            blind_ctx.hw_direct_prearm_timeouts = p3_soft_uart_hw_direct_prearm_timeouts();
            blind_ctx.hw_direct_last_switch_ms = p3_soft_uart_hw_direct_last_switch_ms();
            blind_ctx.hw_direct_hw_errors = p3_soft_uart_hw_direct_hw_errors();
            blind_ctx.hw_direct_empty_dma = p3_soft_uart_hw_direct_empty_dma();
            blind_ctx.hw_direct_rxto_timeouts = p3_soft_uart_hw_direct_rxto_timeouts();
            blind_ctx.hw_direct_session_start_ms = p3_soft_uart_hw_direct_session_start_ms();
            blind_ctx.hw_direct_motion_lockout = p3_soft_uart_hw_direct_motion_lockout();
            blind_ctx.saadc_vddh_mv = p3_power_diag_vddh_mv();
            blind_ctx.saadc_vddh_calibrated_mv = p3_power_diag_vddh_calibrated_mv();
            blind_ctx.saadc_vdd_mv = p3_power_diag_vdd_mv();
            blind_ctx.saadc_valid_mask = p3_power_diag_valid_mask();
            blind_ctx.saadc_samples = p3_power_diag_samples();
            blind_ctx.saadc_last_ms = p3_power_diag_last_ms();
            blind_ctx.saadc_last_error = p3_power_diag_last_error();
            blind_ctx.rx_idle_fault_episodes = p3_soft_uart_idle_fault_episodes();
            blind_ctx.rx_bad_stop_post_exit_30s = p3_soft_uart_bad_stop_post_exit_30s();
            blind_ctx.rx_bad_stop_late_or_no_exit = p3_soft_uart_bad_stop_late_or_no_exit();
            blind_ctx.rx_last_bad_stop_gpio_age_ms = p3_soft_uart_last_bad_stop_gpio_age_ms();
            blind_ctx.hw_direct_last_exit_ms = p3_soft_uart_hw_direct_last_exit_ms();
            blind_ctx.position_wake_count = p3_soft_uart_position_wake_count();
            blind_ctx.position_wake_suppressed = p3_soft_uart_position_wake_suppressed();
            blind_ctx.position_wake_last_ms = p3_soft_uart_position_wake_last_ms();
            blind_ctx.position_wake_latched = p3_soft_uart_position_wake_latched();
            blind_ctx.ppi_enabled = p3_soft_uart_ppi_enabled();
            blind_ctx.ppi_starts = p3_soft_uart_ppi_starts();
            blind_ctx.ppi_fallbacks = p3_soft_uart_ppi_fallbacks();
            blind_ctx.ppi_late_irqs = p3_soft_uart_ppi_late_irqs();
            blind_ctx.ppi_armed = p3_soft_uart_ppi_armed();
            blind_ctx.ppi_orphan_recoveries = p3_soft_uart_ppi_orphan_recoveries();
            blind_ctx.timer_sample_ms = p3_soft_uart_timer_sample_ms();
            blind_ctx.uarte_enabled_ms = p3_soft_uart_uarte_enabled_ms();
            struct p3_session_snapshot session_stats;
            p3_session_diag_get(&session_stats);
            blind_ctx.session_last_id = session_stats.id;
            blind_ctx.session_last_bytes = session_stats.bytes;
            blind_ctx.session_last_valid_frames = session_stats.valid_frames;
            blind_ctx.session_last_stop = session_stats.stop_seen;
            blind_ctx.session_last_goal = session_stats.goal_seen;
            blind_ctx.session_last_target = session_stats.target;
            blind_ctx.session_last_dp3 = session_stats.last_dp3;
            blind_ctx.session_last_silence_ms = session_stats.silence_ms;
            blind_ctx.session_last_reason = session_stats.reason;
            blind_ctx.session_active_id = session_stats.active_id;
            blind_ctx.session_total = session_stats.total_sessions;
            blind_ctx.session_stop_guard_exits = session_stats.stop_guard_exits;
            blind_ctx.session_watchdog_exits = session_stats.watchdog_exits;
            blind_ctx.session_watchdog_goal_no_stop = session_stats.watchdog_goal_no_stop;
            blind_ctx.session_goal_silence_exits = session_stats.goal_silence_exits;
            blind_ctx.rx_error_count = blind_ctx.rx_framing_errors +
                                       blind_ctx.rx_ring_overflows +
                                       p3_soft_uart_hardware_errors() +
                                       p3_soft_uart_handoff_errors();
            blind_ctx.rx_edge_count = p3_soft_uart_uarte_wakes();
            blind_ctx.rx_wake_count = p3_soft_uart_dma_bytes();
            blind_ctx.stress_failed = p3_soft_uart_handoff_errors();
            blind_ctx.stress_resume_err = p3_soft_uart_hardware_errors();
            blind_ctx.rx_last_error = p3_soft_uart_hardware_errors() ? 4U :
                                       (p3_soft_uart_handoff_errors() ? 3U :
                                       (p3_soft_uart_overflows() ? 1U :
                                       (p3_soft_uart_framing_errors() ? 2U : 0U)));
            last_progress = now;
        }
    }
    /* Unreachable in normal operation: passive RX stays running. */
}
