# House Planner Sim

**Design your house from a plot area, walk through it in real-time 3D, and export architect-ready drawings — in your browser or natively on macOS, Windows, Linux, and Android.**

[Try it live at house.kubre.in](https://house.kubre.in) · [Download v0.4](https://github.com/kubre/house-planner/releases/latest) · [Building Rules](docs/building-rules.md)

![Walking through the living hall in House Planner Sim](docs/screenshots/walk.jpg)

Type the area of your land and House Planner Sim puts a house on it. Reshape the plot without losing the area, set setbacks on every side, drag walls and edit room dimensions directly on the drawing, furnish every room, walk through it at 60 fps, and export dimensioned PDF sheets or DXF files for CAD.

It is written from scratch in [Blood](https://blood-lang.org) with **zero third-party libraries** — the 2D canvas, font renderer, hybrid GPU ray tracer, PDF writer, DXF exporter, and native windowing for all five platforms live in this repository.

---

## Download (v0.4)

| Platform | Download | Notes |
| --- | --- | --- |
| **Web (Browser)** | **[house.kubre.in](https://house.kubre.in)** | Instant streaming WebAssembly + WebGPU (automatic WebWorker fallback) |
| **macOS** | **[HousePlannerSim-0.4-mac.zip](https://github.com/kubre/house-planner/releases/latest/download/HousePlannerSim-0.4-mac.zip)** | Apple Silicon, native Metal hardware ray tracing |
| **Windows** | **[HousePlannerSim-0.4-windows.zip](https://github.com/kubre/house-planner/releases/latest/download/HousePlannerSim-0.4-windows.zip)** | 64-bit Windows 10/11, portable `.zip` with Vulkan GPU renderer |
| **Android** | **[HousePlannerSim-0.4.apk](https://github.com/kubre/house-planner/releases/latest/download/HousePlannerSim-0.4.apk)** | ARM64, Android 9+, Vulkan GPU renderer |
| **Linux** | **[.deb](https://github.com/kubre/house-planner/releases/latest/download/house-planner_0.4_amd64.deb)** · **[.rpm](https://github.com/kubre/house-planner/releases/latest/download/house-planner-0.4.x86_64.rpm)** | Ubuntu 22.04+ / Debian 12+ / Fedora, Wayland + Vulkan |

All release files are published with [`SHA256SUMS`](https://github.com/kubre/house-planner/releases/latest/download/SHA256SUMS) and a GPG signature ([`SHA256SUMS.asc`](https://github.com/kubre/house-planner/releases/latest/download/SHA256SUMS.asc), [`HousePlannerSim.asc`](https://github.com/kubre/house-planner/releases/latest/download/HousePlannerSim.asc)).

---

## What you can do

### Draw the plan
Pick a starter home or one of 16 ready-made floors, or add rooms from 52 templates (primary bedroom, kitchen, two-car garage, laundry, home gym, courtyard, and more).
- **Direct manipulation:** Drag to pan, select a room to move it, pull walls while adjoining rooms follow, or click any room dimension directly on the drawing (`Tab` switches between width and depth).
- **Instant room shaping:** Stretch a room to fill free space on any side, or merge adjacent rooms into L, T, or U shapes.
- **Live rule checks:** 161 built-in building rulebooks (Indian states & cities, 28 US cities, 20 European countries) warn immediately when setbacks, ground cover, FAR, or heights violate local limits — and offer one-click fixes.
- **Trace a paper plan:** Drop a photo of a sketch under your plan, type one known length, and draw directly over it at true scale.

![Floor plan of a ranch house with three bedrooms and a two-car garage](docs/screenshots/plan.jpg)

### See it in 3D
Inspect a single floor cutaway, all floors stacked, or the full exterior with streets, borders, railings, and six garden styles. Drag walls, windows, and doors directly in 3D, or switch between six curated interior material palettes.

![3D cutaway floor view with sculpted furniture and scanned PBR materials](docs/screenshots/inside-3d.jpg)

### Walk through it in real time
Walk inside your design with `WASD` or arrow keys, a touch joystick on mobile, or by clicking the minimap. Doors swing open and stairs climb as you walk into them. Hit **Edit room** to tweak finishes, openings, or furniture right where you stand, and **Photo** to export a full path-traced render.

![Bedroom walk view with tailored bedding, wood grain, and warm lighting](docs/screenshots/bedroom.jpg)

### Export architect-ready drawings
Generate a complete drawing set — coloured plans, dimensioned plans, electrical & switchboard layouts, column grids, sections, elevations, and door/window/finish/furniture schedules — as print-ready **PDF** (11×17 at US architect scales or A3) or **DXF** for CAD.

![Drawing set with the cover sheet open](docs/screenshots/drawings.jpg)

### Works on mobile too
![Plan, 3D view and walk on a phone](docs/screenshots/phone.jpg)

---

## Rendering & Architecture

House Planner Sim uses a single custom rendering architecture across **Metal** (macOS), **Vulkan** (Linux, Windows, Android), and **WebGPU** (Chrome & modern browsers), with an automatic multi-worker CPU fallback when no GPU is available:

- **Hybrid hardware rasterization + GPU ray tracing:** Hardware rasterization handles primary visibility while GPU ray tracing computes indirect bounce light, reflections, glass, and soft shadows.
- **WebGPU 60 fps moving mode:** In the browser, moving frames render at full native Retina resolution directly to a WebGPU `<canvas>` (zero GPU→CPU pixel readback) using a cached 2048×2048 PCF sun shadow map, baked room irradiance probes, screen-space contact AO, live reflections, and edge-aware anti-aliasing — then smoothly cross-fade into 32-sample path-traced refinement when you stop.
- **Scanned PBR materials & sculpted 3D furniture:** CC0 scanned wood, marble, plaster, tile, fabric, and 360° photographic HDRI skies (`assets/textures.pack`) plus smooth-normal sculpted furniture (`assets/models.pack`) ship across all five platforms (streamed lazily on the web so the page opens immediately).

| Folder | What lives there |
| --- | --- |
| `house` | Plans, 161 building rulebooks, room layouts, checks, `.house` file format |
| `model` | 3D house mesh builder, sculpted furniture loader, cameras, collision & walking |
| `light` | GPU & CPU ray tracer, irradiance probes, denoiser, filmic tone mapping |
| `metal` | Native Apple Silicon Metal backend + hardware rasterizer |
| `vulkan` | Native Linux, Windows & Android Vulkan backend + SPIR-V shaders |
| `web`, `webpage` | WebGPU backend (WGSL shaders), WebAssembly shell, static site bundler |
| `canvas` | Zero-dependency 2D drawing engine, font rasterizer, PNG & PDF writer |
| `drawings` | Architectural sheet layout & DXF exporter |
| `window` | Native windowing, input, files, and audio for macOS, Windows, Linux, Android, Web |
| `app`, `phone`, `icons` | Responsive desktop/mobile UI screens, Android launcher, app icon generator |

---

## Scriptable CLI (for scripts & AI agents)

Every desktop binary (macOS, Windows, Linux) runs headless from the command line on the exact same `.house` files:

```sh
house-planner new home.house --lot 60x110 --place Austin --bedrooms 3 --floors 2
house-planner add home.house laundry-room 8x6 --floor 1
house-planner rename home.house bedroom-5 Study
house-planner view home.house street.png
house-planner sheets home.house drawings.pdf
```

Every command reports what moved and whether any rulebook checks failed (exit code `1` leaves the file untouched). Run `house-planner help` for all 27 commands.

---

## Building from source

Every target cross-compiles on Linux using [Blood](https://blood-lang.org) `v0.0.25` and Android NDK `29.0.14206865` (for Clang / `wasm-ld` / `glslc`).

```sh
BLOOD="$HOME/.blood/toolchains/v0.0.25/blood"

make BLOOD="$BLOOD"          # Linux Wayland binary (build/house-planner)
make linux BLOOD="$BLOOD"    # .deb and .rpm packages (build/linux/)
make mac BLOOD="$BLOOD"      # Apple Silicon .app bundle (requires Zig 0.16.0)
make windows BLOOD="$BLOOD"  # Windows x64 .exe (requires Zig 0.16.0)
make android BLOOD="$BLOOD"  # Android ARM64 .apk (requires JDK 21 + Android SDK 35)
make web BLOOD="$BLOOD"      # Standalone single-file build/web/index.html
make site BLOOD="$BLOOD"     # Hosted streaming static site (build/public/)
```

`sh release.sh` packages all desktop and mobile builds into `build/release/` with SHA-256 checksums and GPG signatures.

---

## Building rules & scope

The 161 rulebooks cover plot setbacks, ground coverage, floor area ratio (FAR), height, and (where applicable) balconies, stairs, and parking. Every rule number is cited in [`house/rules/rulebooks/SOURCES.md`](house/rules/rulebooks/SOURCES.md), and you can define, export, and import custom rulebooks for any city.

> **Note:** House Planner Sim is a concept planning tool. Columns, beams, and electrical placements are layout estimates for a licensed structural engineer and electrician to review; a clean check is not a building permit.

## Your files

Plans auto-save after every edit and can be exported as portable `.house` files to move between devices.

| Platform | Local storage path |
| --- | --- |
| macOS | `~/Library/Application Support/House Planner` |
| Windows | `%APPDATA%\House Planner` |
| Linux | `~/.local/share/House Planner` |
| Web | Browser local storage (export `.house` to back up) |
| Android | App-private storage |
