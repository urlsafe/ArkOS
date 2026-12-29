import hashlib
from pathlib import Path
from queue import Queue
import tempfile
import unittest
from unittest.mock import patch

from transport import Connection, Rejected, discover, request, upload


class Port:
    port='COM5'
    def __init__(self):
        self.lines=[b'[status] boot\n',b'SYA:BEACON ArkOS/1\r\n']
        self.commands=[]
        self.data=bytearray()
        self.wrong=False

    def read_until(self,*_):
        return self.lines.pop(0) if self.lines else b''

    def write(self,line):
        assert line.startswith(b'SYA:') and line.endswith(b'\n')
        cmd=line[4:-1].decode()
        self.commands.append(cmd)
        reply='OK'
        if cmd=='hello': reply='ArkOS/1 0.5.0-dev'
        if cmd=='tree': self.lines.append(b'SYA:ITEM /system/firmware=ArkOS-target:sticks3; A/B\n')
        if cmd.startswith('data '):
            self.data.extend(bytes.fromhex(cmd[5:]))
            reply=str(len(self.data)+int(self.wrong))
        if cmd.startswith('end '): assert cmd[4:]==hashlib.sha256(self.data).hexdigest()
        self.lines.append(('SYA:OK '+reply+'\n').encode())


class TransportTest(unittest.TestCase):
    def test_reconnect(self):
        link=Connection()
        def connect():
            port=Port()
            events=[]
            def receive(kind,value):
                if kind=='device':
                    name,version,work=value
                    self.assertEqual((name,version),('COM5','0.5.0-dev'))
                    work.put(('command','reboot'))
                    events.append(work)
            link.emit=receive
            link.serve(port,discover(port))
            self.assertEqual(port.commands,['hello','tree','manage','reboot'])
            return events[0]
        old=connect()
        old.put(('command','set guard off'))
        self.assertIsNot(old,connect())
        self.assertEqual(old.qsize(),1)

    def test_dialog_disconnect(self):
        from sya import Window
        gui=Window.__new__(Window)
        gui.online=True; gui.busy=False; gui.items={}
        old,other=Queue(),Queue()
        gui.work=old
        messages=[]; gui.log=messages.append
        def switch(*args,**kwargs):
            gui.work=other
            return 'test.apa'
        with patch('sya.filedialog.askopenfilename',side_effect=switch),patch('sya.messagebox.askokcancel',side_effect=switch) as ask:
            gui.pick()
            ask.assert_not_called()
            gui.work=old
            gui.send('set guard off')
            ask.assert_called_once()
        self.assertTrue(old.empty() and other.empty() and not gui.busy)
        from ark_locale import tr
        self.assertIn(tr('connection changed','подключение изменилось'),messages[-1])

    def test_discovery(self):
        port=Port(); self.assertEqual(discover(port),'0.5.0-dev')
        self.assertEqual(request(port,'tree')[1]['/system/firmware'],'ArkOS-target:sticks3; A/B')
        port.commands.clear()
        with patch('transport.time.monotonic',side_effect=[0,1,2]):
            self.assertIsNone(discover(port))
        self.assertFalse(port.commands)
        with self.assertRaises(Rejected): request(port,'tree\nSYA:manage')

    def test_reset_on_open(self):
        port=Port()
        port.lines[:1]=[b'[boot] Check\n',b'[ark] ArkOS 0.5.0-dev\n',b'[boot] No Desk selected\n']
        with patch('transport.time.monotonic',side_effect=[0,1,4,9,30,30,30]):
            self.assertEqual(discover(port),'0.5.0-dev')
        self.assertEqual(port.commands,['hello'])
        port=Port()
        port.lines[:1]=[b'[boot] Check\n']
        with patch('transport.time.monotonic',side_effect=[0,1,21]):
            self.assertIsNone(discover(port))
        self.assertIsNone(discover(port,lambda:False))
        self.assertFalse(port.commands)

    def test_upload(self):
        root=Path(__file__).resolve().parents[1]
        with tempfile.TemporaryDirectory() as tmp:
            app=Path(tmp)/'Test-app.bin'
            app.write_bytes(b'\xe9ArkOS-target:stickc-plus2;')
            port=Port(); discover(port)
            with self.assertRaises(Rejected): upload(port,app,print)
            self.assertNotIn('manage',port.commands)
            app.write_bytes(b'\xe9ArkOS-target:sticks3;'+bytes(range(256)))
            for file in (app,root/'apps/calculator.apa',root/'desktops/aurora.adesk'):
                port=Port(); discover(port); progress=[]
                upload(port,file,progress.append)
                self.assertEqual(port.data,file.read_bytes()); self.assertEqual(progress[-1],100)
            port=Port(); discover(port); port.wrong=True
            with self.assertRaises(Rejected): upload(port,app,print)
            self.assertEqual(port.commands[-1],'cancel')


if __name__=='__main__': unittest.main()
