# AmiFunFair

A native Amiga fairground management prototype using the **Ami3D** software
renderer. Build a park, set admission and attraction prices, connect paths,
hire staff, and watch animated rides and visitors.

## Play on an Amiga

Boot `AmiFunFair.adf`, or copy the drawer to your hard disk and double-click
its icon. The title page starts a new park (Easy, Medium or Hard), the
**Showcase** or one of the two weekend scenarios, or loads your saved park.
Starting money is exactly **500,000 / 250,000 / 100,000**.

Target: **68020 or better**, ECS/AGA, mouse, at least 2 MB available memory, with Fast RAM strongly recommended.
A **68020/68030 with at least 2 MB Fast RAM** is a useful testing baseline.
The game starts in the 3D view on a 68030 or better. A 68020 needs over a
second for each 3D picture, so there it starts on the 2D map. **V** or the
**View** menu changes over at any time. The words `2D` and `3D` choose one from
the Shell, and so do the ToolTypes of the icon (take the brackets off).
**D** or **View > Detail** cycles through
the supported modes, which fit PAL and NTSC.
Fast RAM drawing is selected automatically when its allocation succeeds;
otherwise the engine draws directly into chip RAM. No FPU is needed.

| Detail | Render resolution | Native requirements |
| --- | --- | --- |
| Normal | 320x200 | ECS/AGA, about 125 KiB free chip RAM for display buffers |
| Hires | 640x200 | AGA, about 245 KiB free chip RAM for display buffers |
| Hires Laced | 640x400 | AGA, about 475 KiB free chip RAM for display buffers |

These are display allocations in addition to the game/OS memory. At startup the
platform reserves the largest supported buffers that fit, falling back to fewer
choices if chip RAM is limited. Detail changes reuse those buffers and retain
the park, camera and current build. Menus and mouse input keep their on-screen
size while Ami3D renders the park at the selected resolution. SDL supports all
three render sizes too.

Interlace alternates even and odd image rows every vertical blank, including
while a new frame is still rendering. A published picture stays immutable for
both fields. The display changes mode only when the next complete picture is
ready; no field wait can stall input or prevent cycling back to Normal.

Core gameplay and the 68k rendering paths can be checked with
`make test test_68k`. For a native benchmark, run `AmiFunFair BENCH2D` or
`AmiFunFair BENCH3D` from the Amiga Shell. Each runs 32 Normal-detail showcase
frames and prints the elapsed milliseconds after restoring the display.

In the earlier terrain-cache pass, FS-UAE on the stock A1200 profile (68020/AGA, Kickstart 3.2.2), those
32 frames took 9.200 seconds in 2D and 40.012 seconds in 3D. The matching
baseline took 11.160 and 40.606 seconds. These timings include native
presentation and apply to the emulated profile.

## Weekend scenarios

**Seaside** opens a struggling coastal fair. **Town Square** starts with
limited building space and a small budget. Both score your first two park
days. Finish with positive operating profit, 24 arrivals and happiness of
at least 65. Dismiss the opening report to start the clock. Space pauses
simulation while you plan or build. Research costs 1,200 and unlocks a set of
rides the following day. Sandbox difficulty buttons and Showcase are still
available from the title screen. At the end of the second day, the results
show each goal and give you the choice to retry or keep playing.
The Seaside briefing can also jump to the worn coaster while time stays
paused. Press Space when you are ready.

- **I** opens the park report with operating results and common guest
  complaints. Click a person in 2D with the selection tool to inspect their
  needs, budget and mood. Click a complaint in the report to jump to the
  affected attraction or guest. In 2D, a yellow exclamation mark means high
  wear, a red exclamation mark means a breakdown, two lines mean a full
  queue, and a red box means a shop has sold out.
- Under **Paths**, paint blue queue tiles from a ride entrance in a straight
  line. Dragging the path or queue brush fills skipped tiles and updates
  routes once per stroke segment. The entrance holds four waiting guests. Connected queue tiles add
  three places each, up to four tiles per direction.
- The ride panel shows queue length and wear. Hire a mechanic under **Staff**
  and use **Fix** on a ride to request a repair. Higher speeds clear riders
  sooner and add more wear. Coffee serves thirsty guests, food stands serve
  hungry guests and toilets improve comfort.
- At a shop, use **Order** to set the next day's stock. The panel shows current
  stock, yesterday's sales and net income. Restocks, wages, upkeep and theft
  are included in park operating results.
- **M** shows a clickable park map. **S** or **F5** saves. **L** or
  **F6** loads. Both are in the **File** menu, with New Park and Quit, which
  ask whether to save first. On Amiga the
  save lives on the boot volume at `SYS:AmiFunFair.save`, so a build launched
  from a read-only NAS can still save to a writable system volume. PC saves
  use the working directory. Saves are versioned for this build format.

## 68020 responsiveness and performance

