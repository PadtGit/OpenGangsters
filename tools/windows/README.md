# Build and test the 2x art branch on Windows

`setup-and-build.ps1` installs the C++ build tools if they are missing, builds this branch in its own folder, and
writes two launchers (with and without the 2x art pack). Everything stays under
`D:\Game_AI\Gangsters\_og_build`; an installed OpenGangsters and the original game files are never changed.

## 1. Run the script
1. Save the script on the PC: open
   <https://raw.githubusercontent.com/PadtGit/OpenGangsters/claude/project-thread-a2l3n4/tools/windows/setup-and-build.ps1>
   and save as `setup-and-build.ps1` (or `git clone` the branch and use it from there).
2. Open **PowerShell as administrator** (needed once, for the build tools installer).
3. `powershell -ExecutionPolicy Bypass -File .\setup-and-build.ps1`

Steps it runs (each is skipped when already done, so re-run it after a reboot or failure):
1. Checks `D:\Game_AI\Gangsters\Graphics` exists and `git` works.
2. If the Visual Studio C++ tools are missing, downloads Microsoft's `vs_BuildTools.exe` and installs *Desktop
   development with C++* with its recommended parts (MSVC, Windows SDK, CMake). About 6-8 GB, 10-30 minutes.
   (winget is not used: on HELIOS it was only the Store stub.)
3. Clones branch `claude/project-thread-a2l3n4` into `_og_build\src` (re-runs pull updates).
4. Configures with CMake (multiplayer and tests off) and builds `OpenGangsters.exe` (RelWithDebInfo). The first
   configure downloads SDL3 from GitHub.
5. Copies the build to `_og_build\run` and writes `run-2x.cmd` and `run-original.cmd`.

Parameters if paths differ: `-GameRoot`, `-PackRoot`, `-MixRoot`, `-WorkRoot`, `-Branch`.

## 2. Test
- `run-2x.cmd` sets `OG_HIRES_DIR` to the upscaled folder. The console prints lines such as
  `[hires] Graphics/Map Graphics/locations.tyl: 3103 tiles linked`. No such lines means the pack path is wrong.
- `run-2x-mix.cmd` is the same with the mix pack (A look for buttons and icons, B for terrain and buildings) from
  `D:\Game_AI\Gangsters\_upscale_pilot\full_mix`. It is written even if that folder doesn't exist yet and just says so.
- `run-original.cmd` is the same build without the pack, for comparison.
- Check the main menu (backdrop, buttons), then start a game and **zoom in** on the city (2x tiles, people and cars
  only show when zoomed in), then open the management book.
- Take the same screenshots with both launchers. Saves and settings go to `_og_build\run`.

## 3. If something fails
- Keep the script's error text, or `log.txt` from `_og_build\run`.
- A crash or black window with the pack but not with `run-original.cmd` is a bug in the patch: keep both logs.
- To remove everything, delete `D:\Game_AI\Gangsters\_og_build`. The build tools stay installed (remove them under
  Apps > Visual Studio Build Tools if you want).
