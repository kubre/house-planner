# How the building rules work

Open Rules and search for your state or city. "Rules ready" means the app has a rulebook for it. "No rules yet" means we found no readable rulebook, so you type the numbers yourself. Most states share one rulebook. Cities, hill areas and old towns with their own rules have separate entries.

The app fills in the limits for your road width and plot size, and updates them when either changes. Choosing a place never moves your rooms.

## House types

Choose Detached, Semi-detached, Row house or Old town where the rulebook treats them differently. A semi-detached house shares one side wall. You can choose the side, or type 0 for its gap. Old town means the congested area marked on the development plan, or an old village area.

## Enforce, Warn or No rules

| Mode | What happens |
| --- | --- |
| Enforce | A wall stops at the limit, and the app refuses an edit that breaks one. |
| Warn | You can cross a limit. A red mark shows where. |
| No rules | The lines stay on the plan as guides. |

Rooms can never overlap or leave the plot. If a house already breaks a rule, the app switches from Enforce to Warn by itself. All three modes ignore differences of 20 mm or less.

## How the app counts

- A storey is 3 m high. With custom rules it is 3.048 m.
- Floor area is the largest total the rulebook allows, including the part you pay for. An amber bar means the house is above the free amount.
- Uttar Pradesh, Haryana and the planned areas of Punjab set limits in slabs of plot area. The app adds the slabs up.
- Some gaps start at the centre of the road. The app takes the main road width you enter.
- With custom rules, parking, terraces, gardens and open areas without walls do not count towards floor area.

Local offices count some of these differently. Compare the totals with yours.

## Maharashtra

The numbers come from the [Unified Development Control and Promotion Regulations](https://dtp.maharashtra.gov.in/en/acts-rules/), January 2025 edition. Later amendments are missing.

| Check | Regulation | What the app does |
| --- | --- | --- |
| Gaps | 6.1, 6.2 | Sets the gap for each side. Above three storeys the side and rear gaps grow. The app uses the same heights in old town, which is an assumption. |
| Floor area | 6.1, 6.3, 6.6, 6.8 | Shows the largest total with paid area and the 60% ancillary allowance |
| Height | 6.10 | 24 m on roads under 12 m wide, then the limit for your type of city |
| Balconies | 9.14 | Depth, and distance to the plot edge |
| Bathrooms | 9.4 | Area and width |
| Stairs | 9.28, 9.29 | Width, tread and riser for an individual house |
| Parking | 8.2 | Car spaces needed against the ones that fit |

## What the app does not check

- Windows, ceiling height, flood lines, highway building lines, heritage areas and special roads.
- The gap to a second road on a corner plot, except in Maharashtra.
- Layout plans, zoning plans and local plans. These can be stricter than the rulebook.
- Amendments published after the date listed for the rulebook in [SOURCES.md](../house/rules/rulebooks/SOURCES.md).

Ask your architect and local authority before you build.
