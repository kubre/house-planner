# House Planner

Start with the area of your land. House Planner draws a possible home and lets you change the plot, rooms and floors. You can use the mouse for every design step.

## Try a home

1. In **Land**, select **ft²** or **m²**. Pick an area or type your total area and press Return. Changing units converts the same plot.
2. Pick a shape. Drag any arrow or use **Deeper** and **Wider**. The depth changes to keep the area fixed. On an L-shaped plot, use **Move corner** to put the cut on a different side.
3. Point to **Garden + car**, **Parking**, **Garden** or **Living area** to see the ground floor. Click one to try the home. **Try in 3D** opens the house shown in the side panel.
4. Choose how many bedrooms you want. Click a floor name to see each level. The floor count includes the ground floor. Click the count to set it yourself.
5. Try the layout pictures or **Flip sides**. Choose **Edit land** to try a different shape or leave space around the house. Use **Undo** to go back one change, **Cancel** to return to the original plan, or **Use this plan** to keep the result.

For example, start with **900 ft²**, **Square**, **Garden + car**, then **2** bedrooms. Compare the first floor with a three-floor version. Use **3D view** and **All floors** to see how the stairs connect them.

## Draw your own layout

- Click the plot where you want to put a space. Point to a picture to see its size, then click to place it. **More** shows all the choices. You can also drag a space from **Rooms**.
- Choose **Plan upstairs** after you place a garden or parking. The planner tries to keep them in place and add stairs. If you see **See changes**, click it to check the ground floor before you accept.
- Click a room to resize it, change its use, split it or swap it with another room. Drag a shared wall to resize both sides. Click the wall for a doorway or to join two rooms that form a rectangle.
- Use **Connect to a space** to record which rooms should be linked. A link becomes a doorway when there is enough shared wall. Separate floors need stairs that line up.
- In **Open space**, try a preset or drag an edge. Set the front, back, left and right separately if needed. The road marks the front. Click a distance for exact input.
- Use **Fit rooms** to try a new arrangement on the selected floor. On an automatic plan, **Fit rooms automatically** adjusts the layout when the plot changes. After you edit a room by hand, the walls move with the land instead.
- Open **Check plan** in Rooms to find missing access, stairs, blocked parking and spaces too small for their furniture. Click a listed problem to see the affected space.
- Drag in **3D view** to rotate the home. Scroll to zoom. Click a room to edit it in the floor plan. **Exterior** lets you try wall colours and roof shapes.

## Keep and share plans

The app saves edits on this computer. **My plans** lets you name the plan, keep a copy, compare two versions or start another layout on the same plot. In a narrow window, click the arrow next to **House Planner**.

**Export** saves files in Downloads. Choose a floor image, a 3D image, a PDF with the floors and room sizes, or an editable `.house` file. To reopen an editable plan, drop it on the window or use **My plans → Open a plan file**.

On macOS the current plan and saved copies are in `~/Library/Application Support/House Planner/`. A preview update keeps the current plan, trial and undo history. The current file format is version 6. The app can read versions 1 through 6.

## Limits

These are ideas for discussion with an architect. Check the survey and local building rules before you rely on the outline or open space. Heights, furniture and wall thicknesses are illustrative. The app does not calculate structural support, plumbing, vehicle turning paths or code compliance.

The plot can be rectangular, tapered or L-shaped. Rooms are rectangular. The planner uses a rectangular part of an irregular plot for automatic layouts. It can suggest up to four bedrooms and four floors. Manual plans can have up to eight floors and 128 spaces in total.

## Build on Linux

The program uses C++17, SDL 3 and Cairo. Exceptions and run-time type information are disabled. The Mac preview targets Apple silicon and macOS 13 or later.

For the ASUS and Mac setup, the SSH host `mac` has the Homebrew versions of SDL 3 and Cairo under `/opt/homebrew`. On the ASUS, install GNU Make, a C++ compiler, the Linux SDL 3 and Cairo libraries, rsync and Zig. Zig 0.16.0 was used for the Mac build.

Run these commands in this directory. The first command copies the Mac headers and libraries into the ignored build directory. Repeat it after a Homebrew library update.

```sh
make mac-sdk
make -j2 all preview
build/house-planner --frame build/land.png 1370 839
```

Run `build/house-planner` for the Linux app. Only the finished `build/House Planner.app` bundle needs to go to the Mac. The preview uses the Homebrew libraries on that Mac. There is no web server.
