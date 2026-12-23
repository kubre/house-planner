# House Planner

Type the area of your land and House Planner puts a house on it. You move the walls, furnish the rooms, walk through the result and export drawings you can hand to an architect.

It has building rules for India, 28 US cities and 20 European countries. It warns you when a wall is too close to the plot edge or the house is too tall.

![A two-storey house with a tropical garden in the 3D view](docs/screenshots/exterior.jpg)

It runs on Linux, macOS, Android and in a browser. The browser version is one 2.5 MB file that works offline. It is written in [Blood](https://blood-lang.org) with no libraries. The 2D drawing, the ray tracer, the PDF writer and the window code are all in this repository. The only other code is a little JavaScript for the browser and one Java class for Android.

## Draw the plan

Pick a ready-made floor or place rooms one at a time. Drag a wall and the rooms on both sides follow. When something is wrong, a red mark appears on the room and the bar at the bottom says what it is and offers a fix.

![Floor plan of a single-storey house around a courtyard](docs/screenshots/plan.jpg)

## See it in 3D

You can drag walls, windows and doors here too. Six garden styles, four kinds of border and six railings each have a picture to click.

![The same house from above with the roof off](docs/screenshots/inside-3d.jpg)

## Walk through it

Use W A S D or the arrow keys, or click where you want to go. "Edit room" opens the room you are standing in and "Done" puts you back.

![Standing in the living room, looking into the courtyard](docs/screenshots/walk.jpg)

## Export the drawings

The drawing set has coloured plans, dimensioned plans, a column layout, sections, elevations, and schedules of doors, windows, finishes and quantities. Save it as an A3 PDF or a DXF file for CAD.

![Drawing set with the cover sheet open](docs/screenshots/drawings.jpg)

## On a phone

![Plan, 3D view and walk on a phone](docs/screenshots/phone.jpg)

## Try it

Build the browser version and open it. The examples under My plans are the quickest way in.

```sh
make web
xdg-open build/web/index.html
```

You need Blood 0.0.19 in `~/.blood/bin` and Android NDK 29.0.14206865, which supplies Clang. Set `NDK` or `BLOOD` if yours are elsewhere. Every version builds on Linux.

| Command | Makes | Also needs |
| --- | --- | --- |
| `make` | `build/house-planner` for Linux on Wayland | |
| `make web` | `build/web/index.html` | |
| `make mac` | `build/House Planner.app` for Apple silicon | Zig 0.16.0 |
| `make android` | `build/android/HousePlanner.apk` for ARM64, Android 9 or later | JDK 21, SDK platform 35, build tools 35.0.0 |

The APK is signed with `build/android/development.keystore`, which is not in this repository. Back that file up. Android refuses an update signed with a different key.

## Building rules

The app has 161 rulebooks: Indian states, cities, hill areas and old towns, 28 large US cities, and 20 European countries. Search for your place under Rules, or type your own limits. A rulebook covers gaps to the plot edge, ground cover, floor area and height. Some also cover balconies, stairs and parking.

Picking a place also sets feet or metres, room and floor names, and the floors a new house gets: tiles in India and southern Europe, wood and carpet in the US, wood in northern Europe.

[How the rules work and what they leave out](docs/building-rules.md) is worth reading before you rely on them. Every number has its source in [SOURCES.md](house/rules/rulebooks/SOURCES.md).

## What it is not

This is a concept planner. Columns and beams are guesses for an engineer to replace. It does not calculate loads, plumbing, wiring or drainage, and a plan with no red marks is not a building permit. Rooms are rectangles.

## Your files

The current plan saves itself after every edit. Undo steps follow a second later, so both survive a crash. "Save version" keeps a separate copy under My plans.

| Version | Where plans live |
| --- | --- |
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
| `web`, `phone`, `icons` | Browser page, Android package, app icons |

To change a rulebook, edit its JSON file in `house/rules/rulebooks` and run `blood run rulebooks.main` there.
