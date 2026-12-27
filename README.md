# wxl-modern-scene

A [WarcraftXL](https://github.com/WarcraftXL/wxl-core) extension for the 3.3.5a client (12340): a DLL the core loads
that makes the world's depth and view-space normals readable as textures every frame, tells which world boxes are
surely hidden, publishes the world's fog state, reads the lights of a retail map's light file, and draws the passes that
act on the whole image (colour grading, ambient occlusion, sun shafts). Other extensions use what it makes
through four services, `wxl.scene`, `wxl.scene.occlusion`, `wxl.scene.fog` and `wxl.maplight`, declared in the SDK (`wxl/Scene.hpp`,
`wxl/SceneOcclusion.hpp`, `wxl/SceneFog.hpp`, `wxl/MapLight.hpp`).

A renderer that lights with lamps (`wxl.gxlamps`, declared in `wxl/GxLamps.hpp`) is told those of the world in each frame, before
the ground is drawn: the lights of the map's file, the client's model lights (each as at most three lamps that end within 60
yards), and a white one the player's character carries, which does not light its bearer. On a map with lights of its file, the
own lights of the scenery's models (the map's doodads and those of its buildings) are left out: the file has them already. Those
of units, of what they carry, of the world's objects, of missiles and of spells are told on every map. Without such a renderer
nothing is read or told.

## Build

An x86 (Win32) DLL against the WarcraftXL SDK 1.2. From Linux, with the SDK's mingw-w64 toolchain:

```sh
./build.sh --sdk <sdk prefix> --test
```

From Windows, with Visual Studio:

```sh
cmake -S . -B build -A Win32 -DCMAKE_PREFIX_PATH=<sdk prefix>
cmake --build build --config Release
ctest --test-dir build -C Release
```

The shaders in `programs/` are compiled when the game starts: no shader compiler is needed to build.

## Documentation

In the WarcraftXL documentation, `extensions/wxl-modern-scene/`: install, settings, the services, the occlusion, the fog
state (`fog-state.md`), the map lights (`map-lights.md`), the post effects (`post-effects.md`), build and tests,
troubleshooting.

## License

GNU General Public License v3.0 or later, see [LICENSE](LICENSE).
