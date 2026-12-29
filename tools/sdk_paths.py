"""Keep the local home directory out of Arduino HAL assertion messages."""
from pathlib import Path

Import('env')  # supplied by PlatformIO


def sdk_file(build, source):
    sdk = Path(build.PioPlatform().get_package_dir('framework-arduinoespressif32'))
    # On Windows the compiler emits C:/... for the source and /C:/... for headers.
    prefixes = {sdk.as_posix(), '/' + sdk.as_posix().lstrip('/')}
    flags = [f'-fmacro-prefix-map={p}=arduino-esp32' for p in sorted(prefixes)]
    return build.Object(source, CFLAGS=build.get('CFLAGS', []) + flags)


env.AddBuildMiddleware(sdk_file, '*esp32-hal-*.c')

if env.GetProjectOption('custom_desktop') == 'Installer':
    folder = Path(env.subst('$BUILD_DIR')) / 'generated'
    folder.mkdir(parents=True, exist_ok=True)
    source = Path(env.subst('$PROJECT_DIR')) / 'desktops'
    header = folder / 'Recovery.h'
    code = ''
    for var, name in [('recovery','minimalaurora'), ('easywave','easywave')]:
        data = (source/(name+'.adesk')).read_bytes()
        code += f'static const char {var}[] = "' + ''.join(f'\\x{b:02x}' for b in data) + '";\n'
    if not header.exists() or header.read_text() != code:
        header.write_text(code, encoding='ascii')
    env.Append(CPPPATH=[str(folder)])
