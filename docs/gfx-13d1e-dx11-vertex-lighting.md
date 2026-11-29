# GFX 13d.1e — DX11 directional vertex lighting

This slice adds the checked NORMAL attribute and a lit XYZ vertex variant. It accepts a view-space normal transform and up to four directional lights. It accumulates diffuse lighting, combines global ambient and material emissive, and takes diffuse and alpha from the material or vertex COLOR0. The normal normalization toggle matches the distinct paths in the legacy renderer. Point lights, specular, and alternate ambient or emissive color sources remain candidates for a caller-specific comparison.

Run the standalone probe on hardware and WARP as in [13c.2a](gfx-13c2a-dx11-immutable-buffers.md). Expected pixels cover normalization on/off, opposite light directions, contributions from multiple lights, and both diffuse sources. Revert this slice to keep the unlit and fogged shaders.
