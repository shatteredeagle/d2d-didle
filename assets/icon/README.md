# icon

d2d's icon and the launcher's banner, and where each file is used.

## Change it

1. Edit `d2d.svg` (the banner `hero.png` is a standalone original).
2. Re-render the files in the table below from it (rsvg-convert,
   ImageMagick, macOS iconutil). The exact commands weren't recorded:
   match each file's size and format as listed.
3. Re-run `cmake -S . -B build`: `d2d.bmp` is baked into d2d at configure.

## Licence

`d2d.svg` (embeds `d2d.png`), `d2d.png`, `d2d.bmp`, `d2d.ico`, `d2d.icns` and `hero.png` are original pixel art made for d.idle (GPL-3.0-or-later, like the rest). 
## The files

The rest are rendered from it (rsvg-convert, ImageMagick, macOS iconutil):

| file | used by |
|---|---|
| `d2d.icns` | D2D.app (macOS bundle icon), inset to the 824/1024 macOS grid |
| `d2d.ico` + `d2d.rc` | d2d-launcher.exe, d2d.exe (Windows) |
| `d2d.png` (256) | the launcher's window icon (Qt resource) |
| `d2d.bmp` (64, BMP4 with alpha) | d2d's window/dock icon (SDL_LoadBMP, embedded at configure) |
| `android/` (res tree: `mipmap-*`, `values`) from `d2d.icns` (`android-icon.py`) | the Android APK's adaptive launcher icon: foreground, monochrome (themed icons), background `#1e1b1b` |
| `hero.png` (1120 wide) | the launcher's banner, 2x its 560 px width |

`steam-*.png` (capsule 600x900, wide 920x430, hero 1920x620, logo) are the pixel icon `d2d.png` centred on a dark background (logo: transparent), made for d.idle; the old per-file svg masters and `steam-render.sh` were removed.
