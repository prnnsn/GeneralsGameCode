# GFX 13d.2a — DX11 state translation and caching

`DX11FixedFunctionStates` translates the legacy renderer's depth and stencil
tests, winding, additive blend factors, and texture filter and address settings
into DX11 state objects. A device-scoped cache keys each object on every
supported descriptor field. Stencil reference and sampler slot stay at the
call site. The stencil equations apply to both faces, as in the legacy
single-sided stencil configuration. For blending, the alpha channel uses the
alpha component of the legacy factor.

The sampler supports independent point and linear filters, no mip selection
relative to the bound view, and DX11 anisotropic filtering for the combined
anisotropic minification and magnification case with linear mips. It rejects
mixed anisotropic requests that cannot be expressed exactly by this mapping.
The renderer's policy for those requests, legacy Z-bias and the order of
game render passes require caller-specific integration.

Run the Win32 standalone probe on hardware and WARP as in
[13c.2a](gfx-13c2a-dx11-immutable-buffers.md). It reads back culling, RGBA blend
results, point and linear sampling, and depth and masked stencil writes across
two draws. It also checks that an invalid sampler request preserves the
previous result and that repeated requests reuse an existing state.

The stencil shadow fixture models overlapping front and back fragments from
the single high-bit occlusion mode in Zero Hour. With color writes disabled,
it increments with wrapping, decrements with saturation, and composites
through a masked count with destination-color blending. Reversing the
pair from a clear stencil leaves a visible false shadow. The fixture covers
state and ordering at the fragment level. The game scene owns volume
geometry, opposing cull modes and the placement of the composite pass.

The DX8 game and editor targets are unchanged. Revert this slice to drop the
standalone state translation and its tests.
