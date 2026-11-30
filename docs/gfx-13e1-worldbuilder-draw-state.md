# GFX 13e.1 — World Builder overlay draw state

The Generals and Zero Hour editors submit `DrawObject::Render`
materials, shaders, texture and buffer bindings, draw calls and state
application through Renderer. Fill mode, lighting and culling requests
keep their original cached DX8 state values. The order of sites in
each editor remains the same. The change covers map overlays, including
waypoints, trigger areas, and brush and ramp feedback.

The commit is based on `b3541b66e` and can be applied or reverted
independently of the other 13e.1 branches. The editor still uses DX8
buffer allocations, FVF and write locks. Device setup and cleanup in
`wbview3d.cpp` and other editor render paths still depend on DX8.
These are candidates for the resource and backend integration work.

Static comparison verified 73 converted calls in the Generals editor
and 66 in the Zero Hour editor against the original ordered calls.
The engine, gameplay and map file formats have no behavior changes
from these call conversions.

## Runtime check

Launch the Zero Hour editor from its build output with `-useCwd` and
the mod folder as the working directory. Open an existing map with
water and visible waypoints. In the 3D view, toggle Show Map Boundaries,
Show Waypoints and Show Trigger Areas under View. Use Select and Move
when toggling waypoint and trigger overlays because their own tools
force the overlays visible. Pan and zoom. The Show Grid command
belongs to the 2D view's message map and is unavailable in the 3D
view used for this check.

With Show Brush Feedback active, preview a stroke or a ramp between
two elevations and check the preview against the terrain. Toggle the
wireframe view and return to the ordinary view to check state
restoration. Close the map without saving. The Generals editor uses
its own asset installation and needs a separate runtime check.

The Win32 Release build at `d20c949a4` built both games and both
editors. Both game test suites passed 294 tests. The Zero Hour editor
opened and closed `[RANK] ZH Carrier is Over v2` with the mod assets
in a startup check. The map file hash matched before and after.
The owner confirmed the corrected visual overlay test in the 3D view.
The tested editor executable has SHA-256
`C26B424FBE33F5B20054CF2DF52559DEAE80D676F2F00A1CA8B9E06C4A85FDD3`.
