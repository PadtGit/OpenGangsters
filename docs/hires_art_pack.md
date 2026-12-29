# Optional 2x art pack

OpenGangsters can draw 2x-resolution art when you zoom the city view in. It is off by default and changes nothing
until you point it at a pack folder with the `OG_HIRES_DIR` environment variable (Windows example:
`set OG_HIRES_DIR=D:\path\to\pack`, then start `OpenGangsters.exe`).

Anything the pack does not have falls back to the original art, so a partial pack is fine.

## Layout

The pack mirrors the game folder. Each bank is a folder named after the original file, holding one RGBA PNG per
tile at exactly 2x the tile size (alpha 0 = transparent):

    <pack>/Graphics/Map Graphics/locations.tyl/tile_0000.png     (64x64 for a 32x32 tile)
    <pack>/Graphics/Map Graphics/maptiles.tyl/tile_0000.png

The number is the tile's index in the original bank. A PNG that is missing or not exactly 2x is ignored.

## What it covers today

Art is linked at start-up and each PNG is read the first time it is drawn enlarged, so a big pack costs no
start-up time or memory until used.

* City view: the ground/building atlas (`locations.tyl`), street furniture and vehicles
  (`VehicleAndStreetFurnitureSprites.dat/frame_NNNNN.png`, number = sprite descriptor index), people
  (`PeopleSprites.dat/...`, same rule) and fire decals (`Damage.dat/...`). Used when the zoom is above 1.0;
  at zoom 1 the original art is used, because a 2x image only adds detail when magnified. Gang-coloured
  markers keep the original art, since they are recoloured at run time.
* Every `.spr` bank under `Graphics/` (menu, book, HUD, window chrome): `<name>.spr/frame_NNNN.png`, used when the
  UI draws the sprite larger than its original size. Menu banks that the game decodes with a page BMP's
  palette use `<name>.spr@menu-bmp-palette/`.
* Menu page backdrops: `Graphics/Menu/<name>.png` (same name as the BMP).
* With a pack active, the menu and the book render at the window's own size instead of 800x600 / 1024x768.

Not yet: text (the pixel font draws as before) and the HUD at its smallest scale.

The pack is made from your own copy of the game. It is not part of this repo and must not be committed or shared.
