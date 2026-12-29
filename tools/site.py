"""Build both language editions of GitHub Pages from the packaged Markdown."""
from html import escape, unescape
from pathlib import Path
import json
import re
import shutil
import sys
import hashlib
from urllib.parse import urlsplit
from urllib.error import HTTPError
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
    'docs/START.md': ('start.html', 'First steps with EasyWave'),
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

RU_TITLES = {
    'start.html': 'Первые шаги в EasyWave',
    'overview.html': 'С чего начать', 'bininstaller.html': 'BinInstaller',
    'packages.html': 'Installer и .adesk', 'apps.html': 'ArkStore и .apa',
    'sya.html': 'SYA! и восстановление', 'hardware.html': 'Платы и прошивка',
    'studio.html': 'CYD Studio', 'desktop.html': 'Свой рабочий стол',
    'architecture.html': 'Архитектура', 'api.html': 'Справочник API', 'testing.html': 'Тестирование и выпуск',
}
RU_SOURCES = {key: 'docs/ru/'+Path(key).name for key in PAGES}
RU_SOURCES.update({'README.md':'README.ru.md', 'emulator/README.md':'docs/ru/STUDIO.md'})
SOURCES = {**PAGES, **{ru: PAGES[key] for key,ru in RU_SOURCES.items()}}


def localized(filename, lang):
    return filename.replace('.html','.ru.html') if lang=='ru' else filename


def template(name, lang):
    text=(ASSETS/name).read_text(encoding='utf8')
    return re.sub(r'\[\[(.*?)\|(.*?)\]\]', lambda m:m[2 if lang=='ru' else 1], text)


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
    for name in catalog.UNIX:
        if (dist/name).is_file() or '--require-unix' in sys.argv:
            shutil.copyfile(dist/name, folder/name)
    for name in catalog.IMAGES + catalog.TOOLS:
        shutil.copyfile(dist/name, folder/name)
    raw = catalog.create(folder)
    (folder/'catalog.json').write_bytes(raw)
    files = catalog.parse(raw)
    (folder/'SHA256SUMS.txt').write_text(''.join(f"{meta['sha256']}  {name}\n" for name,meta in files.items()),encoding='ascii',newline='\n')
    headers = (ROOT/'lib/ArkOS/src/Target.h').read_text('ascii')
    revision = int(re.search(r'^#define ARKOS_BUILD (\d+)$', headers, re.M)[1])
    updates = OUT/'updates'
    updates.mkdir()
    for board, (_, _, mb) in BOARDS.items():
        for edition in catalog.editions(board):
            name = catalog.filename(board, edition, True)
            if f'ArkOS-target:{board};'.encode() not in (folder/name).read_bytes(): continue
            key = name[:-4]
            item = files[name]
            (updates/(key+'.txt')).write_text(f"{key} {revision} {VERSION} {item['bytes']} {item['sha256']}\n", encoding='ascii', newline='\n')
            shutil.copyfile(folder/name, updates/name)
    print(f'BinInstaller: {len(catalog.IMAGES)} images and {len(catalog.TOOLS)} optional Windows downloads.')


