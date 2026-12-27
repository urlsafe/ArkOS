"""Run the virtual CYD tests one VM at a time on Windows. Optional arguments: environment names."""
from pathlib import Path
import argparse
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]


def profiles():
    for ma in (False, True):
        for board in ('cyd', 'e32r28t'):
            for panel in ('ili9341','st7789'):
                env = f'{board}_{panel}'
                if ma:
                    env = 'ma_' + env if board == 'e32r28t' else ('ma' if panel == 'ili9341' else 'ma_st7789')
                name = 'ArkOS-' + ('MA-' if ma else 'Aurora-') + ('e32r28t-' if board == 'e32r28t' else '') + panel
                options = ['--noise', '24']
                if ma:
                    options.append('--ma')
                if board == 'e32r28t':
                    options.append('--e32r28t')
                if panel == 'st7789':
                    options.append('--st7789')
                options.append('--typing' if env in ('cyd_ili9341', 'ma') else '--smoke')
                yield env, (name, options)
    yield 'minimal', ('ArkOS-Minimal-ili9341', ['--minimal'])


def main():
    boards = dict(profiles())
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('environments', nargs='*', help=', '.join(boards))
    parser.add_argument('--out', type=Path, default=ROOT/'.pio/screenshots/boards')
    args = parser.parse_args()
    for env in args.environments:
        if env not in boards:
            parser.error(f'unknown board: {env}')
    failed = []
    for env in args.environments or boards:
        name, opts = boards[env]
        test = subprocess.run([sys.executable, '-X', 'utf8', ROOT/'tools/test_cyd.py', ROOT/'emulator',
                               ROOT/'dist'/(name+'.bin'), '--out', args.out.resolve()/env, *opts])
        if test.returncode:
            failed.append(env)
    if failed:
        sys.exit('Failed: ' + ', '.join(failed))


if __name__ == '__main__':
    main()