The native pointer is a hardware sprite sampled and positioned every PAL/NTSC
vertical blank. Mouse movement counters are read at 50/60 Hz, independent of
park rendering; this prevents the wraparound/reversed movement that occurred
when the old version sampled once per slow frame. Click edges retain the
position at which the button was pressed. Keyboard events are sampled in the
same interrupt and queued for the game. The hardware pointer keeps its physical
size in all detail modes and uses a separate AGA palette bank.

With available Fast RAM, static terrain/path pixels are cached until the camera,
layout, connectivity or resolution changes. Adjacent path tiles are combined,
planar text is drawn in masked glyph batches, distant thin beams use one
projected ribbon, and guests use small screen-facing figures. Off-screen rides
are culled before building their models. If a terrain cache cannot be allocated,
rendering still works normally.

Normal-detail 2D rendering retains the grass, paths and trees between frames.
On a stock Amiga, the blitter restores that background from a 40,000-byte
chip-memory buffer. If the extra allocation fails, the game draws the terrain
directly. Camera movement and changes to paths, connectivity or trees refresh
the background.

Guest routes store one byte per tile and destination. Route construction reuses
a shared distance map and keeps all equally short choices available.

For the earlier 32x32 version, a controlled 100-frame Normal planar scene+UI benchmark under qemu-m68k
(`-cpu m68020`) took 0.302 s before and 0.114 s after these changes. This is a
render-code comparison, **not** a real-Amiga FPS measurement: it excludes screen
presentation, interrupts and chipset contention, and qemu is not cycle accurate.
Run the current 64x64 3D-versus-2D comparison with `make bench_68k`.
The same showcase/Normal render test measured about 0.142 s for 3D and 0.042 s
for 2D per 100 frames; these remain user-mode render timings, not real Amiga FPS.
For a 14 MHz 68020, start with **Normal**. Hires doubles the pixel count and
Hires Laced quadruples it; they remain options for faster CPUs.

## Views, scrolling and the larger park

The park is now **64x64 tiles**, four times the original 32x32 area. The entrance
and showcase layout sit at the front of the larger site. The starting 3D view is
straight ahead (0-degree map rotation), rather than angled about 20 degrees.

Press **V**, or use the **View** menu, to switch between the 3D park and the
**2D map**. The map's rides are the 3D models seen from straight above. A 68040
or 68060 draws them afresh each picture, so they move. A slower machine shows
coloured plans while the map moves or changes, then draws the rides into the
kept background once it has been still for a few pictures; they stand still
there. Purchasing, footprint rotation, gates, pricing, staff and the simulation
are shared, and switching views keeps an unfinished build. The map is fixed
north-up; Q/E orbit only the 3D view. D selects display resolution in either
view. The chosen view also survives the title page.

Hold the **right mouse button** and drag to move the park about: the ground
stays under the pointer. **Click** the right button to zoom in on that spot,
and again to zoom out.

Arrow keys pan toward the corresponding side of the screen, including after
orbiting the 3D camera. The camera can scroll across the whole 64x64 site.
Viewport bounds limit terrain/tree traversal, and off-screen rides, gates,
guests and trees are rejected before their drawing work. Tall rides use a
conservative height-aware bound so their tops do not disappear at screen edges.
Objects outside the camera continue to participate in the simulation.

## Build a fair

1. Open **Rides** or **Stands** in the bottom bar. The arrows page through the
   catalogue. Items you cannot afford are greyed out.
2. Choose an attraction. **R / Z** rotate the footprint clockwise / anticlockwise.
   Colour and operating speed can be changed in the placement panel.
3. Click a clear area to purchase and place the footprint.
4. For a ride, click a free tile beside its edge for its **entrance**, then a
   different adjacent tile for its **exit**. Both may be on existing paths.
5. Use **Paths** to connect **both gates** back to the front entrance. A stand
   only needs a connected path beside it. Disconnected paths appear darker.
6. Click an attraction to adjust price, colour, speed, open/closed status or sell
   it. The inspector shows condition, visits and connection status.

A right click or Esc cancels a build. Cancelling during either gate stage removes
the unfinished ride and refunds its **entire** purchase price. Completed rides
sell for half price. Paths cost 20; decorative trees cost 50.

Click the front entrance or **Park** to set admission, open/close the park,
pause, or change how fast time runs (1, 2 or 4 times). Expensive admission reduces demand; visitors reject
overpriced attractions. Visitors follow cached shortest paths to attractions,
wait for capacity, spend time riding, emerge at the exit, then eventually leave.

**Staff** hires security and maintenance mechanics: 500 each to hire; daily
wages of 250 and 350 respectively. Security reduces theft losses. Mechanics
repair condition as rides wear out. Broken rides stop operating. A day is 60
seconds of simulation, and wages/upkeep are charged even if the park is closed.

