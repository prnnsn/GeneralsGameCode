# Invasion Engine

Invasion Engine is the engine project for **Invasion**, a mod for *Command & Conquer: Generals – Zero Hour* 1.04. A game installation supplies the original data. This repository contains the engine source and developer tools.

## Current support

- Zero Hour and World Builder Zero Hour on Visual Studio 2022 MSVC Win32, with an optional vcpkg configuration.
- Direct3D 11 is the active renderer. The DX8 reference, base Generals targets, VC6 and MinGW remain in Git history or in historical configurations.
- SIM/render separation is the current graphics priority. [Progress and acceptance](https://github.com/prnnsn/GeneralsGameCode/issues/128).

## Build

In an x86 Visual Studio developer shell with CMake and Ninja, run:

```powershell
cmake --preset win32
cmake --build --preset win32 --target z_generals
```

See the [build and CI notes](docs/ci-modernize-msvc-replay-weekly.md) for the supported matrix, replay checks and release packaging.

## Project tracking

- [Open issues](https://github.com/prnnsn/GeneralsGameCode/issues) and [pull requests](https://github.com/prnnsn/GeneralsGameCode/pulls)
- [Graphics](docs/gfx-roadmap.md), [performance](docs/optimization-roadmap.md), [INI validation](docs/ini-validation-roadmap.md), [network](docs/net-roadmap.md) and [RNG](docs/rng-roadmap.md)
- [Contributing](CONTRIBUTING.md) and [testing](TESTING.md)

## License

The engine builds on the original game source and community contributions. Copyright notices and source credits are included with the code. See [LICENSE.md](LICENSE.md) for GPL-3.0 terms and third-party notices. EA has not endorsed this project.
