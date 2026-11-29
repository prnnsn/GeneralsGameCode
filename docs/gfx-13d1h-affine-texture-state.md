# GFX 13d.1h — affine texture coordinates through Renderer

The scale and grid texture mappers, including the inherited linear-offset
mapper, submit their calculated matrix and mesh UV index through Renderer.
The DX8 backend issues the same matrix update, cached pass-through UV
selection and two-component transform in the original order.

In Contra Invasion 2023 Online RC, the Cybernetic faction can order Sentry
and Guardian drones at its War Factory. The `NewSentryDr.w3d` and
`NewGuardDr.w3d` models each contain a linear-offset mapper with
`UPerSec=1.0` on both tread meshes. Check that both treads scroll while
driving and turning, and stop scrolling when the vehicle stops. Revert
this change and rebuild to return to direct DX8 calls.

The Win32 Release branch based on fork main `b3541b66e` built both games
and both World Builders and passed 294 automated tests per game. The owner
confirmed the gameplay check on the local Contra Invasion 2023 Online RC
baseline with this same affine texture state change. The tested executable
has SHA-256 `766CBD82B8C013EAE095299EF98BD8B726EC2793B195E5B29A55628A21E7896F`.
