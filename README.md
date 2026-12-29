# House Planner Sim

Type the area of your land and House Planner Sim puts a house on it. You move the walls, furnish the rooms, walk through the result and export drawings you can hand to an architect.

It has building rules for India, 28 US cities and 20 European countries. It warns you when a wall is too close to the plot edge or the house is too tall.

![A two-story house with blue siding and a garage in the 3D view](docs/screenshots/exterior.jpg)

It runs on Windows, Linux, macOS, Android and in a browser. The browser version is one file of about 2.4 MB that works offline, and the Android package is about 3 MB. It is written in [Blood](https://blood-lang.org) with no libraries. The 2D drawing, the ray tracer, the PDF writer and the window code are all in this repository. The only other code is the shaders for graphics chips, a little JavaScript for the browser and one Java class for Android.

## Draw the plan

Pick one of 16 ready-made floors, or add rooms from 52 templates such as a primary bedroom, a two-car garage or a laundry room. Drag a wall and the rooms on both sides follow. Tap an arrow beside a room to stretch it over the free space on that side, or use "Fill space" for all sides. To get an L, T or U shaped room, click the wall between two rooms and choose "Merge into one room". When something is wrong, a red mark appears on the room and the bar at the bottom says what it is and offers a fix.

Every floor has its own height, from 8'6" to 20 ft, and the stairs get the steps they need. If you have a plan on paper, take a photo of it, add it under Rooms and type one length you know. The photo then lies under your plan at the right size and you draw over it.

![Floor plan of a ranch house with three bedrooms and a two-car garage](docs/screenshots/plan.jpg)

## See it in 3D

You can drag walls, windows and doors here too. Six garden styles, four kinds of border and six railings each have a picture to click.

![The same house from above with the roof off](docs/screenshots/inside-3d.jpg)

## Walk through it

Use W A S D or the arrow keys, a joystick on the phone, or click where you want to go. Doors open and stairs climb by walking into them. "Edit room" opens the room you are standing in and "Done" puts you back.

![Standing in the living room, looking at the windows](docs/screenshots/walk.jpg)

## Export the drawings

The drawing set has coloured plans, dimensioned plans, electrical plans, a column layout, sections and elevations. Tables list the doors, windows, finishes, quantities and every piece of furniture with its size. Save it as a PDF or a DXF file for CAD. American plans print on 11×17 sheets at architect scales such as 1/4" = 1'-0". Other plans print on A3.

![Drawing set with the cover sheet open](docs/screenshots/drawings.jpg)

## From the command line

Start the Windows, Linux or Mac program with a command and it works without a window, on the same `.house` files as the app. A script can design a house this way, and so can an AI agent such as Claude Code or Codex.

```sh
house-planner new home.house --lot 60x110 --place Austin --bedrooms 3 --floors 2
house-planner add home.house laundry-room 8x6 --floor 1
house-planner rename home.house bedroom-5 Study
house-planner view home.house street.png
```

Every change answers with what moved and what is wrong now. This is the answer to the second line:

```
living-room is now 27.5x14.75 at 27.5,58.75 on floor 1.
bedroom-5 is now 9.25x14 at 27.5,44.75 on floor 1.
bath-8 is now 5.5x11.5 at 27.5,73.5 on floor 1.
garage is now 22.5x22.5 at 5,62.5 on floor 1.
Added laundry-room, 8x6 at 19.5,56.5 on floor 1.
Door between living-room and laundry-room.
No problems.
```

When a change is not possible, the answer says why, the exit code is 1 and the file stays as it was. `show` lists the rooms, `check` the problems and `fix` repairs them. `picture` draws a floor, `view` makes a 3D picture and `sheets` writes the PDF or DXF. `house-planner help` lists all 27 commands.

On a Mac the program is `House Planner Sim.app/Contents/MacOS/HousePlanner`. To see the plan in the app, use "Open a plan file" under My plans.

## On a phone

![Plan, 3D view and walk on a phone](docs/screenshots/phone.jpg)

## Try it

Build the browser version and open it. The examples under My plans are the quickest way in. Six of them are American homes, from a two-bedroom cottage to a two-story house with a garage.

```sh
make web BLOOD="$HOME/.blood/toolchains/v0.0.25/blood"
xdg-open build/web/index.html
```

The browser version draws 3D and Walk on the graphics chip through WebGPU. Without WebGPU, or if the browser loses the chip, it uses up to eight web workers instead.

The hosted version loads the sculpted furniture and the scanned materials and skies in the background after it opens, and an open 3D view or Walk changes to them when they arrive. The single file does not contain them. If the browser limits graphics memory, for example to 256 MiB, the picture is drawn with fewer pixels to fit.

The web build uses Blood 0.0.25 and Android NDK 29.0.14206865, which supplies Clang. Set `NDK` or `BLOOD` if yours are elsewhere. Every version builds on Linux.

| Command | Makes | Also needs |
| --- | --- | --- |
| `make` | `build/house-planner` for Linux on Wayland | |
| `make linux` | `build/linux` with a `.deb` for Ubuntu 22.04, Debian 12 or later, and an `.rpm` for Fedora | `rpmbuild` |
| `make windows` | `build/windows/HousePlannerSim.exe` for 64-bit Windows 10 and 11, one file that needs no installer | Zig 0.16.0 |
| `make web` | `build/web/index.html` | |
| `make site` | `build/public` for static hosting: a small page, the program, script, furniture and materials under hashed names, and the cache rules in `_headers` | |
| `make demo` | `build/demo/index.html`, a browser demo. The parts it leaves out are not compiled into the file | |
| `make mac` | `build/House Planner Sim.app` for Apple silicon | Zig 0.16.0 |
| `make android` | `build/android/HousePlannerSim.apk` for ARM64, Android 9 or later | JDK 21, SDK platform 35, build tools 35.0.0 |

`sh release.sh` puts the Linux, Windows, Mac and Android versions into `build/release`, with checksums and a signature. It seals the Mac app over `ssh mac`. The Windows program carries no publisher signature, so Windows warns about it on the first start.

The signing keys are in `signing`, which is not in this repository. Back that folder up. Android refuses an update signed with a different key. Without the folder, `make android` signs with a key of its own that is good for testing only.

## Building rules

The app has 161 rulebooks: Indian states, cities, hill areas and old towns, 28 large US cities, and 20 European countries. Search for your place under Rules, or type your own limits. A rulebook covers gaps to the plot edge, ground cover, floor area and height. Some also cover balconies, stairs and parking.

If your place is missing, put in your own limits, name them and use them for any plan. You can export them as a file and import one from someone else.

A new installation starts in the US. Picking a place sets feet or metres, the wording, and the floors a new house gets: tiles in India and southern Europe, wood and carpet in the US, wood in northern Europe.

[How the rules work and what they leave out](docs/building-rules.md) is worth reading before you rely on them. Every number has its source in [SOURCES.md](house/rules/rulebooks/SOURCES.md).

## Settings

Units, wording (American, British or Indian), light or dark, five colours, text size from 90% to 130%, snapping to walls and corners, picture quality in 3D, and the walk speed. The app follows the light or dark setting of your system unless you choose one.

## What it is not

This is a concept planner. Columns and beams are guesses for an engineer to replace. It places outlets, switches and lights by common spacing rules, and an electrician has to check them. It does not calculate loads, circuits, plumbing or drainage, and a plan with no red marks is not a building permit. Walls meet at right angles only.

## Your files

The current plan saves itself after every edit. Undo steps follow a second later, so both survive a crash. "Save version" keeps a separate copy under My plans.

| Version | Where plans live |
| --- | --- |
| Windows | `%APPDATA%\House Planner` |
| Linux | `~/.local/share/House Planner` |
| macOS | `~/Library/Application Support/House Planner` |
| Browser | Local storage. Clearing browser data deletes them. |
| Android | Inside the app. Uninstalling deletes them. |

Export an editable `.house` file to back a plan up or move it to another device. Version 4.0 opens plans from every earlier version, but 3.8 cannot open plans saved by 4.0.

## Code

| Folder | What is in it |
| --- | --- |
| `house` | Plans, rules, layouts, furniture, checks, the `.house` format |
| `canvas` | 2D drawing, fonts, PNG, PDF |
| `window` | Windows, input, files and sound on each platform |
| `light` | The ray tracer behind the plan, 3D and walk pictures |
| `metal` | The same ray tracer's link to the Mac graphics chip |
| `model` | The house as a 3D mesh, cameras, walking |
| `drawings` | Drawing set and DXF |
| `app` | Screens and panels |
| `vulkan` | The ray tracer on Android, Linux and Windows graphics chips |
| `web`, `phone`, `icons` | Browser page, Android package, app icons |
| `webpage` | Makes the browser version as one file or as a folder for hosting |

To change a rulebook, edit its JSON file in `house/rules/rulebooks` and run `blood run rulebooks.main` there.

## Web hosting

[House Planner Sim](https://house.kubre.in) opens with three editable homes. Plans stay in this browser on this device. Export a .house file to move a plan between devices.

From Linux, build and publish the hosted version with the personal Cloudflare profile.

```sh
make site BLOOD="$HOME/.blood/toolchains/v0.0.25/blood"
wrangler deploy --profile personal
```
