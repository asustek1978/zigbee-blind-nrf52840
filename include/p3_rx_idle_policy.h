/* SPDX-License-Identifier: MIT */
#pragma once
#include <stdint.h>
/* Wrap-safe elapsed-time arithmetic for intervals below 2^31 ms. */
#define P3_RX_IDLE_DIAG_PERIOD_MS 5000U
static inline uint32_t p3_rx_idle_wait_ms(uint32_t now, uint32_t last_progress)
{
    const uint32_t elapsed = now - last_progress;
    return elapsed >= P3_RX_IDLE_DIAG_PERIOD_MS ? 0U :
        P3_RX_IDLE_DIAG_PERIOD_MS - elapsed;
}
