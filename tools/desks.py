"""Validate Lua packages, build both catalogs or publish reviewed desktops."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
from urllib.request import Request, urlopen

ROOT = Path(__file__).resolve().parents[1]
BUCKET = 'arkos-desktops'
STORAGE = 'https://givdayvbxjlhbtkowucf.supabase.co/storage/v1'
PUBLIC = f'{STORAGE}/object/public/{BUCKET}/v3/'
DEFAULTS = ('aurora', 'minimalaurora')


def package(path):
    data = path.read_bytes()
    def require(condition, detail):
        if not condition:
            raise ValueError(f'{path.name}: {detail}')
    app = path.suffix=='.apa'
    require(0 < len(data) <= (8192 if app else 16384) and b'\0' not in data, 'size or NUL byte')
    head, _, source = data.partition(b'\n')
    parts = head.removesuffix(b'\r').decode('ascii').split('|')
    header='-- ArkApp/1' if app else '-- ArkOS/2'
    require(len(parts)==4 and parts[0]==header and source.strip(), f'Lua source and {header} header required')
    source.decode('utf-8')
    d = dict(zip(('id','name','author'),parts[1:]))
    require(re.fullmatch('[a-z0-9][a-z0-9-]{0,23}', d['id']) and path.name == d['id']+('.apa' if app else '.adesk'), 'file name')
    for key, limit in [('name', 16), ('author', 24)]:
        s = d[key]
        require(0 < len(s) <= limit and s == s.strip() and re.fullmatch('[a-zA-Z0-9_.][a-zA-Z0-9_. -]*',s), key)
    return {**d, 'bytes':len(data), 'sha256':hashlib.sha256(data).hexdigest()}


def build(out, apps=False, source=None):
    source = source or ROOT/('apps' if apps else 'desktops')
    ext = '.apa' if apps else '.adesk'
    defaults = ('calculator',) if apps else DEFAULTS
    files = {p.stem:p for p in source.glob('*'+ext)}
    if not set(defaults)<=files.keys() or len(files)>16:
        raise ValueError('Keep the defaults and at most 16 packages')
    items = [package(files[key]) for key in (*defaults, *sorted(files.keys()-set(defaults)))]
    payload = json.dumps(items,separators=(',',':')).encode('ascii')
    if len(payload)>4096:
        raise ValueError('Catalog too large')
    out.mkdir(exist_ok=True,parents=True)
    for p in files.values():
        shutil.copyfile(p,out/p.name)
    (out/'catalog.json').write_bytes(payload)
    return [item['id']+ext for item in items]+['catalog.json']


def publish(out, files, configure=False):
    # Use only from a trusted maintainer workstation. No keys in public builds or PR jobs.
    key = os.environ.get('ARKOS_STORAGE_KEY')
    if not key:
        raise SystemExit('Set ARKOS_STORAGE_KEY to a server-side key for this project.')
    auth = {'apikey':key}
    if not key.startswith('sb_secret_'):
        auth['Authorization']='Bearer '+key
    if configure:
        url=f'{STORAGE}/bucket/{BUCKET}'
        with urlopen(Request(url,headers=auth),timeout=30) as response:
            bucket=json.load(response)
        if bucket['id']!=BUCKET or bucket['public'] is not True:
            raise ValueError('Expected the existing public desktop bucket')
        options={'public':True, 'file_size_limit':16384, 'allowed_mime_types':['text/plain','application/json']}
        req=Request(url,method='PUT',headers={**auth,'Content-Type':'application/json'},
                    data=json.dumps(options).encode('ascii'))
        with urlopen(req,timeout=30) as response:
            print('Updated desktop bucket limits:',response.status)
    for name in files:  # Publish the new index last.
        data = (out/name).read_bytes()
        mime = 'text/plain' if name.endswith('.adesk') else 'application/json'
        headers = {**auth,'Content-Type':mime,'Cache-Control':'max-age=60','x-upsert':'true'}
        url=f'{STORAGE}/object/{BUCKET}/v3/{name}'
        with urlopen(Request(url, data=data, headers=headers),timeout=30) as r:
            print(name, r.status)
        with urlopen(PUBLIC+name+'?v='+hashlib.sha256(data).hexdigest(),timeout=30) as r:
            if r.read()!=data:
                raise ValueError(f'Public download differs: {name}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--publish',action='store_true')
    parser.add_argument('--configure-bucket',action='store_true',help='update limits on the existing public bucket before publishing')
    parser.add_argument('files',nargs='*',type=Path)
    args=parser.parse_args()
    if args.configure_bucket and not args.publish:
        parser.error('--configure-bucket requires --publish')
    if args.files:
        if args.publish:
            parser.error('Publish only the full reviewed catalog')
        for p in args.files:
            print(package(p))
    else:
        dest=ROOT/'.pio/desktops'
        names=build(dest)
        print('ArkStore:', ', '.join(build(ROOT/'.pio/apps',apps=True)))
        print('Validated:', ', '.join(names))
        if args.publish:
            publish(dest,names,args.configure_bucket)
