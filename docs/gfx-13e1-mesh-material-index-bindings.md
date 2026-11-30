# GFX 13e.1 — index buffer bindings for mesh material passes

The three additional mesh material paths bind their index buffers
through the existing Renderer overloads. This covers static and skin
mesh bindings and the dynamic index list produced by per-polygon
culling. The DX8 adapter receives the same buffer and base offset in the
original order. Buffer ownership and pass scheduling are unchanged.

In Contra Invasion 2023 Online RC, scout an enemy structure and then
leave until terrain and structures dim again. Compare the building
silhouettes in sight and under fog. Check any visible behind-building
unit indicators near the edge of a structure. The game build exercises
the DX8 reference bindings. Revert this commit and rebuild to recover
the previous calls.

The Win32 Release branch based on fork main `b3541b66e` built both games
and both World Builders and passed 294 automated tests per game. The owner
confirmed the gameplay check on the local Contra Invasion 2023 Online RC
baseline with the same index binding change. The tested executable has
SHA-256 `EE7638D3B1B0DB913F170045DFE9CE94B917972B7724D508E2F38EFC5A609057`.
