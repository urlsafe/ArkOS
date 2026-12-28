"""Build the English GitHub Pages site from the same Markdown as the release."""
from html import escape, unescape
from pathlib import Path
import json
import re
import shutil
import sys
import hashlib
from urllib.parse import urlsplit
from urllib.request import urlopen

from markdown import Markdown
from pygments.formatters import HtmlFormatter
import desks

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'bininstaller'))
import catalog
from catalog import BOARDS, VERSION

ASSETS = ROOT/'docs/site'
OUT = ROOT/'.pio/site'
REPO = 'https://github.com/urlsafe/ArkOS'
PAGES = {
    'README.md': ('overview.html', 'Getting started'),
    'docs/BININSTALLER.md': ('bininstaller.html', 'BinInstaller'),
    'docs/INSTALLER.md': ('packages.html', 'Installer & .adesk'),
    'docs/APPS.md': ('apps.html', 'ArkStore & .apa'),
    'docs/SYA.md': ('sya.html', 'SYA! & recovery'),
    'docs/HARDWARE.md': ('hardware.html', 'Hardware & flashing'),
    'emulator/README.md': ('studio.html', 'CYD Studio'),
    'docs/DESKTOP.md': ('desktop.html', 'Create a desktop'),
    'docs/ARCHITECTURE.md': ('architecture.html', 'Architecture'),
    'docs/API.md': ('api.html', 'API reference'),
    'docs/TESTING.md': ('testing.html', 'Testing & release'),
}


def bininstaller():
    dist = ROOT/'dist'
    exe = dist/'BinInstaller.exe'
    data = exe.read_bytes()
    if data[:2] != b'MZ' or len(data) < 1000000:
        raise ValueError('Invalid BinInstaller.exe')
    (OUT/exe.name).write_bytes(data)
    (OUT/'BinInstaller-SHA256.txt').write_text(hashlib.sha256(data).hexdigest()+'  '+exe.name+'\n', encoding='ascii')
    folder = OUT/catalog.DIRECTORY
    folder.mkdir(parents=True)
    for name in catalog.IMAGES + catalog.TOOLS:
        shutil.copyfile(dist/name, folder/name)
    (folder/'catalog.json').write_bytes(catalog.create(folder))
    print(f'BinInstaller: {len(catalog.IMAGES)} images and {len(catalog.TOOLS)} optional Windows downloads.')


def validate_image(data, name, chip, mb):
    offset = 0 if chip=='ESP32-S3' else 4096
    for pos in (offset, 0x10000):
        if (len(data)<pos+24 or data[pos]!=0xe9 or 1 << (data[pos+3]>>4)!=mb or
                int.from_bytes(data[pos+12:pos+14],'little') != (9 if offset==0 else 0)):
            raise ValueError(f'{name}: incompatible image header')
    if any(marker not in data for marker in (b'ArkOS-Installer', VERSION.encode()+b'\0',
            (ROOT/'desktops/minimalaurora.adesk').read_bytes()+b'\0',
            b'https://urlsafe.github.io/ArkOS/apps/', b'https://urlsafe.github.io/ArkOS/desktops/v3/',
            b'SYA:BEACON ArkOS/1', b'[RunRun]', b'[ZsaSH]')):
        raise ValueError(f'Stale firmware: {name}')


def distribution():
    if '--require-bininstaller' in sys.argv:
        bininstaller()
    exe=ROOT/'dist/SYA-Setup-win64.exe'
    if exe.is_file() or '--require-sya' in sys.argv:
        data=exe.read_bytes()
        if data[:2]!=b'MZ' or len(data)<1000000:
            raise ValueError('Invalid Windows installer')
        (OUT/exe.name).write_bytes(data)
        (OUT/'SYA-SHA256.txt').write_text(hashlib.sha256(data).hexdigest()+'  '+exe.name+'\n',encoding='ascii')
    # Older hosts do not implement ark.app or ark.launch. Keep their original catalog intact.
    desks.build(OUT/'desktops',source=ROOT/'desktops/0.4.0')
    desks.build(OUT/'desktops/v3')
    desks.build(OUT/'apps',apps=True)
    folder = OUT/'firmware'
    folder.mkdir()
    options = []
    for suffix,(name,chip,mb) in BOARDS.items():
        image = ROOT/'dist'/f'ArkOS-Installer-{suffix}.bin'
        if not image.is_file() and '--require-firmware' not in sys.argv:
            continue
        data = image.read_bytes()
        validate_image(data, image.name, chip, mb)
        (folder/image.name).write_bytes(data)
        manifest = {'name':f'ArkOS · {name}', 'version':VERSION, 'new_install_prompt_erase':False,
                    'builds':[{'chipFamily':chip,'parts':[{'path':image.name,'offset':0}]}]}
        (folder/f'{suffix}.json').write_text(json.dumps(manifest),encoding='ascii')
        options.append(f'<option value="{suffix}" data-sha="{hashlib.sha256(data).hexdigest()}">{escape(name)} · {mb} MB</option>')
    print(f'Prepared {len(options)} Web Serial manifests and full images.')
    install=(ASSETS/'install.html').read_text(encoding='utf8').format(boards=''.join(options), version=VERSION)
    page('install.html','Install ArkOS',install,home=True)
    shop=(ASSETS/'shop.html').read_text(encoding='utf8').format(public=desks.PUBLIC)
    page('shop.html','Desktop shop',shop,home=True)


