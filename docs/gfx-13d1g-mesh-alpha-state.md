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
