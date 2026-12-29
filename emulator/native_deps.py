"""Pinned PICSimLab QEMU libraries for Linux x64 and macOS ARM64.

No downloaded program is executed. Only the named library files are extracted.
macOS upstream binaries require macOS 26; the UI previews have no such dependency.
"""
from hashlib import sha256
from pathlib import Path
import platform
import shutil
import subprocess
import sys
import tempfile
from urllib.request import urlopen

HERE = Path(__file__).resolve().parent
WORK = HERE.parent/'.pio/native-deps'
BASE = 'https://github.com/lcgamboa/picsimlab/releases/download/v0.9.3/'
PACKAGES = {
    'linux': ('PICSimLab_0.9.3_260920_Ubuntu_22.04.5_LTS_amd64.deb',
              '1862c3e78e99d427b854083d7ce1ab4a3e86023348150bdb695bc381f72921f1', {
                  'libqemu-xtensa.so': '7093c53f5a2be82e6b0a4b6488c923a4982e09b7ac3ab412bee575ffe4ba9e1d'}),
    'darwin': ('PICSimLab_0.9.3_260920_macOS_26.6.2_arm64.dmg',
               '46cae7379b3828d771feefcaeb040f87d02ffbd5bd160dcda6152c8fa14b8b00', {
                   'libqemu-xtensa.dylib': 'f9093550d573be7238ed65d6c602d711efbd24af0a8dc3150ab5e0586c9dae07',
                   'libgcrypt.20.dylib': '0b6e920dc31a8d997ccbccc06c24999376d91c4e8ffddee776dd05104a3f77ff',
                   'libglib-2.0.0.dylib': '2ad3eac7c82294f07870877c3494d539dd46e6aa1b8ced169bde7afd5d7fb061',
                   'libgpg-error.0.dylib': 'acbdd723d7c7b9b9460be94a735365b6c3fabd6ee4808faf50f50e82c5d22fbb',
                   'libintl.8.dylib': 'ff50f35bf6ffd5aea8b9d7024e9d77d864b10c640ad2dc93f7979c976bd093c5',
                   'libpcre2-8.0.dylib': '3ef77556d8e0f749d3d58e0ee9d1637c95c401ae15b1d23a9b609c97a3aef79a'}),
}


def checked(path, expected):
    if sha256(path.read_bytes()).hexdigest()!=expected:
        raise ValueError('Unexpected SHA-256: '+str(path))


def prepare(fetch):
    if sys.platform not in PACKAGES:
        raise ValueError('No native QEMU package for '+sys.platform)
    machine = platform.machine().lower()
    if machine not in (('x86_64','amd64') if sys.platform=='linux' else ('arm64','aarch64')):
        raise ValueError('No pinned QEMU package for '+sys.platform+'/'+machine)
    name, digest, libraries = PACKAGES[sys.platform]
    WORK.mkdir(parents=True,exist_ok=True)
    package = WORK/name
    if not package.is_file():
        if not fetch:
            raise ValueError('Run emulator/build.py --fetch to obtain native QEMU')
        with urlopen(BASE+name,timeout=120) as response:
            data = response.read((80<<20)+1)
        if len(data)>80<<20 or sha256(data).hexdigest()!=digest:
            raise ValueError('Unexpected PICSimLab package: '+name)
        package.write_bytes(data)
    checked(package,digest)
    out = HERE/'vendor/qemu'
    out.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=WORK) as temp:
        root = Path(temp)
        if sys.platform=='linux':
            subprocess.run(['dpkg-deb','--extract',package,root],check=True)
            paths = [root/'usr/lib/picsimlab/qemu'/n for n in libraries]
            for source in paths:
                checked(source,libraries[source.name])
                shutil.copyfile(source,out/source.name)
        else:
            mount = root/'volume'
            mount.mkdir()
            subprocess.run(['hdiutil','attach','-readonly','-nobrowse','-mountpoint',mount,package],check=True)
            try:
                base = mount/'PICSimLab.app/Contents/lib'
                for n in libraries:
                    source = base/('picsimlab/qemu' if n.startswith('libqemu') else '')/n
                    checked(source,libraries[n])
                    shutil.copyfile(source,out/n)
            finally:
                subprocess.run(['hdiutil','detach',mount],check=True)
            # Replace upstream @rpath dependencies, without relying on Homebrew
            # paths or environment variables in a Finder-launched application.
            for n in libraries:
                path = out/n
                path.chmod(0o755)
                deps = subprocess.check_output(['otool','-L',path],text=True)
                args = ['install_name_tool','-id','@loader_path/'+n]
                for other in libraries:
                    if '@rpath/'+other in deps:
                        args += ['-change','@rpath/'+other,'@loader_path/'+other]
                subprocess.run([*args,path],check=True)
                subprocess.run(['codesign','--force','--sign','-',path],check=True)
    provenance = ('PICSimLab QEMU 0.9.3, upstream release package:\n'+BASE+name+'\nSHA-256 '+digest+
                  '\nQEMU: GPL-2.0, https://github.com/lcgamboa/qemu/tree/picsimlab-esp32\n'
                  'PICSimLab: https://github.com/lcgamboa/picsimlab/tree/v0.9.3\n'
                  'macOS loader paths are rewritten to @loader_path and locally ad-hoc signed.\n'
                  'Bundled macOS dependencies: GLib, libintl, libgcrypt, libgpg-error, PCRE2.\n'
                  'See THIRD_PARTY.md in the source tree for licenses and source locations.\n')
    (out/'NATIVE-SOURCE.txt').write_text(provenance,encoding='utf8')
    (out/'native.sha256').write_text(''.join(sha256((out/n).read_bytes()).hexdigest()+'  '+n+'\n'
                                            for n in libraries),encoding='ascii')
    print('Verified native PICSimLab libraries:',sys.platform)


if __name__=='__main__':
    prepare('--fetch' in sys.argv)