def rewrite(match, source):
    attr, ref = match.groups()
    ref = ref.replace('https://raw.githubusercontent.com/urlsafe/ArkOS/main/docs/screenshots/',
                      '../docs/screenshots/')
    if ref.startswith('https://urlsafe.github.io/ArkOS/apps/'):
        return f'{attr}="{ref.removeprefix("https://urlsafe.github.io/ArkOS/")}"'
    url = urlsplit(ref)
    if url.scheme or not url.path:
        return match.group()
    path = (source.parent/url.path).resolve()
    if not path.exists():
        raise ValueError(f'{source.name}: missing {ref}')
    key = path.relative_to(ROOT).as_posix()
    if key in PAGES:
        target = PAGES[key][0]
    elif key.startswith('docs/screenshots/'):
        target = key[5:]
    else:
        target = f'{REPO}/{"tree" if path.is_dir() else "blob"}/main/{key}'
    if url.fragment:
        target += '#' + url.fragment
    return f'{attr}="{target}"'


def wordmark():
    """Draw the original block characters on a 2:1 terminal grid without font seams."""
    rows = (ASSETS/'wordmark.txt').read_text(encoding='utf8').splitlines()
    width = max(map(len, rows))
    cells = {'█': (0, 0, 2, 4), '▄': (0, 2, 2, 2), '▌': (0, 0, 1, 4), '▐': (1, 0, 1, 4)}
    letters = ['']
    for x, column in enumerate(zip(*(row.ljust(width) for row in rows))):
        if not ''.join(column).strip():
            letters.append('')
        for y, char in enumerate(column):
            if char == ' ':
                continue
            dx, dy, w, h = cells[char]
            letters[-1] += f'M{2*x+dx} {4*y+dy}h{w}v{h}h-{w}z'
    paths = ''.join(f'<path style="--i:{i}" d="{d}"/>' for i, d in enumerate(letters))
    return dict(wordmark=paths, art=escape('\n'.join(rows)), width=width*2, height=len(rows)*4-2)


def asset_url(name):
    digest = hashlib.sha256((ASSETS/name).read_bytes()).hexdigest()[:12]
    return f'{name}?v={digest}'


def page(filename, title, body, home=False):
    menu = '' if home else ('<button class="menu" aria-expanded="false" aria-controls="chapters" '
                            'type="button">Menu</button>')
    template = (ASSETS/'page.html').read_text(encoding='utf8')
    page_title = (f'AArkDevelopers · {title}' if filename == 'index.html' else f'{title} · AArkDevelopers')
    html = template.format(title=escape(title), page_title=escape(page_title), body=body, repo=REPO, version=VERSION,
                           logo=asset_url('ark.svg'), stylesheet=asset_url('style.css'),
                           menu=menu, page_class='landing' if home else 'reading')
    (OUT/filename).write_text(html, encoding='utf8')


def render(key, search):
    source = ROOT/key
    filename, title = PAGES[key]
    md = Markdown(extensions=['tables', 'fenced_code', 'codehilite', 'toc', 'sane_lists'],
                  extension_configs={'codehilite': {'guess_lang': False}, 'toc': {'permalink': '#'}})
    content = md.convert(source.read_text(encoding='utf8'))
    content = re.sub(r'(href|src)="([^"]*)"',lambda m: rewrite(m,source),content)
    content = content.replace('<table>', '<div class="table"><table>').replace('</table>', '</table></div>')
    sections = md.toc_tokens[0]['children']
    toc = ''.join(f'<a href="#{h["id"]}">{h["name"]}</a>' for h in sections)
    for section in re.split(r'(?=<h[12] id=)', content):
        heading = re.match(r'<h[12] id="([^"]+)">(.*?)<a ',section)
        if heading:
            text = unescape(re.sub('<[^>]+>', ' ',section))
            search.append([title,unescape(heading[2]),filename+'#'+heading[1],' '.join(text.split()).lower()])
    nav = ''.join(f'<a href="{url}"'+(' aria-current="page"' if url==filename else '')+
                  f'>{escape(name)}</a>' for url,name in PAGES.values())
    if key == 'README.md':
        content = content[content.index('<blockquote>'):]
        content = '<h1 id="'+md.toc_tokens[0]['id']+'">Getting started</h1>'+content
    template = (ASSETS/'guide.html').read_text(encoding='utf8')
    page(filename, title, template.format(nav=nav, toc=toc, content=content, repo=REPO, source=key))


