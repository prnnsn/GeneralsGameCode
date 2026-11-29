# GFX 13d.2c — neutral color-write mask for stencil shadows

Both games use the renderer interface to query, disable and restore color
writes around the stencil volume passes. The DX8 adapter keeps the native
capability query, raw device read and existing cached writes. The two volume
passes still run before the color mask is restored and the composite is
drawn. The blend fallback and the failure behavior of the device read
remain in the same path.

In Zero Hour and Invasion Panel, enable volume shadows and watch solid
geometry cast shadows across units and terrain. Move the camera while
shadows cross a unit silhouette and check that later transparent effects,
such as smoke, still draw. Repeat with shadows disabled. This checks the
DX8 reference path used during the DX11 migration.

The Win32 Release candidate based on fork main `b3541b66e` built both
games and both World Builders and passed 294 automated tests per game.
The owner confirmed the gameplay check in Contra Invasion 2023 Online RC
on the existing local game baseline with the same color-mask change.
The tested executable's SHA-256 is
`6969E34323E08469F8112E35E588B090F29A8A4FDDD99546D9B258D0483B0847`.

Revert this commit and rebuild to restore the previous callers.
