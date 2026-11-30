"""Source invariants only: bench current and IRQ timing require hardware."""
from pathlib import Path
import unittest
ROOT = Path(__file__).resolve().parents[1]
RX = (ROOT / "src/p3_soft_uart.c").read_text()
MAIN = (ROOT / "src/main.c").read_text()
CONV = (ROOT / "zigbee2mqtt/external_converters/p3_nrf52840.mjs").read_text()
def function(name, following):
    return RX.split(name, 1)[1].split(following, 1)[0]
class PowerRecoveryContract(unittest.TestCase):
    def test_idle_ownership_before_hardware_arm(self):
        body = function("static void p3_idle_release(void)", "static void p3_idle_restore(void)")
        self.assertLess(body.index("irq_lock()"), body.index("atomic_clear(&active)"))
        self.assertLess(body.index("atomic_clear(&active)"), body.index("p3_ppi_arm()"))
        self.assertLess(body.index("p3_ppi_arm()"), body.index("irq_unlock(key)"))
        self.assertIn("!atomic_get(&active) && !atomic_get(&uart_active)", RX)
    def test_timer_shutdown_and_endpoint_rebind(self):
        body = function("static void p3_timer_quiesce(void)", "static void p3_idle_release(void)")
        self.assertLess(body.index("NRF_TIMER_TASK_STOP"), body.index("TASKS_SHUTDOWN"))
        self.assertEqual(RX.count("NRF_TIMER_TASK_STOP"), 1)
        restore = function("static void p3_idle_restore(void)", "static void p3_idle_timer_recover(void)")
        self.assertLess(restore.index("gpio_pin_interrupt_configure"), restore.index("p3_ppi_setup()"))
        self.assertLess(restore.index("p3_ppi_setup()"), restore.index("p3_idle_release()"))
        self.assertIn("p3_ppi_event_endpoint == eep", RX)
    def test_orphan_recovery_read_only_and_no_new_poll(self):
        body = function("static void p3_idle_timer_recover(void)", "static void p3_uart_disable(void)")
        self.assertIn("NRF_TIMER_EVENT_COMPARE0", body)
        self.assertIn("p3_timer_quiesce()", body)
        self.assertIn("atomic_inc(&p3_ppi_orphan_recoveries)", body)
        self.assertNotIn("k_sleep", body)
        self.assertNotIn("TASKS_STARTTX", body)
        self.assertIn("p3_idle_timer_recover();", RX)
        self.assertIn("CONFIG_P3_PPI_EDGE_START", RX)
    def test_read_only_fields(self):
        for name, addr in [["ppi_armed","F19B"],["ppi_orphan_recoveries","F19C"],["timer_sample_ms","F19D"],["uarte_enabled_ms","F19E"]]:
            self.assertIn(f"#define P3_{name.upper()} 0x{addr}U", MAIN)
            self.assertIn(f"{name}: 0x{addr},", CONV)
            self.assertIn(f"blind_ctx.{name} = p3_soft_uart_{name}();", MAIN)
            self.assertIn(f"P3_{name.upper()}, &blind_ctx.{name}, ZB_ZCL_ATTR_TYPE_U32, ZB_ZCL_ATTR_ACCESS_READ_ONLY", MAIN)
if __name__ == "__main__":
    unittest.main()
