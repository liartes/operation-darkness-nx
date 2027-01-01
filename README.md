<h1 align=center>operation-darkness-nx</h1>

<p align=center><b>An unofficial, fan-made Nintendo Switch port of the Xbox 360 game Operation Darkness (2008).</b></p>

> [!IMPORTANT]
> operation-darkness-nx is a non-commercial fan project. It is not affiliated with, endorsed by or supported by
> Success, Atlus, Microsoft or Nintendo. It contains no game files: it runs only with your own copy of the game.
> Please don't ask the game's publishers for help with it.

It's not an emulator. The PowerPC code of the game's `default.xex` is statically recompiled to C++ with
[ReXGlue](https://github.com/rexglue/rexglue-sdk) and compiled for the Switch. The game is drawn by
[reNut](https://github.com/masterspike52/reNut)'s Direct3D-level renderer on deko3d, the Switch's native graphics
API, and the console translates the game's shaders itself: nothing has to be prepared on a computer.

> [!NOTE]
> You need your own copy of Operation Darkness for Xbox 360 (USA release): a disc image (ISO) made from your disc.

## What you need

- A Nintendo Switch running custom firmware ([Atmosphère](https://github.com/Atmosphere-NX/Atmosphere)).
- A disc image of Operation Darkness (USA), made from your own disc. Only the USA release has been tested.
- About 5 GB free on the SD card (4.6 GB of game files, plus the prepared shaders and your saves). FAT32 and
  exFAT both work: no game file is larger than 4 GB.
- [Python 3](https://www.python.org) on your computer, to extract the game files from the disc image (or any Xbox
  360 ISO extraction tool that keeps the folder layout).
- [Sphaira](https://github.com/ITotalJustice/sphaira), to create a Home menu icon (forwarder) for the game.

## How to install

1. Extract `operation-darkness-nx-<version>.zip` to the root of your SD card. You get
   `sdmc:/switch/operation-darkness-nx/operation-darkness-nx.nro`.
2. Extract the game files from your disc image with [`tools/extract_xiso.py`](tools/extract_xiso.py) (a single
   Python file with no dependencies, also in the zip, in `switch/operation-darkness-nx/tools/`):

   ```sh
   python3 extract_xiso.py "Operation Darkness (USA).iso" game_root
   ```

   Then copy the `game_root` folder into `sdmc:/switch/operation-darkness-nx/`. You should get
   `sdmc:/switch/operation-darkness-nx/game_root/default.xex`, next to the game's other files and folders.
3. In Sphaira, select `operation-darkness-nx.nro` and choose **Install Forwarder**. This creates a Home menu icon.
4. Start the game from that icon, **twice**: on the first launch, the game sets up its forwarder so that it can use
   all four CPU cores, which takes effect from the next launch. Quit with the Home button and start it again.

   You can also start the game by holding **R** while starting any installed game (title override), but it then
   gets only three CPU cores. Launching from the Album (applet mode) is not supported.

On the first launch, the console does two things, each behind a screen with a progress bar. Please do not turn it off
meanwhile:

- it compares your game files with the original disc's, and tells you which ones are missing or different;
- it finds the game's shaders in your files and prepares them for its GPU.

It takes about eight minutes on a Switch Lite. Then the game starts, and the next launches skip both steps.

Your folder then looks like this:

```text
/switch/operation-darkness-nx/
  operation-darkness-nx.nro
  opdarkness.toml             (optional settings, written on the first launch)
  game_root/                  (the game files, from your disc image)
  opdarkness/                 (your saves)
  deko3d_shaders.bin, ...     (the prepared shaders)
  files_checked.txt           (your game files were found right)
  logs/                       (log files)
```

### Updating from an earlier version

Replace `operation-darkness-nx.nro` with the new one, and keep everything else. Your game files, saves and settings stay
where they are, and the Home menu icon still works.

On the first launch after updating from 1.0.0, the console checks the game files and prepares the shaders once more, as
on a first installation.

## Controls

The A, B, X and Y buttons follow their letters, like in Switch games, not their positions on the Xbox 360 controller. The
menus and the tutorials show the Switch buttons. The player's name is typed with the Switch keyboard.

Any controller connected to the console plays the game.

Hold **A + B + X + Y + L + R** to open the settings menu over the game.

## Settings

You don't need to change anything to play. The settings menu (see above) has the graphics and the controls. They are saved in
`opdarkness.toml`, next to `operation-darkness-nx.nro`, which you can also edit on a computer. Delete the file to get the
original settings back.

The picture is drawn at 720p, and the resolution goes down in steps while the console does not keep up, so that the game
stays smooth.

In handheld mode the port asks the system for the official 460.8 MHz GPU profile, which is not an overclock. During loading
screens it uses the system's own CPU boost mode, like the console's own games. Overclocking is your choice and is not needed.

## Known issues

- Docked (TV) mode has not been tested: the port was played in handheld mode only.
- The first time a new effect appears, something can be missing on screen for a fraction of a second. The most common
  ones are prepared during the installation.

## Reporting a problem

- **A message about the game files at the start** names the files that are missing or different. Copy them to the SD card
  again; if the message comes back, extract them again from your disc image.
- **Something else?** Open an issue with what happened and where in the game, the version of the port, your console's
  model, and the newest file of `sdmc:/switch/operation-darkness-nx/logs/`. If the game closed, add
  `logs/rex/rex_crash.log` if it is there. Please never attach game files.

## Building from source

The build runs on Linux and is not a one-command build. This repository holds the whole source: the application (`app/`),
the ReXGlue SDK with its Switch layer and the code generator (`sdk/`), the shader translator (`shaders/`) and the tools
(`tools/`). You also need:

- **clang 20**, CMake, Ninja, Python 3 with `xxhash` and the `zstd` command;
- **Docker**, with the `devkitpro/devkita64` image;
- [SPIRV-Cross](https://github.com/KhronosGroup/SPIRV-Cross) (tag `vulkan-sdk-1.4.304.0`) and the Linux release of
  [DXC](https://github.com/microsoft/DirectXShaderCompiler) (1.8.2505.1), in `~/workspace/_tools/`, and the Vulkan
  headers ([`tools/linux/env.sh`](tools/linux/env.sh) has the paths, all of them can be changed);
- **your own game files**, extracted with `tools/extract_xiso.py`, in the folder `OD_JEU` names. The recompiled game code is
  generated on your computer from your `default.xex`, and is never distributed.

Then, in this order:

```sh
tools/linux/setup_tools.sh      # the code generator and the shader tools, once
tools/linux/codegen.sh          # the game's code, from your default.xex
tools/linux/build_switch.sh --reconfigurer -DBANJO_RENUT_RELEASE_SHADERS=ON
```

The `.nro` is `app/out/switch/renut.nro`. The one of the releases is also built with link-time optimization and with a
profile recorded while playing (`-DBANJO_SWITCH_LTO=ON -DBANJO_PGO=use`, see
[docs/building.md](docs/building.md) and [`tools/linux/pgo_fusion.sh`](tools/linux/pgo_fusion.sh)). The profile comes from
the game, so it is not in this repository: a build without it plays the same, only a little slower.

This port is made from [renut_nx_ultimate_base](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base), whose
documentation is in `docs/`. What belongs to Operation Darkness is in `app/src/opdarkness/`, `app/renut_config.toml`,
`app/opdarkness_switch_defaults.toml` and `tools/linux/`; [docs/ultimate-sync.md](docs/ultimate-sync.md) (in French) lists
every difference with the base.

## Acknowledgements

This port would not exist without the work of these projects and their developers. Thank you!

**The foundations of the port**

- [renut_nx_ultimate_base](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base) by ChanseyIsTheBest: the base this
  port is made from, with the fixes and optimizations of all the ports listed in its documentation, and the
  ports it grew from, [sa2-nx](https://github.com/ChanseyIsTheBest/sa2-nx),
  [renut-nx](https://github.com/ChanseyIsTheBest/renut-nx) and [rr6-nx](https://github.com/ChanseyIsTheBest/rr6-nx).
- [reNut](https://github.com/masterspike52/reNut) by masterspike52: the Direct3D-level renderer the game is drawn
  with.
- [NFSMW-NX](https://github.com/StevensND/nfsmw-nx) by StevensND: the Switch layer and toolchain the ports above
  build on, and the deko3d shader path through SPIRV-Cross.
- [masseffect-nx](https://github.com/nebadasSwifty/masseffect-nx) by NebadasSwifty: the structure of the application and
  the CPU enhancement framework.
- masagrator: the packed program file, and the idea of drawing without a separate render thread.
- [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk) by Tom Clay and
  [Xenia](https://github.com/xenia-project/xenia) by Ben Vanik and the Xenia contributors: the static recompiler,
  the Xbox 360 runtime and the research behind them.
- [plume](https://github.com/renderbag/plume) by renderbag, with the deko3d back end of the ports above;
  [XenosRecomp](https://github.com/hedge-dev/XenosRecomp) by hedge-dev; [uam](https://github.com/devkitPro/uam) by
  fincs: the graphics layer, the Xenos shader translator and the deko3d shader compiler.
- [torchlight-nx](https://github.com/liartes/torchlight-nx) and [ds2-nx](https://github.com/liartes/ds2-nx): the method, the
  first-launch screens and the Switch button pictures.

**Switch homebrew**

- [Atmosphère](https://github.com/Atmosphere-NX/Atmosphere), [libnx](https://github.com/switchbrew/libnx),
  [deko3d](https://github.com/devkitPro/deko3d) and [devkitPro](https://github.com/devkitPro): the custom firmware,
  the Switch library, the graphics API and the toolchain. [Sphaira](https://github.com/ITotalJustice/sphaira): the
  forwarders.

**Libraries**

- [glslang](https://github.com/KhronosGroup/glslang), [SPIRV-Tools](https://github.com/KhronosGroup/SPIRV-Tools)
  and [SPIRV-Cross](https://github.com/KhronosGroup/SPIRV-Cross): the game's shaders translated on the console.
- [Dear ImGui](https://github.com/ocornut/imgui): the first-launch screens and the settings menu.
- [FFmpeg](https://github.com/FFmpeg/FFmpeg) and [libmspack](https://github.com/kyz/libmspack): audio
  decoding and decompression in the runtime.
- [fmt](https://github.com/fmtlib/fmt), [spdlog](https://github.com/gabime/spdlog),
  [toml++](https://github.com/marzer/tomlplusplus), [xxHash](https://github.com/Cyan4973/xxHash),
  [SIMDe](https://github.com/simd-everywhere/simde), [o1heap](https://github.com/pavel-kirienko/o1heap),
  [utfcpp](https://github.com/nemtrif/utfcpp) and [CLI11](https://github.com/CLIUtils/CLI11).

## Legal

operation-darkness-nx is an unofficial, non-commercial fan project, with no affiliation with Success, Atlus,
Microsoft, Nintendo or the current owners of Operation Darkness. Operation Darkness is a trademark of its respective
owner, used here only to say which game this port works with. This repository contains no assets or program code
from the original game. The `.nro` contains the game's program code, recompiled, but no game data: users must provide
their own legally obtained copy, whose files they copy to their own console. The `.nro`'s icon is the game's cover
art, which belongs to its owner. Running homebrew requires custom firmware, which violates Nintendo's terms of
service and can get a console banned: your call.

Source code is provided under the GPL-3.0 License (see [LICENSE](LICENSE)), except for the parts that keep their own
license (`sdk/`: BSD-3-Clause, `shaders/`: MIT, and the others in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)).
