# GFX 13e.1 — 2D draw and font atlas state

Both games use Renderer for 2D texture, material, shader, and vertex
and index buffer bindings. Renderer applies the existing grayscale
override for disabled images. DX8 keeps both the DOT3 and modulation
paths, the order of state writes and the post-draw shader invalidation.

The shared sentence renderer submits full glyph atlas copies through
Renderer and queries the maximum square texture extent there for large
fonts. DX8 uses the existing full `CopyRects` call and the smaller of
the device's width and height limits. Atlas dimensions, A4R4G4B4
format, glyph placement and filter selections retain their existing
behavior.

## Integration and checks

The 2D draw and sentence changes are separate commits based on
`b3541b66e`. Revert either commit to restore that path's direct DX8
calls. Dynamic vertex and index buffers, FVF, SurfaceClass storage
and native atlas copy still depend on DX8 behind these changes.
Renderer retains the DX8-specific grayscale program for this backend.

In Contra Invasion 2023 Online RC with the Russian localization,
compare the main menu and mission or skirmish selection screens. In a
skirmish, check HUD text, long tooltips, and the appearance of a unit
button as it changes between available and unavailable. Watch for
missing glyphs, bad spacing, or a grayscale state leaking into the
following colored icon. Reopen the menu and, if available, repeat
in a different resolution to check the viewport and text placement.
The large-font device limit and the non-DOT3 fallback need dedicated
coverage if the gameplay scenario does not reach them.

The Win32 Release reference build at `646de5cb6` built both games
and both World Builders. Both suites passed 294 automated tests. The
owner confirmed the UI and font gameplay check in Contra Invasion 2023
Online RC. The cumulative DX8 executable has SHA-256
`0C361399E41B077F4664FEE3A7D2EEEAC2F8DC32CA63277A32C2187FA3AB5068`.
Separate runtime coverage of the large-font limit and non-DOT3 fallback
remains open.
