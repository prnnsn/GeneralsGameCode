# GFX 13d.1h — affine texture coordinates through Renderer

The scale and grid texture mappers, including the inherited linear-offset
mapper, submit their calculated matrix and mesh UV index through Renderer.
The DX8 backend issues the same matrix update, cached pass-through UV
selection and two-component transform in the original order.

In Contra Invasion 2023 Online RC, the Cybernetic faction can order Sentry
and Guardian drones at its War Factory. The `NewSentryDr.w3d` and
`NewGuardDr.w3d` models each contain a linear-offset mapper with
`UPerSec=1.0`. Compare the moving texture on the drones at rest and while
moving against the previous build. Revert this commit and rebuild to
return to direct DX8 calls.
