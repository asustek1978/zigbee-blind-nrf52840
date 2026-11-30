/* Host test: deadline math, not on-target IRQ/radio timing. */
#include <assert.h>
#include <stdint.h>
#include "p3_rx_idle_policy.h"
int main(void)
{
    assert(p3_rx_idle_wait_ms(0U, 0U) == 5000U);
    assert(p3_rx_idle_wait_ms(1000U, 0U) == 4000U);
    assert(p3_rx_idle_wait_ms(4999U, 0U) == 1U);
    assert(p3_rx_idle_wait_ms(5000U, 0U) == 0U);
    assert(p3_rx_idle_wait_ms(9000U, 0U) == 0U);
    assert(p3_rx_idle_wait_ms(0U, UINT32_MAX) == 4999U);
    assert(p3_rx_idle_wait_ms(100U, UINT32_MAX - 100U) == 4799U);
    assert(p3_rx_idle_wait_ms(4999U, UINT32_MAX) == 0U);
    return 0;
}
