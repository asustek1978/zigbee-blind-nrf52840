"""Source contract only; real parent buffering and physical RX timing need a bench."""
from pathlib import Path
import unittest
ROOT = Path(__file__).resolve().parents[1]
MAIN = (ROOT / "src/main.c").read_text()
RX = (ROOT / "src/p3_soft_uart.c").read_text()
TX = (ROOT / "src/tuya_uart_hybrid.c").read_text()
POLICY = (ROOT / "include/p3_rx_idle_policy.h").read_text()
class EventRxContract(unittest.TestCase):
    def test_long_poll_and_sleepy_role(self):
        self.assertIn("#define P3_ZIGBEE_POLL_INTERVAL_MS 6000U", MAIN)
        self.assertIn("zb_zdo_pim_set_long_poll_interval(P3_ZIGBEE_POLL_INTERVAL_MS)", MAIN)
        self.assertIn("zigbee_configure_sleepy_behavior(true)", MAIN)
        self.assertIn("zb_set_keepalive_timeout(ZB_MILLISECONDS_TO_BEACON_INTERVAL(30000))", MAIN)
    def test_idle_deadline_without_100ms_loop(self):
        self.assertNotIn("p3_soft_uart_read(&received, K_MSEC(100))", MAIN)
        self.assertIn("p3_rx_idle_wait_ms(k_uptime_get_32(), last_progress)", MAIN)
        self.assertIn("p3_soft_uart_read(&received, K_MSEC(idle_wait_ms))", MAIN)
        self.assertIn("p3_rx_idle_wait_ms(now, last_progress) == 0U", MAIN)
        self.assertIn("P3_RX_IDLE_DIAG_PERIOD_MS 5000U", POLICY)
        self.assertIn("p3_idle_timer_recover();", RX)
    def test_active_uart_and_wake_paths_unchanged(self):
        self.assertIn("K_MSEC(3) : timeout", RX)
        self.assertIn("k_sem_take(&p3_soft_rx_sem, wait)", RX)
        request = RX.split("void p3_soft_uart_request_motor_rx(void)", 1)[1].split("bool p3_soft_uart_direct_rx_active", 1)[0]
        self.assertIn("k_sem_give(&p3_soft_rx_sem);", request)
        self.assertGreaterEqual(RX.count("k_sem_give(&p3_soft_rx_sem);"), 3)
        self.assertIn("p3_soft_uart_request_motor_rx();", TX)
        self.assertIn("frame.is_stop ? 20U : 80U", TX)
        self.assertIn("P3_HW_RX_MAX_MS 120000U", RX)
        self.assertIn("P3_HW_RX_STOP_GUARD_MS 1500U", RX)
        self.assertIn("GPIO_INPUT | GPIO_PULL_UP", RX)
if __name__ == "__main__":
    unittest.main()
