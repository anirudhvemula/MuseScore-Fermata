# Fermata source map

## Application and documentation

- docs/fermata/files.md
- docs/fermata/architecture.md
- docs/fermata/build.md
- docs/fermata/testing.md
- docs/fermata/workspace.png
- src/app/appfactory.cpp
- src/app/CMakeLists.txt
- src/appshell/appshellcommands.h
- src/appshell/fermataviewsettings.h
- src/appshell/internal/appshellcommandscontroller.cpp
- src/appshell/internal/appshellcommandsregister.cpp
- src/appshell/internal/appshellcommandsstate.cpp
- src/appshell/internal/appshellcommandsstate.h
- src/appshell/internal/appshellconfiguration.cpp
- src/appshell/qml/MuseScore/AppShell/CMakeLists.txt
- src/appshell/qml/MuseScore/AppShell/NotationPage/FermataChoiceMenu.qml
- src/appshell/qml/MuseScore/AppShell/NotationPage/FermataPanel.qml
- src/appshell/qml/MuseScore/AppShell/NotationPage/FourierStudio.qml
- src/appshell/qml/MuseScore/AppShell/NotationPage/InstrumentFingerboard.qml
- src/appshell/qml/MuseScore/AppShell/NotationPage/SonicPiCode.qml
- src/appshell/qml/MuseScore/AppShell/NotationPage/NotationPage.qml
- src/appshell/qml/MuseScore/AppShell/appmenumodel.cpp
- src/appshell/qml/MuseScore/AppShell/fermataplot.cpp
- src/appshell/qml/MuseScore/AppShell/fermataplot.h
- src/appshell/qml/MuseScore/AppShell/fermataviewmodel.cpp
- src/appshell/qml/MuseScore/AppShell/fermataviewmodel.h
- src/appshell/qml/MuseScore/AppShell/fouriermodel.cpp
- src/appshell/qml/MuseScore/AppShell/fouriermodel.h

## Core and integration points

- `src/fermata` contains the capture queues, analysis, FFT, instrument
  assignments, code timeline and Sonic Pi generation. The library and
  standalone tests use C++17.
- `src/fermata/fermataaudiomodule.cpp` registers the desktop capture engine.
  The framework submodule stays at the public MuseScore baseline.
- `src/fermata/sonicpiscore.h` adapts MuseScore playback events for the
  workspace and `src/importexport/midi/internal/sonicpiwriter.cpp`.
- `src/playback/internal/playbackcontroller.cpp` sends seek notifications.
- `src/notation/view/internal/notationviewcontroller.cpp` implements
  [instrument fit modes](score-zoom.md).
- `src/fermata/tests` contains standalone, native and offscreen checks.
  See [testing](testing.md) and [building on Windows](build.md).

## Release and project safety

- The converter and project export scenario share the synchronous Ruby
  helper in src/fermata/atomicexport.h.
- Open and save scenarios in src/project/internal protect local legacy
  projects and distinguish editable scores from exports.
- buildscripts/packaging/Windows/PackageFermata.ps1 deploys the runtime.
  Installer/WIX.template.in and Installer/FermataBundle.wxs describe the
  MSI and EXE. See the [verification log](release-log.md).
