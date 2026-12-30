# Omega Vinyl Studio — Operator Manual

Offline desktop vinyl design, tracing, and plotter production studio for Windows 7 SP1 and Linux (Qt 5). Works completely locally without ArtCut, cloud accounts, or internet access.

---

## 1. Quick Start (First 5 Minutes)

1. **Set sheet size:** In the **Design** workspace, set **Media width** and **Length** in the right-hand properties dock (change defaults for new projects in **Studio → Preferences** / `Ctrl+,`).
2. **Create or import artwork:**
   - Use the left toolbar for **Text** (`Ctrl+T`), **Rectangle**, **Ellipse**, **Pen**, **Nodes**, **Weld / Subtract / Intersect**, and **Offset**.
   - Use **Import / Trace** (`Ctrl+I`) to open SVG/DXF vectors or trace a PNG/JPG logo.
   - Use `Ctrl+C`, `Ctrl+X`, and `Ctrl+V` to copy/cut/paste vector objects within or across project tabs, and `Ctrl+D` to duplicate in place.
3. **Save your project:** Press `Ctrl+S` to save in place (or **Studio → Save as...** / `Ctrl+Shift+S` to save a new copy). Previous versions are backed up automatically in **Project library** (`Ctrl+Alt+P`).
4. **Preview and cut:** Click the **Preview and cut** button (or open **Cutting → Preview and cut...**), inspect the tool path and pass count, then choose **Send job...**, **Add to cutter queue**, **UDisk...**, or **Export PLT / DMPL**.

---

## 2. Which Cutting Tool to Use

Omega includes specialized workspaces for different shop workflows. Start with **Preview and cut** for everyday single sheets:

| Goal | Recommended Tool | Shortcut / Menu |
| --- | --- | --- |
| **Quick single-sheet cut, UDisk, or direct send** *(default)* | **Preview and cut** | **Cutting → Preview and cut...** (or green button in sidebar) |
| **Place copies in a grid, rotate/mirror, add weed borders, or switch pen/vinyl** | **Cut & Plot** | `Ctrl+Alt+X` (**Cutting → Cut & Plot...**) |
| **Preflight duplicate/sharp cuts, tune VS/FS speed & force, inspect paths** | **Plotter Control Centre** | `Ctrl+Alt+C` (**Cutting → Advanced production → Plotter Control Centre...**) |
| **Queue, schedule, pause, repeat, or recover jobs across cutters** | **Cutting Manager** | `Ctrl+Alt+J` (**Studio → Cutting Manager...**) |
| **Long roll tiling, nesting, or multi-panel tracking** | **Optimize / tile** or **Roll production** | `Ctrl+Alt+L` or **Cutting → Advanced production → Roll production...** |
| **Printed stickers with optical/manual registration marks** | **Print & Cut Registration Studio** | `Ctrl+Alt+R` (**Cutting → Advanced production → Print & Cut Registration Studio...**) |

---

## 3. Setting Up Your Cutter

Open **Cutting → Cutter setup & drivers** to configure any supported HP-GL or experimental DMPL mode 2 cutter.

### Connection Types

- **USB Serial (COM port, 8N1):** Install the cutter manufacturer's Windows USB serial driver first. Use **Detect USB devices...** (set baseline unplugged, then plug in one cutter) and confirm the new COM port in Windows Device Manager. Run **Connection wizard...** to test port access and optionally bind the unique USB adapter ID (VID/PID/Serial) so Windows COM renumbering never sends cuts to the wrong machine.
- **Direct TCP / RAW (LAN):** Confirm the cutter's IPv4 address and documented RAW TCP port from its manual. Select **Output → Direct TCP / RAW** in job setup, pen/test previews, or Machine Check, run **Check connection**, confirm language support, and optionally save the endpoint for that profile.
- **Windows Printer / RAW:** Only for a confirmed compatible Windows plotter printer queue backed by a hardware port (not `FILE:` or `PORTPROMPT:`).
- **UDisk (Offline Flash Drive):** Open **UDisk...** from any cut or pen preview. Choose the drive or staging folder and an 8-character name (`A–Z`, `0–9`, `_`, `-`). Omega validates bounds and strokes, writes `.PLT` (HP-GL) or `.DMPL` (DMPL 2), and reads every byte back to verify integrity. Always safely eject the drive.

### ARC Sign X1200TF Standalone Setup

1. Open **Cutting → Cutter setup & drivers → ARC Sign X1200TF...**.
2. Click **New X1200TF profile...**, enter the verified command language, units/mm, usable X width (≤ 1219.2 mm), and axis directions. Leave panel `Scale X 10000 / Y 10000` unchanged.
3. For **USB**, run **Detect USB devices...** then **Check USB serial access...** with the blade removed.
4. For **LAN**, verify subnet match with **Refresh adapters**, enter the documented TCP port, click **Check TCP access**, and click **Save for this profile**.
5. For **UDisk**, click **Preview for UDisk...** (or open **Driver Manager → Setup review → Preview with pen...**) and choose **UDisk...**.

### 4-Foot ArtCut Migration (Bravo BX / MyCut MC)

1. Close ArtCut and leave the cutter idle.
2. Open **Cutting → Cutter setup & drivers → USB and ArtCut setup → Detect USB devices...** to identify the COM port.
3. Choose **New Bravo BX Series (4 ft)...** or **New MyCut MC Series (4 ft)...**, copy verified ArtCut settings (protocol, units/mm, usable width ≤ 1219.2 mm, baud, flow control, axes), review all 10 offline patterns, and bind the COM port in **Connection wizard**.

