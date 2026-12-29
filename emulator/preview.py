"""Run the MA sources with desktop drivers. This mode never opens a firmware file. GPL-2.0-or-later."""
import ctypes as C
import hashlib
import json
from pathlib import Path
import time
from ark_locale import tr
from cydemu.machine import SUFFIX

PROFILES = {'stickc-plus2':'M5StickC Plus2', 'sticks3':'M5StickS3', 's3-16mb':tr('ESP32-S3 16 MB','ESP32-S3 16 МБ')}
if SUFFIX!='.dll': PROFILES['cyd-ui']='CYD 320x240'
PROFILES.update({'wave':'CYD · EasyWave','stick-wave':'M5StickC Plus2 · EasyWave'})


def run(conn, board):
    try:
        if board not in PROFILES: raise ValueError(tr('Unknown MA preview','Неизвестный профиль MA'))
        w,h = (240,135) if board.startswith('stick') else (320,240)
        dll = C.CDLL(str(Path(__file__).resolve().parent/'core'/(board+SUFFIX)))
        dll.preview_begin.restype = None
        dll.preview_catalog.argtypes = [C.c_char_p]*3
        dll.preview_catalog.restype = None
        root = Path(__file__).resolve().parent.parent
        if (root/'source/apps').is_dir(): root = root/'source'
        body = (root/'apps/calculator.apa').read_bytes()
        digest = hashlib.sha256(body).hexdigest()
        index = [{'id':'calculator','name':'Calculator','author':'ArkOS','bytes':len(body),'sha256':digest}]
        dll.preview_catalog(json.dumps(index).encode('ascii'),body,digest.encode('ascii'))
        dll.preview_input.argtypes = [C.c_int,C.c_int,C.c_int,C.c_uint32]
        dll.preview_frame.argtypes = [C.POINTER(C.c_char),C.c_int]
        buf = C.create_string_buffer(3*w*h)
        dll.preview_begin()
        start = time.monotonic()
        down = None
        conn.send(('ready',board))
        while True:
            msg,*args = conn.recv()
            if msg=='exit': break
            now = int((time.monotonic()-start)*1000)
            def event(code,x=0,y=0):
                return dll.preview_input(code,x,y,now)
            if msg=='read':
                flags = event(0)
                frame = (w,h,buf.raw) if dll.preview_frame(buf,len(buf)) else None
                conn.send(('preview',now,flags,frame))
            elif msg=='button': event(args[0])
            elif msg=='boot': event(3)
            elif msg=='click':
                event(5,*args); event(6,*args)
            elif msg=='pointer':
                phase,point,*_ = args
                if phase=='down':
                    down = point
                    started = now
                    dragged = False
                    event(5,*point)
                elif down:
                    dx,dy = point[0]-down[0],point[1]-down[1]
                    dragged |= max(abs(dx),abs(dy))>18
                    if phase=='up':
                        code = 7 if dragged or now-started>2000 else 6
                        if now-started<=1000:
                            if abs(dx)>=54 and abs(dx)>=abs(dy)*2: code = 8 if dx<0 else 9
                            elif abs(dy)>=48 and abs(dy)>=abs(dx)*2: code = 10 if dy>0 else 11
                        event(code,*(down if code>=8 else point))
                        down = None
    except (EOFError,BrokenPipeError): pass
    except Exception as exc:
        conn.send(('error', f'{type(exc).__name__}: {exc}'))
    finally:
        conn.close()
