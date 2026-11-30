# GFX 13d.1d — DX11 linear vertex fog

Translates the linear vertex fog used by the DX8 wrapper. It selects absolute view-space z or radial camera distance, calculates the visibility factor per vertex, and blends RGB after texture stages and alpha testing. The black and white modes use the corresponding colors from `ShaderClass::Apply`. Fragment alpha passes through. The renderer will need to supply the selected fog mode and ranges when connected to game materials.

The Win32 standalone probe covers near and far clamping, the midpoint, depth versus range fog, and black and white modes. Run it on hardware and WARP using [13c.2a](gfx-13c2a-dx11-immutable-buffers.md). This slice covers transformed XYZ only. Specular-alpha fog for pretransformed and legacy programmable paths requires its own translation and scene comparison.
