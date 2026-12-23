# House Planner

House Planner 4.0 lets you start with the land area alone. The Android app, the offline web page and the desktop app are written in [Blood](https://blood-lang.org) and share the same geometry, room editor, 3D renderer and editable plan files.

## Start here

Open `HousePlanner.html` in a browser with WebAssembly, or install `HousePlanner.apk` on an Android 9 or later ARM64 device. The web page includes the program, fonts and examples. You can disconnect from the network after you download it.

1. On a phone, open **Files → Examples**. On a large screen, use **My plans → Examples**. Select **Two-bedroom home**. Choose **Compare** first to see the two plans at the same scale. Change floors with the arrows, or choose **3D** to see both homes side by side.
2. Drag the compass to point north. Click the compass to enter degrees clockwise from the top. Open **Details → Site**. Select a side to change the gap. **Roads** opens the controls for road width, adjoining land and buildings. **Direct sunlight** uses the north direction, latitude, date and solar time. Solar time can differ from local clock time.
3. Select **Room sizes** and go to **First**. Compare **Plan** and **Inside**. Select a room name to edit it. Select the eye in its row to start a walk in that room. Try the kitchen. Use **Person** to see the figure, or **Eyes** for the view at eye level. Select **Exit** to see that floor in 3D.
4. Use **Details → Guide** for shortcuts to the stairs, land, sunlight, house ideas and furnishings. Choose **Save** to keep a version in **My plans**. Export an editable file for a separate backup.

## Chota House with open parking

Choose **My plans → Examples → Chota House - Open parking** or **Files → Examples** on a phone. You can also open the [editable house](examples/chota_house.house). It keeps the square 1,074 ft² site, front road, trees, nearby buildings and four setbacks of the starting sketch. Each floor uses about 570 ft². This example has different boundaries from the two-bedroom home.

- **Ground** has a car space, bike space, open court and separate footpath to the stair. The dashed lines mark uses. There are no enclosed rooms here.
- **First** has a living room with a wide front window, an L-shaped kitchen, dining for four and a guest toilet. Wide openings connect cooking, dining and seating.
- **Second** has two bedrooms, a reading nook, a shower room, laundry and a planted balcony. The bedrooms have separate doors off the reading nook.

Select **3D → Exterior → Street view** on desktop. Use **Walk in** to start from the road. Select **Up** twice, once at each floor. For a direct view of a room, select **Details → Room sizes** and the eye beside its name. The columns in the exterior view are illustrative. An engineer must design the structure above the parking area.

## Roof

Select **Roof** beside the floor names. The first time, this adds stairs up from the top floor, a covered room over the stairs and a terrace. If the top floor has no stairs and no space for them, the app says so and changes nothing.

- Choose **Water tank**, **Water tower**, **Solar panels** or **Solar heater** to place one. Drag it to move it. Select it to turn, copy or remove it. Solar panels come in rows of one to four.
- Panels and heaters start on the south edge facing south, and tanks start on the north edge so that they do not shade them.
- **Plants and seating** opens the terrace in the room editor. **Room over the stairs** removes or restores the cover.
- New floors go below the roof. The stair room on the roof is not counted in the floor area.

An engineer must check the weight of tanks, towers and panels on the roof. On a phone, open the roof from the floor controls.

## Garden, border and railing

In **3D**, choose **Garden**, **Border** or **Railing** beside **House**. Each choice is pictured on a small sample. The same choices appear when you select a garden or balcony in the plan, in the room editor and on a phone.

| Choice | Options |
| --- | --- |
| **Garden** | Lawn, Flowers, Tropical, Gravel, Formal, Meadow |
| **Border** | None, Hedge, Bamboo, Tall trees, Green wall |
| **Railing** | Metal bars, Glass, Solid wall, Timber, Jali, Planters |

A garden style also plants the open ground around a house that has no garden space. Railings stand only where a balcony, terrace or stair landing is open to a drop. They leave out house walls, neighbouring decks and ground level. Elevations and sections draw the railing you chose.

## Building rules

Open **Rules** and select the box under the title. Search for your state or city, or choose **Custom** to enter your own numbers.

- **Rules ready** means the app has the local rulebook. It fills in the gaps, ground cover, floor area and height limits for your road width and plot size, and updates them when you change the road, land or number of floors.
- **No rules yet** means no readable rulebook was found for that place. Enter your own numbers there.
- Most states use one rulebook. Cities, hill areas and old towns with their own rules have separate entries. [Rulebook sources](house/rules/rulebooks/SOURCES.md) lists every document, its date and what the app does not cover.
- Choose **Detached**, **Semi-detached**, **Row house** or **Old town** where the rulebook treats them differently. A semi-detached house shares its wall with the neighbouring house, or with the side nearest the rooms. Use **Shared wall: Left / Right** to change the side, or type 0 for the gap on the side that should share the wall. Old town means the congested area marked on the development plan, or an old village area.
- When a rulebook has no gaps for your plot size, road or height, the panel says so.

Choosing a place never moves your rooms. If the house breaks a rule in Enforce, the app switches to Warn. The same happens when you open a plan from an older version and its place now has rules.

### How the numbers are used

- Each storey counts as 3 m high. Custom rules use 3.048 m.
- The app shows the largest floor area a rulebook allows, including the part you pay for. An amber bar means the house is above the basic amount.
- Uttar Pradesh, Haryana and the planned areas of Punjab add up limits in slabs of plot area. The app does the same.
- Some gaps are measured from the centre of the road. The app uses the main road width you enter.
- On a corner plot, only Maharashtra sets a gap for the second road. Check the others with your local authority.
- A rulebook describes the usual case. A layout plan, zoning plan or local plan can be stricter.

### Maharashtra coverage

The numbers come from the [Unified Development Control and Promotion Regulations](https://dtp.maharashtra.gov.in/en/acts-rules/), January 2025 edition. Later amendments are not included.

| Check | Regulation | What the app does |
| --- | --- | --- |
| Gaps | 6.1, 6.2 | Sets the gap for each side. Houses above three storeys need wider side and rear gaps. The app uses the same height thresholds in old town, which is an assumption. |
| Floor area | 6.1, 6.3, 6.6, 6.8 | Shows the largest total, including area you pay for and the 60% ancillary allowance. An amber bar means the house is above the basic amount. |
| Height | 6.10 | Uses 24 m on roads below 12 m wide, then the limit for your type of city |
| Balconies | 9.14 | Checks depth and distance to the plot edge |
| Bathrooms | 9.4 | Checks area and width |
| Stairs | 9.28, 9.29 | Checks width, tread and riser for an individual house |
| Parking | 8.2 | Compares the car spaces needed with the ones that fit in your parking rooms |

Windows, ceiling height, flood lines, highway building lines, heritage areas and special roads are not checked. Some cities have a note in the panel about areas with their own rules. Confirm the result with your architect and local authority.

### Modes and limits

Choose **Enforce**, **Warn** or **No rules**. The setting applies to all floors of this plan. Switching modes keeps the rooms and measurements in place.

- **Enforce** keeps rooms within the setback lines, checks balcony projections and refuses an edit that goes over a limit. A wall you drag stops at the limit. Resolve conflicts before you return to Enforce. Differences of up to 20 mm are ignored in every mode.
- **Warn** lets rooms cross setback lines and limits. Select an orange mark to see the issue in Plan check. Choose **Edit space** to move or resize it.
- **No rules** keeps the lines as guides. Both Warn and No rules allow manual placement up to the plot boundary. Neither allows rooms to overlap or extend past the plot.

With custom rules, three limits are optional. Each one stays off until you enter the number from your local authority.

| Limit | What the app measures |
| --- | --- |
| **Cover** | The combined outline of enclosed rooms on every floor, as a share of the plot |
| **FSI (FAR)** | Enclosed rooms and balconies on all floors divided by the plot area |
| **Height** | 10 ft for each floor up to the highest one with a room other than stairs |

Parking, terraces, gardens and open areas without walls are not counted. Under the Maharashtra rules, a ground floor used only for parking, stairs and passages does not count toward floor area or height. Authorities count these spaces differently, so compare the totals with your local rules. **House ideas** keeps its suggestions within the limits. The app does not check all building regulations.

## 9 m frontage and two-bedroom home

[The empty site](examples/plot_35.house) and [the furnished concept](examples/plot_35_home.house) use the area of 99.632 m² in layout AMRDA/LF/2026/APL/00799, Gut 110/P, dated 11 June 2026. Width is 9 m. The app divides area by width to preserve the area and displays depth as 11.07 m. The road to the south widens from 6 m to 9 m. The curve is approximate.

The black dashed line appears to leave 2.25 m at the front, 1.50 m at the back and right and 0 m next to Plot 34 on the left. This gives about 54.90 m² inside the outline. The left wall has no openings. The drawing does not confirm what the dashed line means or give permission to build to that boundary. Confirm the sanctioned setbacks and rules for this plot with the local authority. The app checks the limits you enter. It does not grant approval.

## Ready-made floors

Open an empty floor to see complete floors that fit between its setback lines and around its stairs: two bedrooms, two bedrooms with a balcony, one- and two-bedroom homes, a bedroom with an office, or a hall with a kitchen or balcony. Three bedrooms appear when the floor is large enough. Point at a floor to preview it on the plan, then click to use it. On a floor that already has rooms, choose **Other layouts** and pick one under **Replace this floor**, or choose **Ready-made** on a phone. This replaces the rooms on that floor, except the stairs. **Undo** brings them back.

**Other layouts** rearranges the rooms you already have. It keeps every room and shows arrangements that add no problem to the plan check. Lock the rooms you like: their position, size and furniture stay as they are. Point at a layout to preview it, click to use it, or choose **More**. On a phone, open **Rooms → Other layouts** and tap a room to keep it. A tight floor with a locked room can have few or no other layouts.

**House ideas** shows up to six layouts for the whole house. A layout with a different number of floors shows its count.

## Plan the inside of a flat

Open `My plans` and choose `New flat`. Only two tabs remain: `Flat` and `Rooms`.

1. On `Flat`, type the width, depth or area, or drag an edge. Here the area follows the edge; it does not stay fixed as it does for land.
2. Choose the shape. `Cut out a part` marks a lift, a duct or any part that is not yours. No room can use it, and room lists and areas leave it out.
3. Choose the side of the main door, then the sides you share with other flats. Those sides get no windows. You can also click a side on the plan.
4. On `Rooms`, choose a ready-made flat from 1 RK to 3 BHK, or add rooms one at a time. Only layouts that fit your outline are shown.

3D, walking, furniture, measuring and export work as they do for a house. Building rules, roads, floors and the exterior do not apply to a flat, so their controls are hidden. The slanted strips of a tapered flat stay empty in ready-made layouts.

## Check an upper-floor balcony

Select an enclosed room above ground level on a rectangular plot. Choose **Balcony**, select the side and depth, then check the outline. The app shows the distance past the setback line and the amount it would take from the room. If you accept a recess, the whole room gets shorter. Undo restores the room and door in one step. Use version 1.8 or later to open plans with projecting balconies.

The panel starts with the deepest balcony, up to 1.5 m, that hangs outside the wall and takes nothing from the room. **House ideas** with a balcony places it outside the front wall when the plan allows it.

The floor below shows the balcony as a dashed outline named **Balcony above**.

Each place uses the balcony limits from its own rulebook: how far it may project for the size of the gap, the floor and the plot, how much must stay clear to the boundary, and how long it may be. The limits are in [balconies.json](house/rules/rulebooks/balconies.json). A place without a balcony rule keeps balconies inside the setback line.

For the common Maharashtra rules, unless you choose **Old town**, where the preview keeps 1 m clear, it uses the non-congested case in [Maharashtra UDCPR, 30 January 2025, §9.14](https://dtp.maharashtra.gov.in/en/acts-rules/). Balcony depth is 1 to 2 m. Below 24 m building height, the preview keeps 2 m clear to each boundary. From 24 m it uses 6 m on the first floor and 4.5 m above. The app estimates height at 3.048 m per floor. It respects larger minimum distances you enter. Check the site classification, actual height, local rules and structural support with a professional. The check covers this balcony tool only. It does not certify existing balconies or allow enclosed rooms past the line.

For the two-bedroom home, a 2.25 m front setback would give 0.25 m of projection under these assumptions. A 1 m deep balcony on that line takes 0.75 m from the room. The furnished example already has a balcony door that would be blocked by shortening the hall.

## Move a stair to the top right

Select the stair and choose **Back right**. Choose **Front** and **Left first** to climb on the left, turn at the back and return on the right. Choose **Left** to enter from the left edge. On phones use **Flight & 3D** to change the entry and flight. The dot marks the start. The arrow points to the upper landing. Review each affected floor before you accept a change. The planner can resize rooms and move doors. Check the stair dimensions and walk each floor.

**Details → Build** sets outside and partition thickness, column size and spacing. Columns stand at the outer corners and along straight lines under the walls above, with beams between them. The spacing setting sets the bay size, and columns get deeper with each floor they carry. They keep clear of cars, doors, windows and stairs. Column positions are estimates. Check omitted supports with an engineer. **3D → Exterior → Plot wall and gate** builds a wall on every side with a gate at the main road. The site plan shows both. **Roads & sun → Yard** adds a garden, paving, tank, boundary wall, gate or shade in a setback. Click the open space on the ground floor to open it for that side. A boundary wall also works on a side with no gap, as in a row house. It is built where no room stands on the plot line. Confirm permission locally. **Examples** also includes Lime Court and Sky Studio.

## Explore the furnished example

Open [the roof terrace example](examples/roof_terrace.house). On Android, share the file with House Planner and select the new copy in **Files**. On desktop, drop it into the window.

The plot is 30 ft square, with roads at the front and left. The ground floor has a garden, parking and stairs. In **3D → Interiors**, choose **First → Kitchen** to try the L-shaped kitchen in six styles. Compare the wall-hung toilet on the first floor with the Indian squat pan on the second. Use **Walk** to visit the home gym and the roof garden.

## Try a house

1. Open **Land**. Choose **ft²** or **m²**, then select the area to change it. Try **900 ft²**. The starting shape is a suggestion. Change units at any time.
2. Choose **Square**, **Wide**, **Deep**, **Taper** or **L-shape**. Drag the arrows on the outline. Width and depth change together to keep the area fixed. For an L-shape, use **Move corner** or **Corner** to turn the cut.
3. Select **Rules**. Drag a boundary or use the buttons for each side. You can leave the values at zero while you explore.
4. Select **Roads**. Each side shows what stands there. Select a side and choose **Open**, **Road**, **Trees** or **House**. Drag a road across the plot to move it. Choose the main road for the entrance. On a fitted layout, use **Refit to road** if the entrance needs to move.
5. In **Land**, select **Garden + car**. Try one or two bedrooms, then choose the floor above the garden. **House ideas** lets you change the layout before you commit to it. Try a different plan, change the shape or move a room. Use **Undo** for a single edit, cancel the trial to return to your plan, or choose **Use plan** to keep it.

When space permits, the planner groups dining and cooking, connects bedrooms to a landing and places bathrooms above each other. It checks the space inside the walls and tries other furniture positions to keep doorways clear. Use **Check plan** before you rely on a layout.

The front setback stays on the lower edge of the plan when you move a road. The main road can be on any side.

## Draw and check a floor

- Choose **Rooms → Open area**. On a phone, select **Add a space** first. Choose **More → Rename** or **Name** to mark its use. Select **More → Remove all walls** or **No walls** to open a room. **Restore all walls** or **Add walls** restores the walls. A room next to an open area keeps its own walls.
- Stairs appear in 3D as soon as you place them. Select **Edit stairs** in 3D or select the stair in the plan. On desktop, select **More → Add floor above** to continue the stairs. You can walk up when the floors connect.
- Select a spot on the plot, then a room. Select an existing room to change its use, resize it, split it or swap it. Drag a shared wall to move both room edges.
- Select the wall between two rooms or choose the neighbour under **Shared walls** on desktop. **Remove wall** keeps both rooms and their furniture. **Close doorway** fills the gap. **Merge into one room** replaces the second room. Use version 1.7 or later to open a plan with removed partitions.
- **To put stairs in the middle**, select the stairs, then the middle dot in the plan or **Centre** on a phone. You can also drag them. Linked stairs move together.
- Select any room, passage, garden or parking space and choose **Turn** to turn it by a quarter. Spaces beside it change size when that is needed. The app says which room is in the way when there is no space. To turn only the furniture, open **Furnish room** and choose **Turn** there.
- Suggested homes extend their rooms toward the edges of the plot by up to a quarter. A plot with 700 ft² or more to build on starts with two bedrooms. Rooms under 200 ft² get smaller beds, fewer loose pieces, plain walls and ceiling downlights. Rooms you furnished yourself keep their furniture.
- On a phone, tap a room before you move it. A drag that starts anywhere else moves the view. Set the width and depth with **−** and **+**. **More** has renaming, splitting, swapping, doors, walls and balconies.
- Open **Rooms → Floors** for floor controls. Choose **House ideas** to plan the upper levels after you place a garden or parking. On Android, select the floor name or **Rooms → Floors**. Add an empty floor, copy the selected floor to the top, or add a roof terrace. **All floors** lets you jump between many levels.
- For a garden, terrace or home gym, add that space, select it and open its design controls. Try a garden seat, roof planters, a weights bench or a treadmill.
- On desktop, drag the 5′8″ person onto clear floor to start walking there. The stair drawing shows a person beside one flight. The depth guide uses a 250 mm tread and does not check local building rules.
- Problems show at once. A red **!** marks the room, a bar at the bottom says what is wrong, and its button fixes it. While you drag, a message names what is in the way and by how much. While you type a size, the field turns red if the size cannot work.
- The number on the check mark at the top counts all problems. Select it, or **Rooms → Check plan** on a phone, to see them. **Fix all** applies every fix that does not remove a room and leaves the rest for you. You can undo every fix.

## See what fits while you draw

Point at a room, or drag its wall, to see what the space allows: seats at the table, the bed size, the clear floor in a kitchen or the depth of a stair step. These notes describe the furniture shown and do not replace a professional check.

- Select a room, then one of the six colours to restyle it. **Whole home** applies that style to every room. In **3D**, each furnished floor shows the six styles on your own rooms, and one click restyles the whole home. A room you add later takes the style of the home.
- When you turn a room or move a wall, furniture you have not arranged yourself turns to keep doorways clear.
- Double-click a selected room to open its room editor.
- Drag an outside wall of a room to resize it. Change setbacks in **Rules**.
- Select a road on the drawing to change it. Select a room to return to it.
- The card below the room list shows the next step for the plan. It checks for the main rooms, stairs and problems found by Plan check.
- The speaker button turns sounds on or off on desktop and web. The Android app has no sounds.

## Try finishes and furniture

Open **3D → Interiors** and select a floor and room. You can also select the room in the plan. In the room editor, use the name at the top or the side arrows to change rooms.

| Goal | Controls |
| --- | --- |
| See a complete look | **Styles** shows six finishes on the current room, and a coloured feature wall changes with them. **Original** restores the finishes from when you opened Styles. Matching rooms can share a finish. |
| Plan a kitchen | **Layout** offers straight, L, U, galley and island layouts when space permits. **Fittings** changes doors, surfaces, taps, sink side and hob. **Appliances** changes sink bowls, wall storage, oven and fridge. |
| Choose a toilet | In a bathroom, open **Layout**. Select **Western**, **Wall hung**, **Indian squat** or **Smart**. Try a shower, tub, wet room or WC only. |
| Change bath fittings | **Fittings** changes basin, mirror, tiles and metal. **Bath** changes the shower head, hand spray or tub. Drag fittings along a wall. |
| Decorate | **Windows** sets the opening and covering on an outside wall. **Decor** changes individual walls, pictures, lamps and brightness. The sun button cycles through day, sunset and night. |
| Arrange furniture | Select a piece to drag, turn, copy, recolour, swap or remove it. In **Plan**, drag the corner of a resizable item. Select **Size** for exact dimensions. |

## Walk through the house

The walk and 3D views keep the same light, materials and shadows while you move, and sharpen in place when you stop. This includes the web page. Saved floor images, 3D images and photos use the same light. PDF sheets stay as line drawings. On a Mac with Apple silicon, the graphics chip draws the plan, 3D, walk and exported pictures. If the chip is unavailable, the processor draws them.

In **3D**, drag a wall to move it. The label shows the exact size of the room, and the wall stops where a neighbouring room, a rule or the furniture sets the limit. Drag a window to slide it, or pull one of its edges to change its width, sill or top. It lines up with the centre of the wall and with other openings on the same side, on every floor. The main door slides and widens the same way, and inside doors slide in the floor view. Every edit is the same as in the plan. On a phone, hold the wall, window or door until it lights up, then drag. Drag anywhere else to rotate, and scroll or pinch to zoom. **Exterior** offers six complete styles, each pictured on your own house, and changes the walls and roof one by one. On a phone, select **Colours and roof** for the single choices. **Street view** faces the main road. Use **Walk in** to start at the entrance. **Walk** on an open ground floor also starts there.

**Inside** shows the room at eye level while you edit. **Walk** lets you move. Select a point on the floor to walk to it or select a room on the map to go there directly. Select the stairs or use **Up** and **Down**. Select **Edit room** during a walk, then **Done** to return to it. Use **Eyes** for a first-person view or **Person** to follow a 5 ft 8 in figure. Some objects in front of the camera are cut away in Person view.

On Android, use the left thumb control to move. Drag with the other thumb to look around. Pinch to zoom in Person view. Use Android Back to go up one step.

On desktop or web, use **W A S D** or the arrow keys, drag to look, **V** to switch view, **M** for the map, **I** to edit, **Enter** to cross a nearby doorway, **E** or **Q** for stairs, **R** to reset the view and **Esc** to leave. The camera button or **P** saves the current 3D room, Inside or Walk view as a PNG without controls.

## Work to scale

Select a room and switch between **Plan size** and **Inside** measurements. Plan widths run to outside faces and shared wall centres. Inside widths stop at the modelled skirting or terrace edge. Select a dimension for exact input. You can enter `11' 2 1/2"`, `3350 mm`, `335 cm` or `3.35 m`. A number without a unit uses the current length unit. **Measure** shows clear distances, room dimensions and openings. Use the ruler to measure between two points.

The model uses 304.8 mm per foot, 10 ft between floors, a 0.17 ft allowance at each interior edge and eyes 4½ inches below the top of the figure. Printed lengths round to 1 mm or ⅛ inch. Areas use the unrounded dimensions. Print the PDF on A3 at 100% and check the scale bar. Each room number matches the table of plan and inside dimensions.

### Drawing set

On a computer, choose **Export**, then **Drawing set**. On a phone, choose **Files**, then **Drawings**. Look through the sheets, click one to look closer, then choose **Save PDF** or **Save CAD**.

The set opens with a cover: the house from the street, every floor and the main numbers. To share only that page as a picture, choose **Export → Presentation** on a computer or **Files → Presentation picture** on a phone.

The PDF starts with the coloured plans and adds black line sheets on A3: a site plan with the area statement, one plan per floor with dimension chains and the position of each inside door, a column layout, two sections that also cut the plot wall, four elevations at a readable scale, a door and window schedule, a finishes schedule and a table of quantities. Section A cuts the stairs. The marks D1 and W1 on the plans match the schedule. A flat has the plan, the schedules and the quantities. The finishes schedule lists the floor, walls, feature wall, woodwork, worktop, tiles, metal and lights you chose for each room.

The column layout numbers the grid lines across and letters them down, with the distance between them, the beams and the size of each column. The quantities give the walls, plaster faces, ceilings, floors, windows, railings, slabs and columns of each floor and the plot wall, with door and window openings taken out. Waste, foundations, steel and services are not included.

The CAD file holds the same drawings side by side in DXF R12, at full size in millimetres, with one layer per kind of object (`A-WALL`, `A-DOOR` and so on). The fills of a wall are separate triangles and rectangles on `A-WALL-PATT`.

The drawings show no foundations, reinforcement or services. Column and beam positions are a concept for an engineer.

This is a concept planner. A land area does not determine the actual boundary. Check the survey, road access, setbacks, headroom, stairs, wall thickness, furniture clearances and local rules before construction. A clear plan check does not certify the design. The app does not calculate structural loads, plumbing, wiring, drainage, vehicle turning paths or building approval.

Rooms are rectangular. Automatic layouts use a rectangular portion of irregular plots. House ideas can suggest up to four bedrooms and four floors. Continue by adding or copying floors manually. The file limits are 100,000 floors and one million spaces. Available memory and rendering time limit practical use.

## Keep and exchange designs

The app keeps one working draft on this device. **Save**, **⌘S** or **Ctrl+S** keeps a separate version in **My plans**. On a phone, tap **Files** to find it. Edit the plan name there. Saving after an edit adds a new version. Saving the same unchanged version again leaves one copy. In **House ideas**, **Save copy** keeps the proposal without applying it. If you change rooms in **House ideas** and leave without **Use plan**, the app keeps your version in **My plans**, and **Undo** opens it.

The Android and desktop apps also store the undo steps and an unfinished idea after each edit, so they return after the app closes unexpectedly. If a draft cannot be opened, the app keeps the file in **My plans**.

Before you switch to another house, clear a floor or replace a furnished floor, the app keeps the current design. If it cannot keep it, it stops the change. Open **My plans → History** or **Files → History** to compare and restore up to 80 recent edits. Use **Save** to keep a restored draft. History can be lost when you close a browser tab or the app exits unexpectedly. Save an editable file to keep a backup outside the app.

- **Desktop** — Use **Export** for a PDF drawing set, a CAD file, a floor image, a 3D image or an editable `.house` file. Drop a `.house` file on the window or choose **My plans → Open a plan file**. On macOS the local folder is `~/Library/Application Support/House Planner/`.
- **Android** — Tap **Files → Import .house** to choose a plan. Use **Files → Backup** to export a `.house` file. **Image** saves the plan or 3D view. **PDF** and **CAD** hold the full drawing set. Use the system file manager to open a `.house` file with House Planner or share it to the app. The imported copy appears in **Files**. Select it to open it. The app keeps the current design until you make that choice.
- **Web** — Drop a `.house` file onto the drawing or use **My plans → Open a plan file**. On narrow screens, use **Files → Import .house**. Download a copy with **Export → Editable plan** or **Files → Backup**. Browser saves stay on this device. Moving the HTML file or clearing browser data can separate you from those saves. Private windows discard local data when they close.
- **Storage** — Exports go to Downloads on desktop and Android 10 or later. Android 9 uses the app's external files folder. Keep a separate copy before removing the app. This release reads versions 1 through 31 and saves version 31, which version 3.8 and earlier cannot open. Older files open in Enforce unless a setback falls below a specified minimum, in which case they open in Warn. Earlier files retain their walls. Use a current build on both devices.

## Build

The app needs [Blood](https://blood-lang.org) 0.0.19 in `~/.blood/bin` and no other libraries. The Makefile takes Clang from Android NDK 29.0.14206865. Set `NDK`, `BLOOD` or `BLOOD_CC` if yours are elsewhere. All four targets build on Linux.

| Command | Result |
| --- | --- |
| `make` | `build/house-planner` for Linux with Wayland |
| `make desktop` | The same, with a desktop entry in `build` |
| `make web` | `build/web/index.html`, one file that works offline |
| `make mac` | `build/House Planner.app` for Apple silicon. Needs Zig 0.16.0 for the system library stubs. |
| `make android` | `build/android/HousePlanner.apk` for ARM64 with Android 9 or later |

`make android` also needs JDK 21 and SDK platform 35 with build tools 35.0.0. Set `ANDROID_HOME` and `JAVA_HOME` to your paths. The package is signed with `build/android/development.keystore`. Keep that file: Android accepts an update only when it has the same signature. Install with

```sh
adb install -r build/android/HousePlanner.apk
```

`make run-mac` copies the app to the SSH host `mac` and opens it there.

### Packages

| Folder | Contents |
| --- | --- |
| `house` | Plans, rules, layouts, furniture, checks and the file format |
| `canvas` | 2D drawing, fonts, PNG and PDF |
| `window` | Windows, input, files and sound on the four platforms |
| `light` | Light pictures |
| `model` | The house in 3D, cameras and walking |
| `drawings` | The drawing set and CAD files |
| `app` | The interface |
| `web`, `phone`, `icons` | The web page, the Android package and the icons |

To change a rulebook, edit its JSON file in `house/rules/rulebooks` and run `blood run rulebooks.main` in that folder.
