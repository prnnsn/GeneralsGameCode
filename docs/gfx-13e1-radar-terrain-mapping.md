# GFX 13e.1 — radar terrain mapping

Radar format selection uses Renderer for the same texture capability
query and keeps the existing preference order for terrain, object
and shroud layers. The terrain layer uses the same checked mip write
mapping as the other radar layers. It uses the mapped format, row
pitch and pixel size to write the original packed colors. Mapping
failure or an undersized view skips the terrain writes.

The two commits use the texture contracts already in fork main at
`b3541b66e` and can be reverted independently. The terrain sampling,
water and bridge colors, UVs and layer order are preserved. This
change leaves the object presentation and shroud code used by #122,
#144 and #145 to their separate GFX 30 reviews. #122 and #145 also
touch W3DRadar.cpp.

The texture constructors and the backing storage and capability
queries in the DX8 adapter remain on DX8.

## Gameplay check

Use a skirmish on `[RANK] ZH Carrier is Over v2`. Choose
«США - Кибернетические Системы», whose «Штаб» grants radar.
Check the appearance and orientation of the terrain and water on the
mini-map. Move a unit out of the starting area and pan or click on
the mini-map to check alignment of the view box, shroud and blips.
Restart the match and verify that the radar redraws the terrain.

The Win32 Release reference build at `a8b2952c2` built both games
and both World Builders. Both suites passed 294 automated tests.
The owner confirmed the minimap gameplay check in Contra Invasion
2023 Online RC. The cumulative DX8 executable has SHA-256
`44B4BDA806AA84A033B53BC9A028D4AB9CB5ADD8262C3DCE6A3BE319E7B6CE79`.
