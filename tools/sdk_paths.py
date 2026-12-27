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
