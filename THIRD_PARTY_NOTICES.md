# Third-party notices

Model Shots itself is developed by centerAI.eu (<https://centerai.eu>) and released under the MIT License (see `LICENSE`). The release package
(`ModelShots-<version>-win64.zip`) also contains the following third-party software.

## Qt 6.8.3 (LGPL-3.0)

- Used under the GNU Lesser General Public License v3 (`licenses/lgpl-3.0.txt`), which refers to
  the GNU General Public License v3 (`licenses/gpl-3.0.txt`).
- Model Shots links Qt **dynamically**: the Qt libraries are the separate `Qt6*.dll` files and the
  `platforms\`, `styles\` and similar plugin folders next to `ModelShots.exe`. You may replace them
  with your own build of Qt 6.8 (binary compatible, same major.minor version).
- Qt is copyright The Qt Company Ltd. and other contributors. Qt is built from the unmodified
  official sources, which are available at <https://download.qt.io/archive/qt/6.8/6.8.3/>.
  More about Qt licensing: <https://www.qt.io/licensing/>.

## F3D 4.0.1 (BSD-3-Clause)

- The package includes the portable build of F3D in the `f3d\` folder. It is started as a separate
  program (command line), not linked into Model Shots.
- F3D is copyright its authors, licensed under BSD-3-Clause: <https://github.com/f3d-app/f3d>.
  Its licence text is in `f3d\share\licenses\f3d`.
- The libraries bundled inside F3D (VTK, OpenCASCADE, assimp, USD and others) keep their own
  licences, which are in `f3d\share\licenses` (one folder per component).

## Microsoft Visual C++ Redistributable (Microsoft)

- `vc_redist.x64.exe` in the package is the unmodified Microsoft Visual C++ 2015-2022
  Redistributable installer. It is redistributed under the Microsoft Visual Studio redistribution
  terms: <https://visualstudio.microsoft.com/license-terms/>. Microsoft owns its copyright.
- The MSI installer (`ModelShots-<version>-win64.msi`) has no `vc_redist.x64.exe`; instead it puts
  the unmodified runtime DLLs (`msvcp140*.dll`, `vcruntime140*.dll` and the others from the
  redistributable `CRT` folder) next to `ModelShots.exe`, under the same terms.
