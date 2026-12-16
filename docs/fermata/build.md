# Building on Windows

Use the existing Visual Studio 2026 Build Tools, Qt and CMake installation
recorded in `msvc.build/short/CMakeCache.txt`. This cache was configured with
the repository mapped to `R:/`. If that drive is available, map it to the
repository root before building. Check existing mappings first.

```powershell
subst
subst R: D:\BACKUP\GITHUB\Ani\MuseScore-Fermata
& 'C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' --build R:/msvc.build/short --config RelWithDebInfo --target MuseScoreStudio --parallel 8
```

The build target produces the executable in the build tree. Use the install
target to refresh the existing runnable installation when needed.

```powershell
& 'C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' --build R:/msvc.build/short --config RelWithDebInfo --target INSTALL --parallel 8
& 'R:\msvc.build\short\install\bin\MuseScoreStudio5.exe'
```

The Muse framework is a Git submodule. Initialize it at the recorded revision
when checking out the feature branch. The audio capture changes live in that
submodule. Preserve local submodule changes before updating it.

## Isolated analysis tests

```powershell
cmake -S src/fermata/tests -B msvc.build/fermata-analysis-tests -G 'Visual Studio 18 2026' -A x64
cmake --build msvc.build/fermata-analysis-tests --config Release
ctest --test-dir msvc.build/fermata-analysis-tests -C Release --output-on-failure
```

## Launch

From the repository root, run

```powershell
& '.\msvc.build\short\install\bin\MuseScoreStudio5.exe'
```

Use View > Fermata View to switch workspaces. Panels and settings are available
from the workspace toolbar and each panel's Settings button.