def validate_image(data, name, chip, mb):
    offset = 0 if chip=='ESP32-S3' else 4096
    for pos in (offset, 0x10000):
        if (len(data)<pos+24 or data[pos]!=0xe9 or 1 << (data[pos+3]>>4)!=mb or
                int.from_bytes(data[pos+12:pos+14],'little') != (9 if offset==0 else 0)):
            raise ValueError(f'{name}: incompatible image header')
    if any(marker not in data for marker in (b'ArkOS-Installer', VERSION.encode()+b'\0',
            (ROOT/'desktops/minimalaurora.adesk').read_bytes()+b'\0',
            (ROOT/'desktops/easywave.adesk').read_bytes()+b'\0',
            ('ArkOS-board:'+name.removeprefix('ArkOS-Installer-').removesuffix('.bin')+';').encode(),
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
        label = escape(name) + (' · Experimental' if suffix in catalog.EXPERIMENTAL else '')
        options.append(f'<option value="{suffix}" data-sha="{hashlib.sha256(data).hexdigest()}">{label} · {mb} MB</option>')
    print(f'Prepared {len(options)} Web Serial manifests and full images.')
    for lang in ('en','ru'):
        boards=''.join(options)
        if lang=='ru':
            boards=boards.replace('external SPI','внешний SPI').replace(' MB</option>', ' МБ</option>').replace('Experimental','Экспериментально')
        install=template('install.html',lang).format(boards=boards, version=VERSION, script=asset_url('install.js'))
        page('install.html','Установка ArkOS' if lang=='ru' else 'Install ArkOS',install,lang,home=True)
        shop=template('shop.html',lang).format(public=desks.PUBLIC, script=asset_url('shop.js'))
        page('shop.html','Магазин оболочек' if lang=='ru' else 'Desktop shop',shop,lang,home=True)


def rewrite(match, source):
    attr, ref = match.groups()
    ref = ref.replace('https://raw.githubusercontent.com/urlsafe/ArkOS/main/docs/screenshots/',
                      '../docs/screenshots/')
    if re.match(r'https://urlsafe\.github\.io/ArkOS/(apps/|[a-z]+(?:\.ru)?\.html|$)',ref):
        ref=ref.removeprefix('https://urlsafe.github.io/ArkOS/') or 'index.html'
        return f'{attr}="{ref.replace(".ru.html", ".html")}"'
    url = urlsplit(ref)
    if url.scheme or not url.path:
        return match.group()
    path = (source.parent/url.path).resolve()
    if not path.exists():
        raise ValueError(f'{source.name}: missing {ref}')
    key = path.relative_to(ROOT).as_posix()
    if key in SOURCES:
        target = SOURCES[key][0]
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


def page(filename, title, body, lang, home=False):
    ru = lang=='ru'
    menu = '' if home else ('<button class="menu" aria-expanded="false" aria-controls="chapters" '
                            f'type="button">{"Меню" if ru else "Menu"}</button>')
    page_title = (f'AArkDevelopers · {title}' if filename == 'index.html' else f'{title} · AArkDevelopers')
    html = template('page.html',lang).format(title=escape(title), page_title=escape(page_title), body=body,
        repo=REPO, version=VERSION, logo=asset_url('ark.svg'), stylesheet=asset_url('style.css'),
        menu=menu, page_class='landing' if home else 'reading', lang=lang,
        language_script=asset_url('language.js'), site_script=asset_url('site.js'),
        search='search.ru.js' if ru else 'search.js', english=filename, russian=localized(filename,'ru'))
    # Assets and USB manifests stay shared; only internal page links change.
    if ru:
        html=re.sub(r'href="([a-z]+)\.html(?=["#])',r'href="\1.ru.html',html)
    (OUT/localized(filename,lang)).write_text(html, encoding='utf8')


def render(key, search, lang, anchors=None):
    ru=lang=='ru'
    source = ROOT/(RU_SOURCES[key] if ru else key)
    filename, title = PAGES[key]
    if ru:
        title=RU_TITLES[filename]
    toc_options={'permalink':'#', 'permalink_title':'Ссылка на раздел' if ru else 'Permanent link'}
    if anchors:
        # Both editions use the existing English anchors so deep links survive language changes.
        ids=iter(anchors)
        toc_options['slugify']=lambda text,sep:next(ids)
    md = Markdown(extensions=['tables', 'fenced_code', 'codehilite', 'toc', 'sane_lists'],
                  extension_configs={'codehilite': {'guess_lang': False}, 'toc': toc_options})
    content = md.convert(source.read_text(encoding='utf8'))
    content = re.sub(r'(href|src)="([^"]*)"',lambda m: rewrite(m,source),content)
    content = content.replace('<table>', '<div class="table"><table>').replace('</table>', '</table></div>')
    sections = md.toc_tokens[0]['children']
    headings=[md.toc_tokens[0]['id'],*(h['id'] for h in sections)]
    if anchors and headings!=anchors:
        raise ValueError(f'{source.name}: match the original section order and count')
    toc = ''.join(f'<a href="#{h["id"]}">{h["name"]}</a>' for h in sections)
    for section in re.split(r'(?=<h[12] id=)', content):
        heading = re.match(r'<h[12] id="([^"]+)">(.*?)<a ',section)
        if heading:
            text = unescape(re.sub('<[^>]+>', ' ',section))
            search.append([title,unescape(heading[2]),localized(filename,lang)+'#'+heading[1],' '.join(text.split()).lower()])
    nav = ''.join(f'<a href="{url}"'+(' aria-current="page"' if url==filename else '')+
                  f'>{escape(RU_TITLES[url] if ru else name)}</a>' for url,name in PAGES.values())
    if key == 'README.md':
        content = content[content.index('<blockquote>'):]
        content = '<h1 id="'+md.toc_tokens[0]['id']+'">'+title+'</h1>'+content
    guide=template('guide.html',lang).format(nav=nav,toc=toc,content=content,repo=REPO,source=source.relative_to(ROOT).as_posix())
    page(filename,title,guide,lang)
    return headings


def check():
    for page in OUT.glob('*.html'):
        html = page.read_text(encoding='utf8')
        lang='ru' if page.name.endswith('.ru.html') else 'en'
        original=page.name.replace('.ru.html','.html')
        if f'<html lang="{lang}">' not in html or '[[' in html:
            raise ValueError(f'{page.name}: incomplete translation')
        if ('Рекомендуем использовать microsd минимум на 512 мб для приложений и других хранящихся данных' if lang=='ru' else 'microSD card of at least 512 MB') not in html:
            raise ValueError(f'{page.name}: missing microSD notice')
        for target in ('en','ru'):
            link=localized(original,target)+'?lang='+target
            if f'href="{link}" lang="{target}"' not in html:
                raise ValueError(f'{page.name}: missing language switch to {target}')
        for ref in re.findall(r'(?:src|href)="([^"]+)"',html):
            url=urlsplit(ref)
            if url.scheme:
                continue
            if url.path.endswith('.html') and not url.query and url.path.endswith('.ru.html')!=(lang=='ru'):
                raise ValueError(f'{page.name}: language changed at {ref}')
            path = OUT/url.path if url.path else page
            if not path.is_file() or (url.fragment and f'id="{url.fragment}"' not in path.read_text(encoding='utf8')):
                raise ValueError(f'{page.name}: broken link {ref}')


def verify_published(base='https://urlsafe.github.io/ArkOS/'):
    """Check the device URLs against the local site and the web installer's own digests."""
    def get(path, limit):
        for attempt in range(3):
            try:
                with urlopen(base+path, timeout=45) as response:
                    data = response.read(limit+1)
                    if response.status!=200 or response.url!=base+path or len(data)>limit:
                        raise ValueError(f'Unexpected response: {path}')
                    return data
            except HTTPError as error:
                error.close()
                if attempt==2 or error.code not in (502,503,504):
                    raise
                print(f'{path}: HTTP {error.code}, retrying', flush=True)

    for lang in ('en','ru'):
        for name in ('index.html','overview.html','install.html','shop.html'):
            filename=localized(name,lang)
            page=get(filename, 256*1024).decode('utf8')
            if f'<html lang="{lang}">' not in page or 'class="wrap languages"' not in page:
                raise ValueError(f'Missing {lang} interface: {filename}')
        index='search.ru.js' if lang=='ru' else 'search.js'
        if get(index, 2<<20).decode('utf8').replace('\r\n','\n')!=(OUT/index).read_text('utf8'):
            raise ValueError(f'Outdated search index: {index}')
        print(f'{lang}: pages and search index verified')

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
    for name in ['style.css','site.js','language.js','ark.svg','shop.js','install.js']:
        shutil.copy2(ASSETS/name, OUT/name)
    for name in ['Poppins-SemiBold.ttf','Poppins-OFL.txt']:
        shutil.copy2(ROOT/'tools/fonts'/name, OUT/name)
    shutil.copytree(ROOT/'docs/screenshots',OUT/'screenshots')
    css=HtmlFormatter(style='github-dark').get_style_defs('.codehilite')
    (OUT/'syntax.css').write_text(css, encoding='utf8')
    distribution()
    anchors={}
    for lang in ('en','ru'):
        search=[]
        body = template('hero.html',lang).format(**wordmark(), version=VERSION, release=REPO+'/releases')
        page('index.html', 'ArkOS и CYD Studio' if lang=='ru' else 'ArkOS & CYD Studio', body,lang,home=True)
        for key in PAGES:
            anchors[key]=render(key,search,lang,anchors.get(key))
        index='search.ru.js' if lang=='ru' else 'search.js'
        (OUT/index).write_text('const sections = '+json.dumps(search,ensure_ascii=False)+';',encoding='utf8')
        print(f'{lang}: {len(PAGES)+3} pages, {len(search)} searchable headings.')
    check()
    print('Local links verified.')


if __name__=='__main__':
    main()
