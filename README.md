# Turok 2: Recompiled

> **Made with AI.** Almost all of the code, documentation and tests in this repo were written by AI agents
> (Claude), directed and play-tested by a person. None of it is offered to the upstream projects it builds on, which
> don't take AI-written code.

A native PC port of the N64 *Turok 2: Seeds of Evil* (USA), made by static recompilation
([N64Recomp](https://github.com/N64Recomp/N64Recomp) + [N64ModernRuntime](https://github.com/N64Recomp/N64ModernRuntime) +
[RT64](https://github.com/rt64/rt64), with [RecompFrontend](https://github.com/N64Recomp/RecompFrontend)'s launcher
and menus): the game's own MIPS code translated to C and run natively, with RT64 drawing it. It is not an emulator. No
decompilation of the game exists, so its functions are found in the ROM's code, and what the Turok games share (the
code they run through the TLB, the finder, the libultra the runtime lacks) is in
[turok-engine](https://github.com/n64hub/turok-engine), this repo's `lib/turok-engine`.

The repo holds no ROM, no asset from the game and no data extracted from it: you supply your own ROM, and nothing in
git or CI is made from one except the symbol names, addresses and sizes in `syms/` and where the code is in the ROM
(`syms/layout.toml`).

**Status:** released for Windows and Linux (`releases/`). The desktop build plays from boot through the menus and the
opening scenes into the first level, the Port of Adia, with sound, and keyboard, mouse and gamepad input, and up to
four players each on a pad of their own. The game hasn't been played past the Port of Adia yet. The same game plays in
a browser through WebGPU, at [n64hub.com/turok-2](https://n64hub.com/turok-2/) (`docs/web.md`).

## Playing

- **Widescreen:** in a window wider than 4:3 the level reaches the window's edges, its HUD (the health counter and
  what goes with it) sits at the window's sides, and the border the game draws round its 4:3 screen is left out
  (lib/turok-engine's `docs/widescreen.md`). The game culls what's outside its view; that view is widened to 21:9, so
  in a window wider than that the outer edges may show things appearing late.
- **Fog and Draw Distance:** the Graphics tab's Fog, Off, takes the fog away; On is the game as it was made. Its Draw
  Distance, Far, draws all of the level the game has loaded, where the console leaves out whole pieces of it its fog
  would hide, and with Fog off draws the world four times as far before it ends, which may cost some speed. Normal
  draws what the console does. What the game hasn't loaded yet (a level comes in parts) still isn't drawn.
- **Field of View:** the Graphics tab's Field of View widens (up to 150%) or narrows (down to 70%) the game's own view,
  which the game sets per area of a level; cinematics keep the game's own, and the weapon in Turok's hands its own
  look. **MS Anti-Aliasing** goes up to 8X, where the GPU can take it.
- **Smooth motion:** the game runs at its own rate and RT64 draws the frames in between at the display's (the Graphics
  tab's Framerate; Original shows the game's own).
- **Controls**, all rebindable on the Controls tab:

  | | Keyboard and mouse | Controller |
  |---|---|---|
  | Move and strafe | W A S D | left stick |
  | Look | mouse, or the arrow keys | right stick |
  | Fire | left mouse button, or Left Ctrl | right trigger |
  | Jump | Space | bottom face button, or the left trigger |
  | Change weapon | Q and E | the shoulder buttons |
  | Map | Tab | top face button |
  | Pause | Enter | Start |

  The mouse turns and looks as the right stick does, on from the first start (General, Mouse Sensitivity, 50%; 0
  turns it off and leaves the cursor free). How fast the right stick turns is General's Stick Sensitivity (100% is
  the game's own), and how far it goes before it turns is Joystick Deadzone. The stick's look up and down stays where
  the stick leaves it; General, Look Spring, Original makes it spring back level as on the console.

  How fast you walk is General's Movement Speed: 100% is the game's own, up to 200%.

  The game starts at its title, past the Controller Pak's wait, the legal screen, the Expansion Pak's screen and the
  logos, about 4 s after it is opened (General, Skip Intro, on), and Start (Enter) skips a cinematic.

## The ROM

*Turok 2: Seeds of Evil* (USA, revision 1.0), as a big-endian `.z64` of 32 MiB with SHA-1
`fb0400f21e3f043939ab56500c7b12a3231006f1`. Other regions and revisions are not supported.

## Building

You need that ROM at `roms/turok2.us.z64`. On Windows: LLVM's clang-cl, CMake 3.31 and Ninja, and a clang with a
MIPS backend plus ld.lld for `patches/` (WSL's will do). On Linux: `clang lld libsdl2-dev libgtk-3-dev
libfreetype-dev`, CMake 3.31 and Ninja.

From the repo's root in a bash shell:

```sh
git -c core.longpaths=true submodule update --init --recursive   # paths past Windows' 260 characters
bash tools/recompile.sh -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl   # the game's code as C
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
      -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl \
      -DPATCHES_C_COMPILER=<MIPS clang> -DPATCHES_LD=<ld.lld>
ninja -C build Turok2Recompiled
```

On Linux, the same with `clang` and `clang++`. `tools/recompile.sh` builds N64Recomp from the submodule the first
time, then translates the game. Run `build/Turok2Recompiled` from the repo's root, pick the ROM with Load ROM, then
Start Game.

`syms/` is written from the ROM by `python3 lib/turok-engine/tools/gen_syms.py` (it needs `pip install spimdisasm`);
run it again only when the engine's finder or `syms/names.toml` changes.

`tools/save_plan.txt` and `tools/load_plan.txt` are the save check's plans, played by machine on the Linux build: a
save made in the game's own menu, the program quit and started again in the same folder with `saves/` and its files
behind symlinks, the save loaded and found in the game's memory, and a second save written through the links. Their
headers say what each step does.

## Releases

Each release is built where the ROM is, by `tools/release.sh` (its header says how), from the merge commit of a pull
request titled "Release v<version>" that bumps `version_string` in `src/main/main.cpp` and moves `releases/next.md`,
where each change adds what the player gets, to `releases/v<version>.md`, the release's notes.

## Thanks

Thanks to [drencoss](https://github.com/drencoss) and [gtxbru](https://github.com/gtxbru) for testing it and
reporting what they found, from crashes and input lag to the weapon menu, the map and the sound.

## License

GPL-3.0. The game itself is not included and belongs to its owners.
