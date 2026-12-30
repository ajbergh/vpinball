# View Setup

VPX offers 2 ways of rendering to the screen:
- using a [perspective camera](#Perspective-camera), this is the default and usual way to render the table when used on a desktop computer,
- using a [window projection](#Window-projection), which is designed to be used inside a pinball cabinet (cab), optionally with headtracking.



## Perspective camera
The perspective camera is the usual way of defining a view in most video games. VPX uses this when the 'View mode' is set to 'Legacy' or 'Camera'.

![Camera](img/ViewSetup-Camera.webp)

'Legacy' is the old way of defining the camera, kept for backwards compatibility. The following information applies to 'Camera' mode only.

The 'camera' view is setup by the following properties:
- Camera X/Y/Z is the view position from the bottom center of the playfield,
- Look At is the point the player is looking at, defined as a percentage of the playfield height (0% is at the lockbar, 100% at the back),
- Field Of View is the vertical field of view (25-90 degrees),
- Horizontal/Vertical Offset adjusts the position of rendered parts in the projection (lens shift),
- Table X/Y/Z Scale stretch the scene (50-150%, 'Lock XYZ Scale' keeps them equal),
- Viewport Rotation rotates the rendered view (degrees).

![Camera](img/ViewSetup-CameraDef.svg)

The perspective projection (green) is displayed on the screen (blue).

## Window projection
When VPX is used to emulate a pinball table on a TV screen inside a cabinet, the player is located on the side of the screen instead of being in front.
The rendering is also expected to be somewhat different since it is supposed to mislead the viewer into believing there is actually a real playfield 'inside' the screen, eventually using headtracking and/or 3D stereo rendering to increase this perception.

The window projection mode is a new (as of VPX 10.8) mode which tries to simulate this behavior.

![Window](img/ViewSetup-WindowDef.svg)
<sub>The window projection (green) is displayed on the screen (blue). The projection is parallel to the screen.</sub>

The 'window' mode needs to know about the physical setup of the screen. Since this setting does not change between tables, it is located in the in-game UI ([F12] > 'Cabinet Settings'):
- Screen Width and Height are the physical size of the display area (in centimeters). The width is always the longest edge of the screen,
- Screen Inclination is the angle between horizontal and the screen (degrees),
- Player X, Y, Z are the player coordinates as shown on the figure (also shown in the 'Point Of View' page in Window mode).

'Cabinet Autofit Mode' (`Player.CabinetAutofitMode`) selects 'Manual', 'Fit Table' (automatic fit without stretch) or 'Fit Screen' (automatic fit with table stretch). With automatic fitting, 'Cabinet Autofit Pos' sets the relative lower flipper position (0% bottom of screen).

In 'Manual' mode, the view can be adjusted per table ([F12] > 'Point Of View') with the following properties:
- Table X and Y scales allow to stretch the table to the screen. When set to 100%, the table size matches the real world table size. Scaling on the Y and Z axis is fixed to be always the same.
- Horizontal/Vertical offset adjusts the position of rendered parts in the projection,
- Window Top/Bottom Z offsets define the position of the screen relative to the playfield/glass of the table.

The existing implementation does not perform (yet) perspective distortion compensation. Sadly, this may lead to some distortion at the back of the screen.

<sub><sup>[Information applicable to version 10.9.0 Beta]</sup></sub>

## Cabinet Quick View Setup

For cabinet play, the **Point of View** entry in the in-game menu ([F12]) and the **Adjust Point of View** action in the frontend open a guided setup instead of the raw parameter list. It uses only the cabinet controls:

- **Left / right flipper**: adjust the current value or choose an option.
- **Start / Select**: next step, confirm, or run the selected finish action.
- **Hold Start / Select**: go back one step, or cancel from the first step.
- **Left / Right Ctrl** (the default Left/Right Magna actions): go to the previous / next step.

The flow starts with the cabinet basics and then uses the standard Point of View terms: **Display units** (Metric centimeters / Imperial inches, saved globally and only changing how values are shown), **Screen Size** (physical diagonal; the display resolution/aspect is detected and used to derive width and height, with a warning when the aspect differs), **Auto-fit** (Manual / Fit Table / Fit Screen), **Flipper Position** (with automatic fitting), **Horizontal Offset**, **Vertical Offset**, **Table X Scale**, **Table Y Scale**, **Table Z Scale** and **Viewport Rotation**. Tables still using the Legacy or Camera view mode are offered a reversible switch to **Window** with Fit Table applied; existing explicit view mode overrides are respected. In Window mode the Y and Z scales stay linked.

The finish step can save a per-table override in the table's `.ini` file, reset the view to the previous state or to the table defaults without leaving the wizard, show **Advanced controls** for the extra table-level parameters (View mode, Lock XYZ Scale, Camera X/Y/Z, Window Top/Bottom Z, Player X/Y/Z, plus the screen setup shared with Cabinet Settings), open the full **Point Of View** page, or discard and exit. Rotation is applied on save so the setup controls stay upright.
