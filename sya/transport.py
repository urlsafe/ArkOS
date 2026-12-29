"""SetYourArk! serial protocol. No serial writes until an ArkOS beacon is seen."""
import hashlib
from pathlib import Path
import queue
import sys
import threading
import time

import serial
from serial.tools import list_ports

if not getattr(sys, 'frozen', False):
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'tools'))
from ark_locale import tr


class Rejected(Exception):
    pass


def request(port, command, timeout=4):
    if not command.isascii() or not command.isprintable() or len(command)>215:
        raise Rejected(tr('Use a single ASCII command, up to 215 characters.', 'Введите одну команду ASCII длиной до 215 символов.'))
    port.write(('SYA:'+command+'\n').encode('ascii'))
    deadline=time.monotonic()+timeout
    items={}
    while time.monotonic()<deadline:
        line=port.read_until(b'\n',512).rstrip(b'\r\n').decode('ascii','replace')
        if line.startswith('SYA:ERR '):
            raise Rejected(line[8:])
        if line.startswith('SYA:OK '):
            return line[7:],items
        if line.startswith('SYA:ITEM ') and '=' in line and len(items)<64:
            path,value=line[9:].split('=',1)
            items[path]=value
    raise TimeoutError(tr('ArkOS did not reply. Check USB and close other serial tools.', 'ArkOS не отвечает. Проверьте USB и закройте другие программы, использующие порт.'))


def discover(port, listening=lambda:True):
    start=time.monotonic()
    deadline=start+1.6
    while listening() and time.monotonic()<deadline:
        line=port.read_until(b'\n',512).rstrip(b'\r\n')
        # Some USB bridges reset the board on open. Keep the port open through
        # Check and first setup instead of restarting the board at every scan.
        if line.startswith((b'[boot] Check',b'[boot] ArkOS',b'[ark] ArkOS ',b'[RunRun] ')):
            deadline=start+20
        if line==b'[boot] No Desk selected':
            deadline=start+45  # BOOT must be pressed before the beacon starts.
        if line==b'SYA:BEACON ArkOS/1':
            if not listening(): return None
            reply,_=request(port,'hello')
            if reply.startswith('ArkOS/1 '):
                return reply.split(' ',1)[1]
            break
    return None


def upload(port, path, progress):
    path=Path(path)
    kind=path.suffix.lower()[1:]
    if kind=='bin' and path.name.lower().endswith('-app.bin'):
        kind='firmware'
    limit={'apa':8192,'adesk':16384,'firmware':0x640000}.get(kind,0)
    if not limit or not path.is_file():
        raise Rejected(tr('Choose a valid .apa, .adesk or matching -app.bin file.', 'Выберите корректный файл .apa, .adesk или подходящий -app.bin.'))
    try:
        with path.open('rb') as stream:
            data=stream.read(limit+1)
    except OSError as exc:
        raise Rejected(str(exc)) from exc
    if not 0<len(data)<=limit:
        raise Rejected(tr(f'The file must contain 1 to {limit} bytes.', f'Размер файла должен быть от 1 до {limit} байт.'))
    if kind=='firmware':
        info=request(port,'tree')[1].get('/system/firmware','')
        if not info.endswith(' A/B') or info[:-4].encode() not in data or data[0]!=0xe9:
            raise Rejected(tr('No second OTA slot or wrong board. Use the matching ArkOS app image.', 'Нет второго раздела OTA или выбрана другая плата. Используйте подходящий образ ArkOS.'))
    elif not data.startswith(b'-- ArkApp/1|' if kind=='apa' else b'-- ArkOS/2|'):
        raise Rejected(tr('The package header does not match its extension.', 'Заголовок пакета не соответствует расширению.'))
    request(port,'manage')
    request(port,f'begin {kind} {len(data)}',30)
    percent=-1
    try:
        for start in range(0,len(data),96):
            chunk=data[start:start+96]
            reply,_=request(port,'data '+chunk.hex())
            end=start+len(chunk)
            if reply!=str(end):
                raise Rejected(tr('Unexpected transfer offset. Upload stopped.', 'Ошибка смещения. Передача остановлена.'))
            if end*100//len(data)!=percent:
                percent=end*100//len(data)
                progress(percent)
        return request(port,'end '+hashlib.sha256(data).hexdigest(),20)[0]
    except Rejected:
        try:
            request(port,'cancel')
        except Rejected:
            pass
        raise


class Connection(threading.Thread):
    def __init__(self):
        super().__init__(daemon=True)
        self.events=queue.Queue()
        self.stop=threading.Event()
        self.preferred='Auto'

    def emit(self,kind,value):
        self.events.put((kind,value))

    def serve(self,port,version):
        work=queue.Queue()
        self.emit('device',(port.port,version,work))
        self.emit('tree',request(port,'tree')[1])
        while not self.stop.is_set() and self.preferred in ('Auto',port.port):
            try:
                task,arg=work.get(timeout=1.5)
            except queue.Empty:
                request(port,'ping')
                continue
            try:
                if task=='upload':
                    self.emit('log',upload(port,arg,lambda n:self.emit('progress',n)))
                else:
                    if arg.split(' ')[0] in ('set','route','remove','rollback','check','volume','beep','reboot'):
                        request(port,'manage')
                    text,items=request(port,arg,10)
                    self.emit('log',text)
                    if arg=='reboot':
                        return
                    if items:
                        self.emit('tree',items)
                        continue
                self.emit('tree',request(port,'tree')[1])
            except Rejected as exc:
                self.emit('log',tr('Error: ', 'Ошибка: ')+str(exc))
                self.emit('tree',request(port,'tree')[1])
            finally:
                self.emit('done',None)

    def run(self):
        while not self.stop.is_set():
            try:
                ports=sorted(p.device for p in list_ports.comports() if p.vid is not None)
            except OSError as exc:
                self.emit('log',tr(f'USB scan failed: {exc}', f'Ошибка поиска по USB: {exc}'))
                self.stop.wait(3)
                continue
            self.emit('ports',ports)
            for name in ports:
                if self.stop.is_set() or self.preferred not in ('Auto',name):
                    continue
                port=serial.Serial(baudrate=115200,timeout=.25,write_timeout=2)
                port.dtr=port.rts=False
                port.port=name
                connected=False
                try:
                    port.open()
                    version=discover(port,lambda: not self.stop.is_set() and self.preferred in ('Auto',name))
                    if version and self.preferred in ('Auto',name):
                        connected=True
                        self.serve(port,version)
                except (OSError,Rejected,serial.SerialException) as exc:
                    if connected or self.preferred==name:
                        self.emit('log',f'{name}: {exc}')
                finally:
                    port.close()
                    if connected:
                        self.emit('device',None)
                if connected:
                    break
            self.stop.wait(1.5)
