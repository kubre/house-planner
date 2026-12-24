# House Planner

Type the area of your land and House Planner puts a house on it. You move the walls, furnish the rooms, walk through the result and export drawings you can hand to an architect.

It has building rules for India, 28 US cities and 20 European countries. It warns you when a wall is too close to the plot edge or the house is too tall.

![A two-story house with blue siding and a garage in the 3D view](docs/screenshots/exterior.jpg)

It runs on Linux, macOS, Android and in a browser. The browser version is one file of about 2.4 MB that works offline, and the Android package is about 3 MB. It is written in [Blood](https://blood-lang.org) with no libraries. The 2D drawing, the ray tracer, the PDF writer and the window code are all in this repository. The only other code is the shaders for graphics chips, a little JavaScript for the browser and one Java class for Android.

## Draw the plan

Pick one of 16 ready-made floors, or add rooms from 52 templates such as a primary bedroom, a two-car garage or a laundry room. Drag a wall and the rooms on both sides follow. To get an L, T or U shaped room, click the wall between two rooms and choose "Merge into one room". When something is wrong, a red mark appears on the room and the bar at the bottom says what it is and offers a fix.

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

## On a phone

![Plan, 3D view and walk on a phone](docs/screenshots/phone.jpg)

## Try it

Build the browser version and open it. The examples under My plans are the quickest way in. Six of them are American homes, from a two-bedroom cottage to a two-story house with a garage.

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
| `vulkan` | The ray tracer on Android and Linux graphics chips |
| `web`, `phone`, `icons` | Browser page, Android package, app icons |
| `webpage` | Packs the browser version into one file |

To change a rulebook, edit its JSON file in `house/rules/rulebooks` and run `blood run rulebooks.main` there.