def check():
    for page in OUT.glob('*.html'):
        html = page.read_text(encoding='utf8')
        for ref in re.findall(r'(?:src|href)="([^"]+)"',html):
            url=urlsplit(ref)
            if url.scheme:
                continue
            path = OUT/url.path if url.path else page
            if not path.is_file() or (url.fragment and f'id="{url.fragment}"' not in path.read_text(encoding='utf8')):
                raise ValueError(f'{page.name}: broken link {ref}')


def verify_published(base='https://urlsafe.github.io/ArkOS/'):
    """Check the device URLs against the local site and the web installer's own digests."""
    def get(path, limit):
        with urlopen(base+path, timeout=30) as response:
            data = response.read(limit+1)
            if response.status!=200 or response.url!=base+path or len(data)>limit:
                raise ValueError(f'Unexpected response: {path}')
            return data

    for directory, ext in [('apps', '.apa'), ('desktops/v3', '.adesk'), ('desktops', '.adesk')]:
        index = directory+'/catalog.json'
        data = get(index, 4096)
        if data != (OUT/index).read_bytes():
            raise ValueError(f'Catalog differs from the local build: {index}')
        items = json.loads(data)
        for item in items:
            path = directory+'/'+item['id']+ext
            payload = get(path, item['bytes'])
            if (payload != (OUT/path).read_bytes() or len(payload)!=item['bytes'] or
                    hashlib.sha256(payload).hexdigest()!=item['sha256']):
                raise ValueError(f'Package mismatch: {path}')
        print(f'{index}: {len(items)} packages matched byte for byte')

    setup=get('SYA-Setup-win64.exe',32*1024*1024)
    if setup[:2]!=b'MZ' or hashlib.sha256(setup).hexdigest()!=get('SYA-SHA256.txt',256).decode().split()[0]:
        raise ValueError('Invalid published SYA! installer')
    print('SYA! installer SHA-256 verified')

    if '--require-bininstaller' in sys.argv:
        exe = get('BinInstaller.exe', 64<<20)
        if exe[:2] != b'MZ' or hashlib.sha256(exe).hexdigest() != get('BinInstaller-SHA256.txt', 256).decode().split()[0]:
            raise ValueError('Invalid published BinInstaller')
        files = catalog.parse(get(catalog.DIRECTORY+'catalog.json', 32768))
        for name, item in files.items():
            data = get(catalog.DIRECTORY+name+'?sha256='+item['sha256'], item['bytes'])
            if not catalog.matches(data, item):
                raise ValueError(f'BinInstaller checksum mismatch: {name}')
        print(f'BinInstaller and {len(files)} downloads verified')

    # CI rebuilds each image. Its build time may differ from the local one.
    html = get('install.html', 128*1024).decode('utf8')
    hashes = dict(re.findall(r'<option value="([\w-]+)" data-sha="([0-9a-f]{64})"',html))
    if hashes.keys()!=BOARDS.keys():
        raise ValueError('Unexpected board list in install.html')
    for suffix, (_, chip, mb) in BOARDS.items():
        manifest = f'firmware/{suffix}.json'
        meta = json.loads(get(manifest, 4096))
        name = f'ArkOS-Installer-{suffix}.bin'
        if meta['version']!=VERSION or meta['builds']!=[{'chipFamily':chip,'parts':[{'path':name,'offset':0}]}]:
            raise ValueError(f'Unexpected manifest: {manifest}')
        image = get('firmware/'+name, mb<<20)
        validate_image(image, name, chip, mb)
        if hashlib.sha256(image).hexdigest()!=hashes[suffix]:
            raise ValueError(f'Installer checksum mismatch: {name}')
        print(f'{name}: {len(image)} bytes, {VERSION}, SHA-256 verified')


def main():
    if '--verify-published' in sys.argv:
        verify_published()
        return
    if OUT.exists():
        shutil.rmtree(OUT)
    OUT.mkdir(parents=True)
    for name in ['style.css','site.js','ark.svg','shop.js','install.js']:
        shutil.copy2(ASSETS/name, OUT/name)
    for name in ['Poppins-SemiBold.ttf','Poppins-OFL.txt']:
        shutil.copy2(ROOT/'tools/fonts'/name, OUT/name)
    shutil.copytree(ROOT/'docs/screenshots',OUT/'screenshots')
    css=HtmlFormatter(style='github-dark').get_style_defs('.codehilite')
    (OUT/'syntax.css').write_text(css, encoding='utf8')
    search=[]
    home = (ASSETS/'hero.html').read_text(encoding='utf8')
    body = home.format(**wordmark(), version=VERSION, release=REPO+'/releases')
    page('index.html', 'ArkOS & CYD Studio', body, home=True)
    distribution()
    for key in PAGES:
        render(key,search)
    (OUT/'search.js').write_text('const sections = '+json.dumps(search)+';',encoding='utf8')
    check()
    print(f'Built {len(PAGES)+3} pages, {len(search)} searchable headings. Local links verified.')


if __name__=='__main__':
    main()
