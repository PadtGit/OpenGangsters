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

* The city view's ground and building atlas (`locations.tyl`) when the zoom is above 1.0. At zoom 1 the original
  art is used, because a 2x tile can only add detail when the picture is magnified.
* The front-end menu: page backdrops (`Graphics/Menu/<name>.png`, same name as the BMP), the menu buttons and
  flags (`Menu Buttons.spr@menu-bmp-palette/frame_NNNN.png`, `Flags.spr@menu-bmp-palette/...`) and `Sprites.spr`
  frames drawn through the stretch blit. With a pack active the menu renders at the window's own size instead of
  800x600, so the 2x art is used.
* `maptiles.tyl` is loaded too, ready for the views that will use it.

Not yet: the in-game book and HUD, people and vehicles.

The pack is made from your own copy of the game. It is not part of this repo and must not be committed or shared.
