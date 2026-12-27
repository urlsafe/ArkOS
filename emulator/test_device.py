"""Fast Windows checks for input timing, the native queue and flash, without starting a VM."""
import ctypes as C
from pathlib import Path
import tempfile
import unittest

import device
from cydemu.boards import get_board
from cydemu.flashimg import FlashError
from cydemu.machine import CORE_DLL, Config, State


class BoardTests(unittest.TestCase):
    def test_native_queue(self):
        core = C.CDLL(str(CORE_DLL))
        self.assertEqual(core.cyd_state_size(), C.sizeof(State))
        self.assertEqual(core.cyd_config_size(), C.sizeof(Config))
        rows = (C.c_int32 * (512*6))()
        self.assertTrue(core.cyd_touch_series(rows, 511))
        self.assertFalse(core.cyd_touch_series(rows, 2))
        self.assertEqual(core.cyd_events_pending(), 511)
        self.assertTrue(core.cyd_touch_series(rows, 1))
        self.assertFalse(core.cyd_post_event(1,1,1,0,0,0,0))
        self.assertEqual(core.cyd_events_pending(), 512)

    def test_counter_wrap_and_release(self):
        class Clock:
            events = []
            pending = 0
            def virtual_ms(self): return 100
            def events_pending(self): return self.pending
            def touch_event(self, *args): self.events.append(args)
        clock = Clock()
        mouse = device.Pointer(clock)
        mouse.change('down', (5,10), 0xfffffff0, True)
        mouse.change('move', (7,10), 1, True)
        clock.pending = 400
        mouse.change('move', (9,10), 8, True)
        mouse.change('up', (9,10), 26, True)
        mouse.change('down', (0,0), 46, True)
        self.assertFalse(mouse.down)
        clock.pending = 0
        mouse.click(32,48)
        self.assertEqual(clock.events, [(0,True,5,10), (17,True,7,10), (42,False,9,10),
                                        (62,True,32,48), (90,False)])

    def test_storage(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            board = get_board('esp32-2432s028r')
            app = root/'test.bin'
            data = (device.IMAGES/'ArkOS-Minimal-ili9341-app.bin').read_bytes()
            app.write_bytes(data)
            chip = device.storage(app,board,root)
            info = chip.flash(app,erase=True)
            self.assertTrue(info['bootloader'])
            self.assertEqual(info['apps'][0]['offset'], 0x10000)
            self.assertEqual(chip.read()[0x10000:0x10000+len(data)],data)
            signature = b'ArkOS NVS test'
            chip.write_at(0x9000, signature, 'nvs')
            chip = device.storage(app,board,root)
            chip.flash(app)
            self.assertEqual(chip.read()[0x9000:0x9000+len(signature)], signature)
            other = device.storage(app,get_board('e32r28t'),root)
            self.assertFalse(other.exists())
            original = chip.read()
            app.write_bytes(data.ljust(0x300001,b'\xff'))
            self.assertNotEqual(device.storage(app,board,root).dir, chip.dir)
            with self.assertRaises(FlashError):
                chip.flash(app,erase=True)
            self.assertEqual(chip.read(), original)
            for wrong in (b'Not firmware', data[:12]+b'\x09'+data[13:], data[:3]+b'\x30'+data[4:]):
                app.write_bytes(wrong)
                with self.assertRaises(FlashError):
                    device.storage(app,board,root)


if __name__ == '__main__':
    unittest.main()
