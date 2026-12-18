# Building on Windows

Start with a recursive clone or initialize submodules in a fresh checkout.
The `muse` reference should be the public framework commit paired with the
MuseScore baseline. If you have local changes inside a submodule, preserve
them before updating it. The capture adapter and buffer live in `src/fermata`.

Use a Visual Studio 2026 developer shell with CMake, CPack, Python and the
Qt 6.11.2 x64 MSVC kit on PATH. Set QT_DIR to the kit root. Use a short
checkout path for generated MSVC files. The commands below use R:/ and
assume that any drive mapping exists in the same Windows session as CTest.

## Windows preview

Use a fresh, empty install destination. Reusing one from upstream Studio
can accidentally package obsolete binaries. The compiler and MSBuild have
separate parallelism limits. On a 16 GB machine keep both low.

~~~powershell
git submodule update --init --recursive
$env:_CL_ = '/MP2'
$env:Path = "$env:QT_DIR/bin;$env:Path"
cmake -S R:/ -B R:/msvc.build/short -G 'Visual Studio 18 2026' -A x64 `
    "-DCMAKE_PREFIX_PATH=$env:QT_DIR" -DCMAKE_INSTALL_PREFIX=R:/msvc.build/short/rc-install `
    -DCMAKE_UNITY_BUILD_BATCH_SIZE=2 -DEXTDEPS_CACHE=R:/msvc.build/extdeps-cache `
    -DMUSE_ENABLE_UNIT_TESTS=ON -DMUE_RUN_WINDEPLOYQT=OFF -DMUE_PACK_INSTALL_DIR=ON
cmake --build R:/msvc.build/short --config RelWithDebInfo --parallel 2 `
    --target translations museupdater MuseScoreStudio
~~~

The release script deploys Qt from the two source trees, copies the
offscreen plugin and license, then creates an MSI with CPack and a setup
EXE with WiX Burn. Use the WiX 3.14.1 binaries directory containing candle,
light and WixBalExtension. The ZIP contains the same runtime as the MSI.
Both packages exclude the MNX development headers, static library and
pkg-config file installed by the dependency.

~~~powershell
& ./buildscripts/packaging/Windows/PackageFermata.ps1 `
    -Build R:/msvc.build/short -WixBin R:/msvc.build/rc-wix -Output R:/msvc.build/release
~~~

Use -SkipInstall only to repackage an already verified deployment. The
script produces unsigned binaries. Keep build products out of Git. Release
assets belong beside the matching source revision and SHA256SUMS.txt.

## Isolated core tests

These tests need a C++17 compiler and CMake 3.20 or newer. They work without
Qt and the Muse submodule. On other platforms omit the Visual Studio
generator and architecture flags.

```powershell
cmake -S src/fermata/tests -B msvc.build/fermata-analysis-tests -G 'Visual Studio 18 2026' -A x64
cmake --build msvc.build/fermata-analysis-tests --config Release
ctest --test-dir msvc.build/fermata-analysis-tests -C Release --output-on-failure
```

## Launch

From the repository root, run

```powershell
& '.\msvc.build\short\rc-install\bin\MuseScoreFermata5.exe'
```

Use View > Fermata View to switch workspaces. Panels and settings are available
from the workspace toolbar and each panel's Settings button.
