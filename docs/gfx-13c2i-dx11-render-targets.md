# GFX 13c.2i — DX11 render targets, depth/stencil and viewport

The first native target set reuses the checked neutral descriptors from #116. It supports matching single-sample BGRA and D24S8 surfaces with an in-bounds viewport. It publishes the set after all textures and views are created. DX8's larger depth surface rule remains in the neutral contract.

The standalone Win32 probe renders with a sub-viewport. Separate cases prove depth rejection, stencil rejection and a successful color write by inspecting the actual GPU pixels. Mismatched target sizes and an out-of-bounds viewport must preserve the existing set. Revert this commit to restore the previous offscreen probe.