---

## 4. Pen Trials, Calibration & Hardware Safety

Treat every new PC + driver + cutter combination as unverified until it passes physical checks with a **pen** first.

1. **Always test with a pen before mounting a blade:** Open **Cutting → Cutter setup & drivers → Plotter Driver Manager → Setup review...**, select a pattern, and choose **Preview with pen...**. Pen plots keep axis mapping and travel calibration while omitting blade offset, overcut, speed (`VS`), and force (`FS`).
   - Serial, Direct TCP/RAW, Windows RAW (via **Output...**), and **UDisk...** are all available from pen and test previews.
2. **Verify scale and drift:** Use **Cutting → Calibration & diagnostics → Calibrate cutter...** to plot an uncorrected pen reference (`100 × 100 mm` up to `100 × 5000 mm`), measure centre-to-centre, and record edge drift.
3. **Dial in blade offset and overcut on scrap vinyl:** Open **Machine Calibration Studio...** (`Ctrl+Alt+F`) or **Blade offset calibration...** to verify corner closure, weeding, and liner integrity before production.
4. **Emergency stop & recovery:**
   - **Always use the cutter's physical stop button to halt blade motion immediately.**
   - Pressing `F12` during a host transfer stops further host output (buffered commands in the cutter may still execute).
   - Pressing `F12` / **Lock panel** in **Plotter Control Panel** (`Ctrl+Alt+H`) closes the serial link and requires manual inspection before reconnecting.
   - Omega never auto-retries a failed or interrupted transfer. Inspect the vinyl and clear machine buffers before queuing a full re-cut in **Cutting Manager**.

---

## 5. Everyday Design & Production Workflows

- **Workspaces:** Switch between **Design** (`Ctrl+Alt+1`), **Trace** (`Ctrl+Alt+2`), and **Cut** (`Ctrl+Alt+3`) in the top bar.
- **Typography & Signs:** Use **Text Studio** (`Ctrl+T`) for live lettering (including Meetei Mayek via bundled Noto font) and **Sign designer** (`Ctrl+Alt+S`) for multi-layer badges/backings. Double-click live lettering to re-edit, or press `Ctrl+Shift+O` to convert to raw paths.
- **Tracing & Vector Cleanup:** Use **Image Tracing Studio** (`Ctrl+I`) or **Trace clipboard image** in the Trace workspace, then run **Vector cleanup** (`Ctrl+Alt+V`) to remove micro-specks, overlaps, and open gaps.
- **Smart Routing & Nesting:** In **Cut preview → Compare routes**, compare **Smart lettering** against travel/reverse-feed routes. In **Production → Optimize / tile**, compare row layouts against nested layouts to save vinyl length.
- **Multi-Colour Cuts:** Use **Multi-colour production** (`Ctrl+Alt+M`) to separate vinyl colours into individual sheets with alignment marks.

---

## 6. Hardware Qualification Checklist (Windows 7 SP1 & Cutter Sign-Off)

Before moving a newly configured PC + cutter pair into live production, run this checklist and export the signed-off report from **Driver Manager → Setup review → Review report...**:

1. **System & Install:** Record Windows version/SP, architecture (`x64`/`Win32`), VC++ 2019 runtime, USB driver version, and SHA-256 verification of the installer/portable build.
2. **Connection Verification:**
   - *USB:* Confirm `Detect USB devices` detects plug/unplug cleanly, COM port matches Device Manager, and USB adapter binding (if serial number is unique) locks to the correct bridge.
   - *LAN:* Confirm `Refresh adapters` subnet match, `Check TCP access` opens cleanly without unsolicited data, and endpoint saves per profile.
   - *UDisk:* Confirm FAT32/exFAT flash drive writes verified `.PLT`/`.DMPL` file and cutter LCD opens it cleanly.
3. **Pen Accuracy & Axes:** Run `Square + triangle`, `Axis steps`, and `Lettering 5 mm` with a pen. Verify actual X/Y dimensions within shop tolerance, positive X/Y orientation, clean tool lift, and return to origin.
4. **Physical Stop & Fault Handling:** Verify physical stop halts motion immediately. Trigger `F12` during a pen transfer and verify no auto-retry occurs and **Cutting Manager** flags inspection before re-cut.
5. **Scrap Vinyl Cut & Tracking:** Mount blade, verify offset/overcut/corner closure/weeding on scrap vinyl, and run a representative long feed check for roller tracking and edge drift.

---

## 7. Troubleshooting

- **No COM port appears when plugging in USB:** Check Windows Device Manager for missing vendor USB-serial drivers (CH340/FTDI/CP210x/vendor driver) or an installed Windows printer queue. Never use a USB-A to USB-A cable on a UDisk port.
- **USB serial is inactive:** Standalone profiles (such as ARC Sign X1200TF) start with USB serial inactive so LAN and UDisk work immediately. Click **Output...** for Direct TCP/RAW, use **UDisk...**, or run **Connection wizard...** to confirm 8N1 baud and flow control.
- **Output blocked / stationary cut error:** Inspect tiny paths or duplicates that collapse to zero length at the cutter's resolution (`units/mm`), or check that artwork fits inside the profile's **Usable X width** and media margins.
- **Windows 7 launch error (missing DLL / CRT):** Install the matching Microsoft Visual C++ 2019 runtime (`14.29`, x64 or x86) and Windows 7 SP1 Universal CRT / SHA-2 updates.
- **Release history:** Open **Help → Release notes** to read the full version changelog in `README.md`.
