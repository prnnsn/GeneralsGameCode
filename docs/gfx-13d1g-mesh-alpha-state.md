# GFX 13d.1g — mesh opacity alpha reference through Renderer

The shared WW3D mesh renderer sets and restores the alpha-test reference
through the renderer interface. The DX8 adapter uses the same cached
device-state writes. The threshold stays proportional to the opacity
override before drawing and returns to 0x60 afterwards. This exposes the
per-draw value required by the DX11 shader without changing mesh ordering.

In Contra Invasion 2023 Online RC, order a stealth Rebel at the Stealth
General's Barracks. Move the unit and stop it to trigger the stealth
transition. Check the friendly model during the transition and the
appearance of adjacent models. Revert this slice and rebuild to restore
the direct DX8 state writes.

The Win32 Release branch based on fork main `b3541b66e` built both games
and both World Builders and passed 294 automated tests per game. The
owner confirmed the gameplay check on the local Contra Invasion 2023
Online RC baseline with this same alpha-state change. The tested executable
has SHA-256 `C054FBAF67FC4D622C935895109D93A4009344B63CECE22E534DCC4C64D791F1`.
