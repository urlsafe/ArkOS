"""Compare static LCD pixels across all CYD profiles after test_boards.py (Pillow)."""
import argparse
from pathlib import Path
from PIL import Image, ImageChops
from test_boards import ROOT, profiles


def screen(folder, name, ma):
    with Image.open(folder/(name+'.png')) as png:
        assert png.size==(640,480)
        image = png.convert('RGB')
    # The screenshots are 2x. Mask only the RTC and date in each desktop.
    if name in ('installer','setup','network-key','rejected','check','arkos','hi','first-setup'):
        return image
    if name.endswith('-alerts'):
        image.paste(0,(20,90,220,168))
        return image
    image.paste(0, (440,420,562,472))
    if name in ('offline-reboot','aurora','aurora-restored'):
        image.paste(0, (430,30,640,190))
    elif name in ('minimal-aurora','ma-restored'):
        image.paste(0,(16,188,628,273))
    elif name != 'settings':
        if ma:
            image.paste(0, (436,90,640,166))
            image.paste(0, (20,200,340,250))
        else:
            image.paste(0, (430,74,640,220))
    return image


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out',type=Path,default=ROOT/'.pio/screenshots/boards')
    args = parser.parse_args()
    for env, (_, opts) in profiles():
        if '--smoke' not in opts:
            continue
        if '--installer' in opts:
            for name in ('check','arkos','hi','first-setup','installer','setup','network-key','minimal-aurora','ma-alerts','ma-restored',
                         'aurora','aurora-alerts','aurora-restored','rejected','offline-reboot'):
                diff = ImageChops.difference(screen(args.out/'arkos',name,False),screen(args.out/env,name,False))
                assert not diff.getbbox(), (env,name,diff.getbbox())
            print(f'{env}: Installer, Wi-Fi, rejected update and offline boot match arkos')
            continue
        ma = '--ma' in opts
        reference = 'ma' if ma else 'cyd_ili9341'
        for name in ('home','home-alerts','home-restored','settings'):
            expected = screen(args.out/reference,name,ma)
            actual = screen(args.out/env,name,ma)
            diff = ImageChops.difference(expected,actual).getbbox()
            assert not diff, (env,name,diff)
        print(f'{env}: Home, notifications, restored desktop and Settings match {reference}')


if __name__=='__main__':
    main()
