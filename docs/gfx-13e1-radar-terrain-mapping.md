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
