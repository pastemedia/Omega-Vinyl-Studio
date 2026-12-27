# Omega Vinyl Studio 0.2

An offline Qt 5 desktop vinyl editor and HP-GL plotter utility. Early development build targeting Windows 7 SP1. Actual Windows 7 and hardware qualification are pending.

## Running on Windows

From a successful Windows desktop Actions run, download the matching x64 or Win32 artifact and extract the entire archive. Install the matching Windows 7 compatible Microsoft Visual C++ 2019 runtime (14.29) and ensure the SP1 machine has Universal CRT and SHA-2 updates. Start OmegaVinylStudio.exe from the extracted folder. A current Windows host can build the application. The Windows 7 target is for runtime use.

Use trusted local artwork and projects only. Both Windows 7 and this Qt version are legacy software. Keep production machines offline.

## Workspace

- The rulers follow the sheet origin in millimetres as you zoom and scroll. Drag down from the top ruler for a horizontal guide or right from the left ruler for a vertical guide. Use Guides for exact positions. Right-click a line to remove it. Guide edits support undo and redo.
- Grid controls the grid display and grid snapping. Choose a spacing from 1 to 50 mm. At low zoom only major grid lines are drawn. Snap (F8) aligns moving selection edges and centres to guides, visible artwork and sheet anchors within six screen pixels. The grid snaps the top-left corner when no other target is close. Hold Alt while dragging for free movement.
- Ctrl-click several objects. Align to Selection moves objects independently within their combined bounds. Align to Sheet moves the whole selection together. Centre X and Centre Y act on one axis each.
- Click a vinyl swatch to recolour selected objects and set the colour for new artwork. The first large swatch opens a custom picker. Colours do not filter cut output. Use the object checkboxes to exclude artwork.
- Guides and grid lines never cut. The editor reads v0.1 projects. Save a separate copy for v0.2 because older versions cannot open the new guide-aware format.

## First plot

1. Set media width and length to the actual usable travel in millimetres. Create a rectangle, select it and apply 50 × 25 mm at X=10, Y=10. Add a 10 mm circle inside it. Wheel zooms and Ctrl+0 fits. Drag to move, Ctrl-click to multiselect.
2. Save a .cutproj file. Reopen it and check dimensions. Toggle object visibility to exclude paths. Colour is visual only. All visible objects are plotted.
3. Preview and cut shows blade motion, dashed travel, open paths and removed duplicates. Verify the circle comes first. Export PLT. The rectangle must span 2000 × 1000 device units.
4. Use **pen and paper** before a blade. Check scaling, feed direction and origin. Artwork coordinates start at top left. The plotter uses bottom left, so top-aligned jobs may feed nearly the full sheet length.
5. Send only to a verified generic HP-GL device at 40 units/mm with matching baud, 8N1, no handshake and a working COM or USB serial driver. Set speed, force and blade compensation on the device. Use the hardware stop button for buffered motion. A successful transfer does not confirm cutting completed. Inspect interrupted jobs before sending again.

## Tools and limits

- Pen draws lines and cubic curves. Nodes moves endpoints or handles. Text becomes outlines immediately. Set sizes in mm. Subtract cuts later objects from the earliest selected object.
- Import reads basic SVG paths at 96 dpi and traces dark regions of PNG, BMP or JPEG into pixel-edge contours. SVG text should be outlined first. Raster traces start at 100 mm image width. Check geometry before production.
- Mirror, horizontal copies and individual 3 mm weeding boxes are applied to the output only. Closed contours sort by absolute area for simple nested shapes. Identical point sequences are filtered after quantization. Open contours are allowed.
- Local recovery and up to 50 history states. Save important work separately. No print registration, optical scanning, advanced nesting, PDF/EPS or vendor-specific protocols yet.

## Build

Use Git, CMake 3.20 or newer, Visual Studio 2019 desktop C++ (v142) and Qt 5.15.2 MSVC with Qt Declarative and Serial Port. In a developer command prompt:

```bat
set "QTROOT=C:\Qt\5.15.2\msvc2019_64"
set "PATH=%QTROOT%\bin;%PATH%"
cmake -S . -B build -G "Visual Studio 16 2019" -A x64 -DCMAKE_PREFIX_PATH="%QTROOT%"
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
windeployqt --release --no-compiler-runtime build\Release\OmegaVinylStudio.exe
```

For 32-bit, use the x86 Qt kit, -A Win32 and a separate build directory. On Linux, install Qt 5.15 Widgets, Qml and SerialPort development packages, build with CMake and run CTest using QT_QPA_PLATFORM=offscreen.

Tests cover tracing, mirroring, copies, duplicate removal, clipping prevention, HP-GL coordinates, project restoration, undo and preview. They do not send device commands.

NanoSVG header from memononen/nanosvg commit 239e102ec2c691f2902e20ace2ed36ee4a35cfe6 retains its original licence. Review Qt redistribution terms and include required notices and source access before distribution.