| Control | Action |
| --- | --- |
| Left click | Select, purchase, place, use menus |
| Hold left mouse | Paint paths or plant trees |
| Hold right mouse and drag | Move the park about |
| Right click | Zoom in there, or out again; with a tool in hand, cancel it |
| File, View, Park (top) | Menus: click, or hold the right button and let go on a row |
| Esc | Cancel current tool / unfinished build |
| R / Z | Rotate the selected footprint |
| Arrow keys | Pan the park |
| Q / E | Orbit the camera |
| + / - | Zoom in / out |
| Mouse wheel (PC) | Zoom |
| Space | Pause / resume |
| Tab | Cycle bottom categories |
| V / View menu | Toggle 2D top-down / 3D |
| D / View > Detail | Cycle Normal / Hires / Hires Laced |
| H / F1 | Handbook |
| F10 | Quit and restore the desktop |

## Catalogue

All 21 requested items have their own footprint and procedural model:

| Rides and amusements | Stands and facilities |
| --- | --- |
| Bouncy castle | Ice cream stand |
| Ghost train | Candy floss stand |
| Wooden mine coaster | Toilets |
| Corkscrew | Coffee shop |
| Mini mouse | Fish and chips stand |
| Tea cups | |
| Pirate ship | |
| Roundabout jets and planes | |
| Dodgem cars | |
| Horse carousel | |
| Helter skelter | |
| Railway with tracks and a moving train | |
| Ski jump | |
| Twister | |
| Waltzer | |
| Amusements: arcade/fruit machine building | |

Coasters and the railway use **prebuilt circuits** in this prototype. There is
no freeform track editor yet. Customisation currently covers colour, speed and
price. Staff effects are park-wide rather than individual walking employees.
Trees are decorative. Save/load, audio, guest needs/happiness, research, terrain
height editing, and a full financial/end-game system are future work. Painter's
order is used, so large ride models can show occasional overlap artefacts.

## Build from source

The engine is pinned as a submodule to
`boingball/Ami3D@ab066ed2b11755b3f12f3a255e250d4c9befe62e`.
The Ami3D repository is private, so the cloning account needs access. Its source
is not duplicated in this public game repository.

```sh
git clone --recursive https://github.com/boingball/AmiFunfair.git
cd AmiFunfair
# For an existing clone:
git submodule update --init --recursive

# Linux PC version (SDL2 development files required):
make pc
build/AmiFunFair-PC

# Native Amiga + bootable disk (stock m68k ELF GCC; no NDK required):
make adf

# Tests and a headless showcase image:
make test
# Optional native 68k C/assembler checks, with qemu-user and cross libc:
make test_68k
# Optional interactive frontend switching test (dummy SDL display):
make test_pc
```

On Ubuntu, the build packages are `build-essential`, `libsdl2-dev`,
`gcc-m68k-linux-gnu`, `python3` and (for `test_68k`) `qemu-user`.
Override `CC_68K`, `QEMU_68K`, `SDL_CFLAGS` or `SDL_LIBS` when needed.

`make build/test_park && build/test_park` works without fetching Ami3D.
Full rendering tests compare all 21 models at all four rotations in all three
detail modes, pixel for pixel between chunky and five-plane rendering. They also exercise ground
picking at multiple camera angles, the menus, rotated footprints, gate
validation, refunds, path connectivity, visitors, prices, staff and upkeep.
Pointer tests cover counter wraparound during stalled rendering, queued click
positions, event overflow and sprite coordinates. Terrain-cache invalidation and
font output are compared against uncached/chunky rendering.
Copper tests reconstruct every displayed plane row from both fields, and check
triple-buffer ownership and mode transitions. SDL tests recreate the textures
while cycling detail and check the D key.

GitHub Actions always runs the independent park tests. For full PC, 68k and ADF
builds, set the repository Actions secret **AMI3D_READ_TOKEN** to a token with
read access to the engine repository. Full checks are explicitly skipped when
that secret is absent; the workflow does not expose private engine sources as
artifacts. Its only upload is the game executable, ADF and test render.

## Layout

* `src/park.c` / `park.h`: platform-independent simulation and placement rules.
* `src/scene.c`: Ami3D models, camera, viewport culling and ground picking.
* `src/topdown.c`: 2D park renderer, icons and map picking.
* `src/ui.c`: menus, title page, inspectors and mouse interaction.
* `src/detail.c` / `detail.h`: detail modes and field/buffer ownership.
* `src/native_video.c`: testable native Copper lists and pointer palette.
* `src/pointer.c`: VBlank mouse/event queue and hardware sprite data.
* `src/platform_amiga.c`: planar display, native input, AGA detail selection.
* `src/vblank_68k.S`: VBlank field switching and vector-base glue.
* `src/platform_sdl.c`: interactive PC frontend using the same game/render code.
* `src/brand_data.c`: the boingball.uk start-up screen.
* `tools/wbicons.py`, `icons/`: the Workbench icons. `make drawer` packs them
  with the game in `build/release`.
* `src/platform_host.c`: deterministic, display-free image generation.
* `tests/`: gameplay, input and chunky/planar regression checks.

Amiga startup, OS call wrappers and build conversion tools come from Ami3D;
the fair's platform layer is adapted from its demo platform.
