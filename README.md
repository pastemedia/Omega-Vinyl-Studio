# Omega Vinyl Studio 10.4.0

An offline Qt 5 desktop vinyl editor and plotter utility with HP-GL and experimental DMPL mode 2 output. Release candidate targeting Windows 7 SP1. Actual Windows 7 and hardware qualification are pending.

## ARC Sign X1200TF in 10.4.0

Open **Cutting → ARC Sign X1200TF**. Omega works locally without ArtCut, a cloud account or an internet connection. USB and network diagnosis are available before creating a profile. Windows may require the cutter manufacturer's USB driver.

### Identify the connection

- **USB** — With the machine idle, open **Detect USB devices**, set a baseline with the cable unplugged, then connect one cutter to the PC through the square USB-B socket. Match the new device in Device Manager. If no COM port appears, check the manufacturer's driver or installed printer queue. A USB plug alone does not confirm serial or RAW support.
- **LAN** — The photographed panel shows 192.168.1.20, mask 255.255.255.0 and gateway 192.168.1.1. Verify the current address. **Refresh adapters** compares the IP with local interfaces without contacting the machine. A subnet match does not prove reachability. Leave the TCP port empty until the controller documentation confirms it. **Check TCP access** opens one connection to the specified endpoint without sending plot commands. A successful connection cannot verify the device identity or its command language.
- **UDisk** — The rectangular USB-A socket is for a flash drive. Confirm the controller's file format and filesystem requirements before using it. Do not use a USB-A to USB-A cable to connect the PC.

### Create and verify the profile

Choose **New X1200TF profile**. Ver5.044 and X/Y scale 10000 are reference readings from the photographed panel. They do not specify plotting units, usable width or protocol. Leave the panel unchanged. Enter the verified command language, units per mm, usable sheet width after margins and axis directions. The four-foot template accepts up to 1219.2 mm. If the controller requires a proprietary language, stop here.

USB serial starts inactive. For a confirmed virtual COM interface, enable 8N1 setup and enter verified baud and flow control, or use **Check USB serial access** after saving. Remove the blade before opening the port. The wizard's access test can toggle control lines. Identification and status queries are separate actions that require documented support.

Review the ten offline patterns. Confirm the settings to save and activate the profile. For LAN, reopen the X1200TF panel, check the endpoint and choose **Save for this profile**. This stores the address and port on this computer. In normal job setup choose **Output → Direct TCP / RAW** and recheck the destination before sending. For a first pen trial use a small drawing on paper. A successful host transfer does not confirm physical motion.

### Export a reviewed UDisk file

Use **Preview for UDisk** for artwork or open **Driver Manager → Setup review → Preview with pen** for a pen pattern. Review the preview, then choose **UDisk**. Select the drive or a local staging folder. Use a new base name of up to eight letters, digits, underscores or hyphens. Omega validates bounds and strokes, writes the reviewed commands, then reads the file back and checks the bytes. It refuses to replace existing files. Safely eject the drive.

The active profile determines the file type. HP-GL uses .PLT and experimental DMPL mode 2 uses .DMPL. Neither format has been verified on this firmware. File verification only confirms the bytes written. Test with a pen before mounting a blade and keep the cutter's physical stop accessible.

## USB detection and 4-foot ArtCut profiles in 10.3.0

1. Close ArtCut, finish pending jobs and leave the machine idle. Open **Cutting → USB and ArtCut setup → Detect USB devices**. With the cutter disconnected, choose **Set baseline now**, then plug in one machine. Windows device-change notifications refresh the list automatically, with a backup scan every ten seconds while the dialog is visible. Resetting the baseline clears the selected port. Scanning opens no serial port and sends no commands.
2. Match the new port in Windows Device Manager. Windows also lists present USB hardware here, including unrelated devices. A bridge ID identifies the adapter only. If a USB device appears without a COM port, check the manufacturer's driver and Devices and Printers. Use **Windows printer / RAW** only for a confirmed compatible queue. Proprietary USB protocols are unsupported.
3. For a confirmed 8N1 serial connection, select **New Bravo BX Series (4 ft)** or **New MyCut MC Series (4 ft)** in the same submenu. Copy the corresponding ArtCut Cut/Plot settings manually. Verify HP-GL or experimental DMPL mode 2, units per mm, baud, flow control, axis mapping and pacing against the controller. Stop if the required settings are unavailable. Four feet is 1219.2 mm nominal. Measure usable X from the origin, allowing for roller and clamp margins.
4. Review the ten generated patterns, confirm settings and save. This activates a separate named profile. In **Connection wizard → Detect USB**, explicitly select the verified COM port. Use a unique USB binding where available. With the tool removed, check port access and finish. Opening a port may toggle control lines. Repeat for the other cutter. Switch profiles in **Plotter Driver Manager** and check the destination before each job.
5. Use **Setup review → Preview with pen** before testing on scrap. Speed and pressure start at device settings. Blade offset, overcut and optional supported commands are editable in **Cutter profiles**. Neither family has been hardware-qualified.

**Changing machines.** Duplicating a profile clears the port, USB binding, station and tool-tap permission. Verify the connection again. A COM number can be reused by another device. A bound profile checks the unique adapter identity before and immediately after opening the port. Two bridges with identical descriptors and no serial number may be indistinguishable. Connect one cutter at a time in that case.

**Restoring settings.** The named four-foot templates require a usable width greater than zero and no more than 1219.2 mm, including restored profiles and queued jobs. If a backup fails validation, keep the original and recreate the affected profile from measured settings.

## Reliability fixes in 10.2.1

The default driver checks output bounds and rejects stationary cutting strokes. A blocked queue entry can be cancelled separately. Windows packaging requires virtual serial and network tests. Setup checks verify the installed executable against the portable build.

## Production readiness

Treat a new machine and driver combination as unverified until it passes checks on the intended computer. A successful host transfer only confirms that bytes were submitted. Inspect the cutter before reloading material.

- Check the OS, architecture, Qt build, USB driver, cutter firmware, command language, axes, step size and flow control. Keep the profile backup and a copy of the original artwork.
- Run the driver checks with a pen first. Verify the actual dimensions, orientation and return position. Repeat on a fresh sheet to check drift against your tolerance.
- Use scrap vinyl to verify blade depth, offset, corner closure, weeding and liner condition. Check a representative long job for roller tracking and feed clearance. Log the measured results in Driver Manager.
- If the queue blocks a stationary or invalid cut, cancel that entry and prepare it again from the artwork. Check tiny features and device resolution. Never assume that a failed transfer left the sheet untouched.

The virtual serial and network tests exercise transport faults without moving hardware. They cannot qualify the Windows 7 USB driver, physical stop, blade lift, pressure or stock tracking.

## Running on Windows

Install the matching Microsoft Visual C++ 2019 runtime (14.29) and ensure Windows 7 SP1 has Universal CRT and SHA-2 updates. Use x64 on 64-bit Windows or Win32 on 32-bit Windows.

- **Installer** — Download the matching Setup executable from GitHub Releases. Compare its SHA-256 checksum with SHA256SUMS.txt before running Setup. Builds are unsigned unless `WINDOWS_SIGN_CERT_BASE64` and `WINDOWS_SIGN_CERT_PASSWORD` (and optional `WINDOWS_SIGN_TIMESTAMP_URL`) are configured in GitHub Actions secrets for Authenticode SHA-256 signing. Setup adds a Start Menu entry for the current user and offers a desktop shortcut. Remove through Programs and Features. User records stay in the local app data folder.
- **Portable** — Extract the entire matching portable archive and run OmegaVinylStudio.exe. Keep the plugin folders beside it. Both editions use the same data for the current Windows account.
- **First session** — Press F1 for the offline [operator manual](MANUAL.md), Shift+F1 for the [shortcut reference](SHORTCUTS.md), or open **Help → Release notes** for the full version history. Type a word and press Enter to jump between matches. Under **Studio → Preferences**, set the default media size and copy spacing for new projects. Grid, spacing and snapping changes apply immediately. The splash option takes effect at the next launch.

## Plotter Driver Manager in 10.2

Open **Cutting → Plotter Driver Manager**, select a saved profile and choose **Setup review**. Opening the review enumerates serial ports and encodes ten patterns for the current sheet. It sends no data. **Encoded** confirms that Omega generated the commands. The separate **Inspection** column shows results entered by the operator for that exact profile and test output.

![Driver setup review with simulated serial data and example inspection records](docs/drivers102.png)

1. **Check the serial link.** Compare the port and USB identity. Hover over the connection for detected adapter details. Check warnings for profiles sharing a port or adapter with different baud, flow, language, resolution, axes or timing. Use **Refresh ports** after changing cables. For a moved adapter, make the profile active and use **Connection wizard** to verify and save the new port. A USB bridge identifies the adapter only.
2. **Verify mode and scale.** Check the command list against the manual. Select a test row to inspect cut bytes and the separate tool-up route. Fit a pen, confirm the origin, paper size and safe pressure on the device, then select **Preview with pen**. Pen trials keep axis mapping and travel calibration and omit software blade offset, overcut, speed and force commands. Sending requires a separate action.
3. **Test on scrap.** Check pen size and direction first. Fit the blade and use **Preview test cut** for one pass. After physical inspection, choose **Record inspection**. Review the failed tests before production. **Review report** compares settings for profiles sharing a connection. Choose **Save** to export the comparison, encoding results and operator notes as text.

**Local backup** includes ports, USB bindings and tap permissions. Keep it private. **Export portable library** omits those settings. **Restore** lets you merge selected copies or replace the entire draft. Review settings in the profile editor before saving. Backups cover cutter profiles. Inspection records stay on the original computer.

The library adds 12 model names across Graphtec FC8600, Roland CAMM-1 and Summa S2. These are setup labels. Check the actual interface, command language and resolution on your machine. Windows USB drivers must be installed separately.

## Smart vinyl cutting in 10.1

In **Cut preview → Compare routes**, choose **Smart lettering** for jobs with up to 2,000 paths. The app groups overlapping artwork bounds and tries different orders for the groups. Each group keeps its prepared inner-first sequence. Blade compensation, path direction, repeat passes and finishing cuts stay intact. Nearby artwork can share one group.

![Grouped lettering routes compared with the current preview](docs/routes101.png)

Compare tool-up travel, reverse feed and estimated time with the current preview. Smart lettering prefers the shortest grouped candidate tested within the reverse-feed limit. A blocked route cannot be applied. Choose **Apply selected route** to update the preview. Cancel leaves it unchanged. Automatic fine-detail routing uses the refined grouped order only when it adds neither travel nor reverse feed to the existing travel optimisation.

The **Plotter Control Centre** now flags matching output paths after compensation and rounding to cutter resolution. Exact source duplicates are filtered during preparation. Output matches are retained for review. Inspect the listed source paths before sending.

### Fit smaller pieces beside tall ones

Open **Production → Optimize / tile**. **Nest separate objects** and **Grouped copies** test two additional ways to fill unused space. The app keeps the row layout unless another arrangement shortens total feed without increasing panel count. Spacing, margins and rotation settings still apply. Use grouped copies for registered colours and lettering that must stay together.

![Three tags nested in 90 mm of roll length](docs/layout101.png)

The illustrated 110 mm roll holds three tags with 5 mm spacing and margins. The new layout uses 90 mm instead of 132 mm, saving 42 mm (31.8%). This comparison covers the full layout. Individual colour passes can use different lengths.

## Precision motion controls in 10.0

Open **Cutting → Plotter Control Panel** with **Ctrl+Alt+H** for serial HP-GL. Choose **Jog / feed**. Remove the tool, check the origin and verify travel clearance. The map and controls are available offline. Opening the port clears preview targets. Every movement requires separate confirmation.

![Offline preview of relative jogging with simulated reference positions](docs/motion100.png)

### Choose a coordinate reference

- **Sheet X/Y** uses the cutter origin, with +X right and +Y feed.
- **Work X/Y** uses the local point saved with **Set work zero** at the verified position. It leaves the device origin unchanged.
- **Move by** uses signed distances from the last verified position. For example, at X 80 and Y 60, entering X −5 and Y 10 stages sheet X 75 and Y 70. The arrow keys with Alt accumulate steps at the staged target. Roll +Y and Roll −Y replace that target with a feed or rewind from the verified point.

Changing the reference keeps the same destination. Review the move distance, remaining positive X and Y travel from the target, and the mapped absolute tool-up command. Remaining travel uses sheet and driver limits. Verify actual clamp and roller clearance separately. After each move, check physical position and idle state before acknowledging. The panel counts verified commands and sums their planned travel, including return legs, for the current connection. TX and RX measure serial bytes. Neither counter measures actual carriage travel.

### Set a machine preset

![Motion preset showing the device step and rounded feed length](docs/preset100.png)

**Motion preset** accepts a positive jog increment in device steps, up to 500 mm, and a feed distance up to 5,000 mm. At 40 units/mm, seven steps move 0.175 mm. Check the rounded distance before applying. Choose **Save for this machine** to replace the local preset. **Load saved values** recalls it for review when the machine identity, serial binding, axes, resolution and profile speed and force match. Apply clears the target. To transmit supported speed or force settings, separately select **Speed / force** and review the command. Presets cannot enable unsupported commands.

### Stop and recover

**Use the physical cutter stop for motion.** F12 in the serial transfer window stops further host output. Buffered commands may still run. In the motion panel, **Lock panel** or **F12** closes the link, clears staged positions and requires inspection before reconnection. Confirm the machine is stopped, buffers are clear, the tool is up and X0 Y0 has been restored. Reconnect manually. There is no automatic retry.

## Plotter maintenance and accuracy in 9.9

Open **Studio → Cutting Manager → Maintenance** with **Ctrl+Alt+J** and the Maintenance button. Choose a saved cutter. Give each physical machine a distinct, stable queue name. The dashboard highlights due cutters and lists them on hover. Reminders are advisory and never trigger a transfer.

![Maintenance plan and cutter history with sample entries](docs/maintenance99.png)

- **Save plan** tracks one blade ID per cutter. Match the ID exactly in **Record usage**. Set blade and strip limits in metres using your own inspection history or supplier guidance. Zero disables a reminder. The day interval starts when you first save the plan or last recorded service.
- **Record work** after replacing the tracked blade, replacing the strip or completing service. Each action resets its own interval. Switching blade IDs recalls the replacement history for that ID. An inspection note leaves all counters unchanged. The history shows the latest 100 entries for the cutter.
- **Inspect wear** on the machine. Strip distance sums logged blade travel for every blade on that cutter. The figures use planned or manually entered distances. Missing blade entries and transfers without recorded material usage contribute no distance. Existing logs count until you record a replacement. Late edits apply to the original transfer order.

### Check accuracy with a pen

![Pen accuracy check with illustrative measurements](docs/accuracy99.png)

1. Fit a pen, set suitable pressure on the plotter and load at least 95 × 35 mm of usable paper. Set the origin and verify travel clearance. Choose **Pen accuracy check → Queue pen test**. Review and confirm the queued job separately.
2. The pattern contains three 25 mm squares with 5 mm gaps. It uses the cutter resolution and axis mapping, omitting software scaling, blade offset, overcut and speed or force commands. The original profile stays unchanged.
3. Reopen the check for the same cutter. Enter horizontal and vertical measurements between line centres for each square, from left to right. Set your own tolerance. The initial 0.20 mm is an example.
4. **Save readings** records the measurements and verdict. A pass requires the largest absolute size error and the largest same-axis difference between squares to be within tolerance. After the first saved run, the largest shift from the previous six readings on this cutter must also meet the limit. Repeat the plot on fresh paper under the same conditions to compare runs. No calibration is applied automatically.

## Cutting production manager in 9.8

Open **Studio → Cutting Manager** with **Ctrl+Alt+J**. Compare **Est. motion** across cutters before assigning a waiting job. The board includes paused queues and excludes future releases. Select a waiting job for its tool-down distance and estimated motion time. These estimates use the saved paths, including all passes, at 100 mm/s cutting, 300 mm/s travel and 0.15 seconds per lift. Allow extra time for setup, acceleration and transfers. Check the physical cutter before starting each job.

![Machine queues with priority and estimated motion](docs/production98.png)

Choose **Copies → Duplicate** for 1–50 additional waiting jobs. Each copy keeps the saved cutter and release time and starts at normal priority. Use **Move to front** to prioritize a released job. Each send needs confirmation. Plan additional roll panels in the roll layout. For an interrupted transfer, inspect the stock and follow **Review re-cut**.

After inspecting the output, choose **Record usage**. Enter the actual stock width and feed once per sheet. To track a blade, give it a unique ID. For completed work, leave blade travel at **Use full planned cut** or enter the tool-down distance in millimetres. For scrap or partial work, enter the distance actually cut or leave the ID blank if unknown. Leave it blank for pen plots. Editing a record replaces the previous entry. **No vinyl used** clears both material and blade usage.

![Daily production report with waste percentage and blade totals](docs/report98.png)

**Daily report** groups blade metres by ID for the transfer date and selected cutter filter. The CSV identifies planned and operator-entered distances. These are estimates or manual records, without machine telemetry. Scrap percentage counts the whole recorded area of scrap and partial sheets divided by all recorded area. A dash means there is no area to compare.

## Optical registration and pen-proof correction in 9.7

Open **Cutting → Print & Cut Registration Studio** with **Ctrl+Alt+R**. Choose **Four corners + check cross E** before printing. Add **F, G, H** for a check on each edge. Export the PDF at actual size and load the matching page. Set the cutter origin at bottom left, with positive X right and positive Y up.

![Sight calibration and registration accuracy with simulated readings](docs/sight97.png)

### Review the loaded sheet

1. Open **Review marks and optical offset**. For tool-centred readings, enter the coordinates directly. You can also review readings from **Machine registration**. Dragging rings on the sheet gives rough positions. Enter measured coordinates before approving the sheet.
2. For a manual, uncompensated sight, remove the blade and disable onboard correction. Select **Convert raw optical sight readings**. This starts a blank table. Centre the sight at every mark and enter its XY reading in millimetres. Independently centre a tool pointer at A and D and enter the two tool readings without changing the origin. Switching input modes discards edits in the review window.
3. Omega computes tool minus sight at both corners. If the two offsets agree within the check tolerance, it adds their average to each raw reading. **Use tool coordinates** stores the converted values for this page. Do not apply another offset. Automatic optical scanning and proprietary sensor protocols are unsupported.
4. Corners A–D determine the perspective correction. The other marks check it independently. ΔX and ΔY show measured minus predicted tool coordinates. RMS is the root mean square of the edge distances. Every edge must pass the tolerance, even when the average is small. Remeasure any failed marks. These checks cannot detect every interior print distortion.

### Correct a uniform pen-proof shift

Verify the loaded sheet, fit a pen and preview a proof. If every contour misses by the same amount, enter **actual minus intended** in **Measured drift**. For example, for a line 0.325 mm right and 0.175 mm below its target, enter X +0.325 and Y −0.175. Omega shifts the contour left and up after perspective correction. The print PDF and registration marks stay fixed.

Drift is limited to ±5 mm per axis. A correction outside the sheet blocks both previews. Verify again and repeat the pen proof before cutting. Use the total error from the unadjusted proof. If the error varies across the sheet, recheck the print and measurements. Editing alignment, switching pages or changing the layout clears the drift adjustment. Remeasure after reloading the sheet.

## Cutter driver compatibility in 9.6

Open **Cutting → Plotter Driver Library** with **Ctrl+Alt+K**. The catalogue adds Liyu, Skycut, Graphtec, Roland and USCutter model labels. They help identify a machine. Check the actual board, command language and connection in the manual before choosing settings. A listed model has no implied hardware certification.

![Draft driver test with simulated COM ports, device axes and serial pacing](docs/drivers96.png)

1. Select a model or choose **Custom machine**. For an unlisted Chinese serial controller, choose **Generic → Chinese cutter (serial)**. Match the command language, units/mm, usable width, baud and flow control to the controller. Use HP-GL only when available and selected. GP-GL and proprietary USB interfaces are unsupported.
2. Choose **Test draft settings** before saving. Check the device coordinates for the 10 × 5 mm reference point. Axis reversals apply to sheet coordinates before swapping. Confirm the direction with a pen before installing a blade.
3. Review the ten patterns, including the star and 3 mm figure eight. Switch between cutting and tool-up commands. The screenshot uses simulated ports and example settings. The fixed-block estimate shows write count, largest write, theoretical 8N1 wire time and configured pauses. Pauses can overlap wire transmission. Flow control, adaptive buffering and physical motion are excluded.
4. If the controller has a small serial buffer, try **Small buffer** for 32-byte blocks and a 20 ms command delay. Verify the machine manual. This setting does not negotiate buffer size.
5. **Test connection** opens a separate wizard with the draft serial settings fixed. Port access can toggle control lines. Remove the tool and keep the machine idle. Only request identification or status if the HP-GL manual confirms OI or OS. USB family hints identify the bridge. Duplicate USB identities cannot confirm a binding.
6. Choose **Use in draft** after the offline tests pass. Review and confirm settings again in the library. Saving activates the new profile and clears the material override. Choose **Connection wizard** to save a local port and optional unique USB binding. The draft test saves neither.

**Portable backup** — Open **Cutting → Plotter Driver Manager → Export portable library**. This JSON retains the active index, model names, calibration, axes and transmission settings. It removes COM ports, USB bindings, station assignments and tool-tap permission from every profile. Use **Cutter profiles → Driver and transmission → Restore profiles** to review selected copies. Keep a separate local backup if you need workstation bindings.

## Plotter checkpoints and precision jogging in 9.5

Open **Cutting → Plotter Control Panel** with **Ctrl+Alt+H** for a serial HP-GL cutter. Remove the tool, check roller grip and unwind enough material. Match the resolution, axis directions and sheet limits to the machine. Verify that machine zero is at the lower left before connecting.

![Simulated cutter halfway through a boundary inspection](docs/checkpoints95.png)

### Check clearance one move at a time

1. Prepare artwork with a valid two-dimensional boundary. Select **Boundary checkpoints**. The orange dashed line shows the staged move. Check the coordinates and clear the entire path, including the approach and return.
2. Start at the operator reference. The sequence visits the lower left, lower right, upper right, upper left and lower left, then returns to the starting point. Consecutive duplicate positions are skipped.
3. Confirm clearance and choose **Send one checkpoint**. Wait for motion to stop. Check the tool is up and verify the physical position, roller clearance and vinyl alignment. Acknowledge the stop to stage the next leg. Every leg requires its own confirmation. No cutting commands are part of this check.
4. Inspect the vinyl for drift at the end. Switching modes between stops abandons the remaining route. Re-entering starts a new check from the current confirmed reference. Use the machine stop for motion already buffered.

**Optional OA checks** require documented support for absolute device-step replies. Enable verification only on a compatible cutter. Choose **Check position** before the first move and after each stop. A countdown shows when the 30-second match expires. The panel shows the latest and slowest successful reply times and the number of matches on this connection. The log reports actual minus expected coordinates in device-axis steps. Mismatch, tool-down, invalid reply or timeout disconnects the session for inspection. A matching reply cannot establish physical clearance or detect vinyl slip.

### Fine movement and feed

In **Jog / feed**, press **Alt+0** for one device step, then **Alt+arrow** to stage movement. At 40 units/mm one step is 0.025 mm. The X and Y arrow controls follow the selected step. Roll distances accept three decimals and round to device steps. **Roll +Y** and **Roll −Y** work from the confirmed reference. A direction is disabled if the move would leave the configured sheet. Review the staged displacement before sending.

## Precision blade trials in 9.4

![One-pass blade trial with a 3 mm figure eight](docs/blade94.png)

Open **Cutting → Blade offset calibration**. The wizard starts with the current offset, speed, pressure, corner step and fine detail setting. Each trial uses one pass and starts with zero overcut when you open the wizard.

1. Set blade exposure on scrap and check the cutter's compensation settings. If the controller already compensates for blade offset, keep software offset at zero. Use a fresh origin for each test.
2. Try **Square + triangle** first. The device path shows encoded carriage motion enlarged to fit. Orange dots show entries. With blade compensation, compare the dashed design against the teal carriage path. **Preview test cut** opens the usual output review. Inspect the physical cut and liner before rating it.
3. Rounded corners and hooks suggest opposite 0.05 mm offset changes. An open seam suggests checking blade rotation and feed slip before trying 0.05 mm more overcut. A seam cut too far suggests 0.05 mm less. **Set suggested overcut** changes the trial only. Stop on lifting or a scored liner. A changed trial clears its rating.
4. Try **Stepped corners** or the star with a 10°, 5° or 3° corner step. A smaller step adds samples to blade turns at positive offset. Compare actual cuts because device rounding can hide a difference.
5. For small text, compare **Lettering AE** and **Figure 8** with Fine detail on and off. The 3 mm figure eight cuts two six-sided openings before its outline. On closed three- to six-sided loops up to 3 mm across with no eligible 1 mm edge, Fine detail can move the entry onto a shorter edge at an exact grid point at least 0.25 mm from either end. The preview counts shortened overcuts.
6. After a clean result, **Save offset** changes only the active material or cutter offset. **Save new material and apply** uses a unique name and stores the full one-pass trial, including overcut and corner step. Neither action moves the cutter.

For side-by-side tests, **Machine Calibration Studio** also offers the figure eight in its nine-cell grid.

## Roll production and panel recovery in 9.3

![Select panels to fit available vinyl](docs/roll93.png)

1. Open **Cutting → Roll production**. For a long sign, select **Tile oversized art**, set **Max panel feed** and **Tile overlap**, then calculate the layout. Check the row and column labels at seams. For repeated decals, use **Group copies**.
2. Measure available vinyl after reserving loading and roller clearance. Enter **Usable roll** in millimetres. **Unmeasured** leaves the length unrestricted. This entry applies to one planned run. Omega has no physical roll sensor.
3. Highlight a row to preview it. **Only current** checks a single panel. **Fit roll** checks consecutive panels starting at the highlighted row, stopping at the first one that would exceed the limit. Tick individual boxes for a custom set. Recalculating the layout checks all panels again.
4. Check **End mm**, feed, cost and the estimated area outside rectangular footprints. These figures cover the checked panels. Internal cutouts and extra loading waste are excluded. Queue and export require a nonempty selection within the entered limit. Export retains original panel numbers and recalculates the feed in roll.csv. Preview remains a separate single-panel action.
5. Queue the selection once. For example, if panels 1 and 2 fit the first roll, select panel 3 before fitting the next roll. Each submission creates an independent run. Check media, origin and tracking before starting each panel.

![Cutting Manager showing a saved run and a replacement panel](docs/run93.png)

**Recover a roll** by selecting its roll number in Cutting Manager. The run retains the queued plots across restarts. The header covers every cutter and date in the run. Choose **All runs** to restore the global cutter board and queue hold controls. The daily report covers all runs. Use **Record usage** after inspecting each attempt. **Sent** alone does not count as completion.

For a partial cut, stop the machine, lift the blade, clear pending commands and record the wasted feed. Select the interrupted job, review the re-cut checks and queue a full replacement panel on fresh vinyl. No partial path resumes automatically. A completed replacement counts once toward the original panel. Every recorded attempt consumes its own feed, including scrap.

**Projected left** subtracts recorded feed and queued panel lengths from the starting measurement. Unverified started transfers hide that estimate. A shortage after scrap or extra copies requires checking stock before sending. This estimate assumes one roll per run and does not enforce a hardware interlock.

## Adaptive serial transfers in 9.2

![Adaptive serial controls](docs/settings92.png)

For a serial HP-GL cutter, check the manual for **ESC . B** support during cutting and verify a free-byte reply in the terminal. Select **Adaptive buffer (HP-GL)** in the start dialog. Use **Slow serial** if the cutter cannot report free space.

- Start with the default single block per reply, 8-byte reserve and 1,800 ms reply limit. Increase the reserve up to 256 bytes if the controller needs headroom. Leave enough space for the longest command. The reply limit ranges from 500 ms to the shorter of 10 seconds and the profile stall timeout.
- For large jobs on a tested controller with zero command delay, enable **Batch up to 4 blocks**. Each block consumes part of one reported allowance. Omega queries again after four blocks, 250 ms, a pause or when the next whole command no longer fits. Settings apply to this run only.
- If a fresh reply leaves too little room, Omega waits 80, 160, 320 and then 640 ms between checks until progress resumes or the profile stall timeout expires.

![Live transfer and cutter buffer readings](docs/transfer92.png)

Check the last and lowest free space, reply time, queries and waits alongside transfer speed. A completed transfer only confirms local transmission. Check the cutter before unloading material. Use its physical stop if motion must stop immediately.

A missing reply, insufficient space or a stalled write can indicate different problems. Check the return cable and baud rate for missing replies, media and online status for low space, and flow control for stalled writes. Review the saved report before queuing a full re-cut. Stop the cutter, lift the tool, clear pending commands, inspect the vinyl and set a fresh origin. Omega never automatically replays a partial transfer.

## Cutter connections in 9.1

![Connection review with simulated USB adapters](docs/connections91.png)

Open **Cutting → Cutter connections** or **Plotter Control Centre → Setup → All cutter connections**. The table refreshes every two seconds without opening ports. Select a saved profile to compare its COM port with the current inventory. The port details selector displays detected adapters, including ports without a saved profile.

- **Port changed** means exactly one bridge matches the saved vendor ID, product ID and serial number. Confirm which cutter is plugged into that bridge before choosing **Review connection**.
- **Missing**, **Wrong adapter** and **Ambiguous** indicate that a unique match is unavailable. Check power, cable, assigned COM port and USB serial driver in Windows Device Manager. Disconnect an extra idle adapter if it reports the same identity.
- **Unbound** is a port-name match only. A USB bridge identifies the adapter and cannot verify the cutter model. An adapter with no unique serial number requires manual identification.

### Test a connection

![Connection wizard with example settings](docs/wizard91.png)

1. Select the correct port. Match the baud rate and flow control to the cutter panel and verify 8N1. **Same model** appears when another saved profile has the same maker, model and protocol. It copies baud, flow control and timeout only. These are existing shop settings, not manufacturer recommendations.
2. Put the cutter in a safe state. **Check port access** opens and closes the port without sending data. Opening a port can toggle hardware control lines. A successful access test cannot establish agreement with the cutter.
3. On an idle HP-GL machine with the tool removed, use **Query identification** (OI) or **Query status** (OS) only if the controller manual documents that command. Both are optional and require confirmation. Interpret the raw status byte using the manual. DMPL profiles omit these queries.
4. **Finish** saves the reviewed profile after a fresh port check. It leaves the active profile selection and queued jobs unchanged. If the port disappears or the observed USB identity changes, refresh and repeat the access check. Verify scale and direction with a pen before installing a blade.

This workflow supports serial and USB-to-serial devices exposed as COM ports. Native USB printer queues and network destinations use their existing separate output paths.

## Plotter Control Centre in 9.0

![Plotter Control Centre](docs/centre90.png)

Open **Cutting → Plotter Control Centre** (Ctrl+Alt+C). The **Machine** tab stages targets on the roll map and previews test cuts. **Setup** holds the connection, cutter and material controls. **Status & queue** summarises the active cutter’s waiting, scheduled and inspection counts. While this tab is active it reads the local queue every two seconds without opening a serial port. Port listing and profile settings alone cannot establish command support. Verify the cutter manual, command language, step size, axes and physical limits.

**Manage jobs** opens the active cutter’s queue. **Inspect transfers** filters it to jobs needing attention. Check the cutter, stock and origin before deciding whether to re-cut. Recovery creates a separate job from the beginning. Transfer progress reports bytes sent by the computer. F12 stops further sending during a transfer. Use the physical stop for motion already buffered by the cutter.

### Optional position checks

![Simulated HP-GL position check](docs/verified90.png)

1. Remove the tool. With an idle serial HP-GL cutter, verify bottom-left zero and clear the travel area. Use **Jog and verify** or **Feed and return**, then open the saved port. Opening a port may toggle control lines.
2. Only enable **Verify position with OA** if your controller supports OA returning absolute X, Y and tool state in device steps. Choose **Check position**. The reference must match exactly and the tool must report up. The panel uses the profile’s axis mapping and resolution. Each match expires after 30 seconds. Recheck after any external movement, even within that interval.
3. Stage a target, feed or rewind. Inspect the command and confirm at the cutter. After the motion stops, request a fresh position check, then verify the physical result and idle state. A matching return position cannot prove the roll tracked straight. Inspect the vinyl edge too.
4. A mismatch, tool-down reading, invalid response or timeout disconnects the panel. Stop the cutter, clear its buffer and re-establish zero before reconnecting. The panel never retries a move automatically.

OA is off on each connection. Use operator verification on machines without OA. **Monitor serial status** opens the separate terminal for supported queries. Close it before using motion controls. Experimental DMPL mode keeps HP-GL motion and queries disabled.

## Compare cutting routes in 8.9

![Route comparison on a simulated two-pass roll](docs/routes89.png)

In **Cut preview**, choose the pass count, section length and optional reverse-feed limit. Set the cut and travel rates, lift cycle and turn delay to match your cutter. Select **Compare routes** for a job of up to 2,000 paths.

- **Current preview** includes any manual ordering. **Source order** returns to the prepared sequence with inner cuts first. Both use the current artwork, including any shared-edge trimming.
- **Reduce travel** and **Reduce reverse feed** compare short tool-up moves with forward roll progression.
- **Keep details together** finishes each set of overlapping artwork bounds before starting the next. This keeps letter openings with their surrounding outlines. **Grouped roll feed** compares three group orders and selects the least reverse feed, breaking ties by travel. Overlapping bounds can group unrelated artwork.
- **Sections** groups whole paths by feed distance. The cutter continues through section boundaries. Finishing paths stay last.

**Fastest estimate** and **Least reverse feed** select the best eligible row in this comparison. Check the changes against the current preview and choose **Apply selected route**. Cancel leaves the previous order intact. Timing uses the preview rates and includes repeat moves, lifts and turns. Actual acceleration, controller delays and material slip can change the result. Reverse feed includes blade-down motion. If all rows exceed the limit, review your layout and pass count before sending.

The main preview compares travel and time against the prepared sequence before automatic optimisation. Exact duplicate artwork is filtered during preparation. A separate warning identifies retained paths that coincide after compensation or device rounding. The numbers refer to prepared path order, before any route changes. Inspect the originals and check cutter resolution before proceeding. Intentional passes are excluded from the duplicate check.

## Advanced vinyl cutting in 8.8

![Offset and pass comparison on a simulated job](docs/vinyl88.png)

**Cutting → Blade offset calibration** opens a [guided one-pass trial](docs/blade88.png). Check blade exposure first. If the cutter compensates internally, leave software offset at zero. Choose the square, star or small AE lettering. Cut on scrap, weed the centre and inspect the liner. Rounded corners suggest testing 0.05 mm more offset, hooks suggest 0.05 mm less. **Set suggested offset** changes the trial only. After a clean test, **Save offset** updates only the active material or cutter offset.

**Cutting → Machine Calibration Studio** (Ctrl+Alt+F) now includes **Blade offset × passes**. Load at least 85 × 85 mm of usable scrap and keep a fixed bottom-left origin. Each preview covers one cell. Columns increase offset and rows increase passes from the bottom up. Start with one pass. The bottom row can be set from one to six passes, giving a maximum of eight at the top. Speed, pressure and overcut stay fixed. Device-controlled pressure works without an FS command. Check the liner after each test. Stop on scoring or lifting and replace used scrap before repeating a position.

**Corner step** limits the angle between samples as the blade pivots. Automatic keeps the previous behaviour. With nonzero offset, 10°, 5° or 3° can add points without changing the offset radius. The selected cap also completes the pivot at closed seams. Step size is evaluated before device rounding. A smaller angle may increase transfer time without improving a low-resolution cut. **Fine detail** also moves starts away from fragile corners and limits repeat cutting on small loops. Try the star opening and 3 mm lettering before production.

Rate the chosen offset and pass combination **Clean cut** to enable saving. **Save new material and apply** preserves the pass count, corner step, fine detail, offset, overcut, speed and pressure. Machine presets store the corner step but applying one resets passes to one. Review the generated path and machine settings before sending.

## Machine-assisted registration in 8.7

![Guided capture with a simulated cutter](docs/registration87.png)

Open **Cutting → Print & Cut Registration Studio** (Ctrl+Alt+R). Select the sheet and mark layout. Use **Pen test marks** on blank scrap with a pen to check nominal mark positions and the A identification dot. Check the measured spacing against the print at 100%. If travel needs correction, calibrate the cutter before capturing marks.

1. Confirm your serial HP-GL cutter accepts absolute PU/PA moves and returns actual position and tool state for OA in device units. Select the correct port, axes, resolution and travel limits. Use manual entry for DMPL, unsupported devices or an offset sight.
2. Load the matching print. Remove the blade, fit a centred pointer, set bottom-left zero and clear the travel area. Open **Machine registration**. Confirm the setup, connect and choose **Read position**. Connection alone requests no movement.
3. Select a mark and confirm **Move to mark**. Wait for motion to stop. Jog X or Y by 0.1, 1 or 10 mm to centre the pointer. Actual travel rounds to the nearest device step. Use **Read position** again after moving with the cutter panel.
4. **Capture centre** checks a fresh tool-up reading against the last position. The next unmeasured row is selected without moving. You can select any row to remeasure it. **Use readings** replaces this page’s readings after all centres are recorded. Review the registration result and verify the sheet before previewing output.

Disconnecting or a failed position check clears the session. Closing the window cannot stop buffered motion. Use the cutter’s physical stop if needed. Inspect the machine and re-establish zero before trying again. This workflow requires visual centring and does not scan marks automatically.

## Precision Contour Cutting in 8.6

![Eight-mark verification](docs/registration86.png)

Open **Cutting → Print & Cut Registration Studio** (Ctrl+Alt+R). Choose **Four corners + check cross E**, then **Add bottom and side checks F, G, H** before exporting. Print at 100%. Existing three- and five-mark layouts remain available.

Select the printed page, set zero at the bottom left and enter each cross centre in millimetres with X right and Y up. A–D determine the four-corner correction. E (top), F (bottom), G (left) and H (right) independently check the predicted edge positions. The largest distance must be within the selected tolerance. An error blocks both previews. Check mark order, print scaling and sheet loading before remeasuring. The checks cannot detect every distortion inside the sheet.

Choose **Preview pen proof** to review the corrected contours on a test print. Remove the blade and fit a pen before sending. The pen profile keeps machine travel calibration and omits blade compensation, overcut, speed and pressure overrides. Verify again before the blade preview. Remeasure after reloading or switching stock. Only contours go to the plotter. The PDF retains the original layout.

## Advanced Plotter Driver System in 8.5

![Guided machine setup](docs/setup85.png)

Open **Cutting → Guided cutter setup** (Ctrl+Alt+U). **Start from** copies a saved machine’s model, protocol, resolution, usable width, axis mapping, baud, flow, write block, delay and timeout. Enter a unique name. The new profile starts without a port, adapter binding, queue station, tool tap, speed or pressure override, blade compensation or travel calibration. Changing the model clears the copied settings. The small-buffer option overrides the block and delay with 32 bytes and 20 ms.

The library adds 24 model labels across Graphtec, Mimaki, Roland and Summa. Search ignores spaces, underscores and hyphens. Model listings are identification aids. Confirm the actual controller’s language and settings before saving. GP-GL remains unsupported.

![Offline protocol checks](docs/checks85.png)

Review both **Cut commands** and **Tool-up route and return to zero** for all eight patterns, including 3 mm lettering. Checks use the selected resolution and axes without opening a port. The connection wizard follows a uniquely bound USB adapter to its new COM number and checks its identity again before saving. Confirm the physical cutter separately and test scale and direction with a pen before using a blade.

## Professional Cutter Dashboard in 8.4

![Cutter dashboard](docs/dashboard84.png)

Open **Studio → Cutting Manager** (Ctrl+Alt+J). Press F11 for full screen. Select a cutter row to focus its jobs or choose All cutters. The header totals operator-recorded consumption by local transfer date for the selected cutters. Used area includes scrap and partial cuts. The job counts below cover all dates.

- **Ready**, **Paused** and **Scheduled** separate waiting jobs. A scheduled job on a paused queue moves to Paused when due. Resume allows manual dispatch. It never sends automatically.
- **Inspect** finds unresolved interrupted transfers. Check the cutter, clear buffered output and inspect the stock before requesting a full re-cut. **Verify usage** finds sent jobs awaiting physical inspection and a recorded outcome. Use **Record usage** to enter actual stock consumption. Planned reach and full-width area are estimates from the selected path. Do not record the full sheet for each pass or section.
- During serial transfers, compare recent throughput over about two active seconds with the mean for the entire transfer. Resuming starts a fresh sample. ETA uses the mean. Pause and F12 stop new host output only. Use the machine stop for buffered movement and verify physical completion at the cutter.

## Plotter Production Control in 8.3

![Roll tracking and recovery](docs/tracking83.png)

In an HP-GL vinyl preview open **Roll check**. Set **Feed limit** to the maximum verified travel from zero including clearance. Off disables this extra limit. **Save limits** stores it with clearance, roller reserve and tolerance for this cutter and connection. These limits apply only inside Roll check.

**Tracking** — With the tool removed, measure how far the vinyl moves sideways at full feed. Positive means toward sheet X+, negative toward X−. Repeat the test to establish consistency. Square the roll and resolve slip first. Only for repeatable movement within tolerance, enable **Follow repeatable X drift**. Each X coordinate follows the measured lateral movement in proportion to Y, rounded to the nearest device step. The additional cap is 5 mm/m. Review each run’s shift at its highest Y and check the adjusted paths in Cutting Manager before sending. Artwork and the regular preview stay unchanged. Avoid sending both versions. Verify on scrap.

**Interrupted sections** — Stop motion, clear buffered commands using the cutter manual and inspect the vinyl and queue. If the original waiting jobs are intact, use those. To rebuild a missing tail, restore the identical design, sections, origin, settings and measurements. Select the first untouched run with **Start at run**. Earlier rows are omitted. Confirm those runs physically finished, no duplicate jobs remain pending and later paths are untouched. Feed testing is disabled when skipping runs. Do not continue from a partial contour or uncertain position. Restart on fresh stock if registration is uncertain. Queueing creates waiting jobs only.

## Precision Cutting Control in 8.2

![Pressure and pass trials](docs/precision82.png)

Open **Cutting → Machine Calibration Studio** (Ctrl+Alt+F) and choose **Passes × pressure** on an HP-GL cutter with FS enabled. The active pressure is the upper limit. Speed, offset and overcut stay fixed. The left column starts at one pass by default. Each column adds one pass, up to eight. Pressure increases upward. Begin at the lower left on fresh 85 × 85 mm scrap. Stop if the blade scores the backing.

Try **Lettering AE / 3 mm** with Fine detail. For triangles and quadrilaterals up to 3 mm across without a usable 1 mm edge, Fine detail can start on a shorter edge at an exact working-grid point at least 0.25 mm from both ends. Preview one cell at a time. Inspect a path to magnify the entry point and compare the compensated path with the design. The preview locks the trial pass count. Each contour repeats before the tool moves to the next one. Check the actual cut for drift, lifted corners and liner damage.

Multiple passes require a **Clean cut** rating before saving. **Save new material and apply** carries the pass count and fine detail into production. Machine presets record the trial count for reference and still restore single-pass cutter defaults. **Preview and cut**, **Check sheet** and manual framing now use the active material's Fine detail setting.

## Advanced Plotter Control in 8.1

![Simulated serial status changes](docs/control81.png)

Open **Cut → Serial link** or press **Ctrl+Alt+T**. While disconnected, the terminal checks the serial port list every two seconds. It logs changes and selects a uniquely matched USB adapter even if its COM number changed. Missing or duplicate bindings block opening. Verify the attached cutter separately. Discovery never opens a port, sends commands or saves changes.

Open the port only when idle. For supported HP-GL devices choose **Status**, verify OS; support in the device manual, remove the tool and confirm before querying. The first reading is the baseline. Subsequent readings show bits 7 through 0, changes since the previous reading (+ set, - cleared), reply count and last and peak response times. Bit meanings depend on the model. A reply alone cannot establish readiness. Disconnecting clears the readings. DMPL queries remain disabled.

Disconnect before opening **Diagnostics** or **Calibration**. Both use the saved cutter profile and discard unsaved terminal edits. To keep new connection settings, save them first and reopen the terminal.

## Professional Production Edition in 8.0

![Machine dock and production controls](docs/studio80.png)

Press **Ctrl+Alt+3** for Cut. Choose the cutter first. Changing cutters saves the active profile and returns to one pass with cutter defaults. Use **Presets** to save a material and then select it in the toolbar. Selections do not contact the device. DMPL ignores material speed and pressure and disables manual positioning.

In **Machine**, use **Check sheet** for all visible colours together at the current copy, mirror, weed and pass settings. It calculates feed from the lower-left origin, remaining sheet length, tool-down travel and lifts from the encoded job. Motion time assumes 100 mm/s cutting, 300 mm/s travel and 0.15 seconds per lift. Review open contours, shared edges and removed duplicates before previewing. This estimate does not measure loaded stock or include separate colour runs. Recheck after edits. **Jog / frame** opens manual controls. For long jobs use **Roll planner** or **Production workspace**.

Use **Toolbars** to show Production controls or Machine in a saved layout, or **Reset layout** to restore the current workspace defaults.

## Cut & Plot Production Dashboard in 7.9

Open **Cutting → Plotter Control Centre** with **Ctrl+Alt+C**. Press **F11** for full screen. Choose the output colour and tool, then check the roll map. **Cutter and material** contains profile, pressure, speed, connection and calibration controls.

- The direction pad changes an absolute sheet target in millimetres. **Origin** stages X0 Y0. With **Place artwork at target** enabled, each step also repositions the job. To move a supported HP-GL cutter, open **Position tool**, verify machine zero and stage the console target in the jog panel. Check the displayed move and confirm separately. **Roll tracking** opens the tool-up feed and return test.
- The serial badge refreshes every two seconds. A listed port does not establish machine readiness. **Live status** opens the idle HP-GL monitor. Verify query support in the manual, remove the tool and explicitly start a query. Close the monitor before jogging or sending.
- Roll length is the furthest encoded Y position measured from zero. Area uses that length and the full sheet width. Allow additional stock for loading, roller grip and any finishing advance. Tool-down distance and motion estimates include the planned passes. **Estimate speed** only changes the estimate, with 300 mm/s travel and 150 ms per lift. Review again after changing path order or passes in simulation.
- During output, the transfer ETA uses measured host throughput. It shows remaining time and the estimated local finish time for sending. Verify physical completion at the machine. **F12** requests cancellation of further sending. Use the physical stop for buffered motion.

## Guided cutter setup in 7.8

Open **Cutting → Guided cutter setup** with **Ctrl+Alt+U**. Choose the manufacturer and model or enter the name on the machine. Use **Generic → Chinese cutter (serial)** for an unlisted board. Read the language, resolution, baud and flow control from the panel or manual. Measure usable X travel from the origin. Use the small-buffer option only when appropriate. It sets 32-byte writes and a 20 ms command delay.

- **Offline checks** encode eight patterns for the selected HP-GL or experimental DMPL mode 2 profile. Select a row to inspect the wire commands or a failure. All eight must encode before saving through this wizard. Existing profiles can be checked under **Plotter Driver Manager → Check all patterns**. Passing verifies software encoding only. Confirm direction and scale with a pen on scrap.
- **Connection wizard** shows likely WCH, FTDI, Silicon Labs or Prolific bridge families for recognized USB IDs. Confirm in Device Manager. A bridge ID cannot identify a plotter. Duplicate USB serial identities block binding and bound serial access. Disconnect other idle adapters and refresh. No Windows drivers are installed.
- **Cutter profiles → Driver and transmission → Restore profiles** lets you add selected copies from a JSON backup. Copies keep calibration, motion and communication settings. They get unique names and omit ports, adapter identities, queue station and tool tap permission. Your active profile stays selected. Replace the entire draft only when restoring all local connections and permissions from a trusted backup. Review the draft before saving.

## Long roll checks in 7.7

Choose **Roll check** in an HP-GL vinyl cut preview. For separate runs first choose a section length and click **Sections**. Otherwise the check uses the continuous job. The table shows actual tool travel from the lower-left origin in the encoded device grid, including blade compensation, finishing paths and passes.

1. Set loaded length in the design before preview. **Beyond cut** adds clearance past the furthest Y position, rounded up to a device step. **Roller reserve** leaves unused stock at the end. Confirm both against your machine. The defaults of 10 and 20 mm are examples.
2. Remove the tool. Check roller placement, release enough slack, mark the edge and confirm zero. **Test feed and rewind** requests a separately confirmed serial move to the calculated Y and back to zero. No blade-down, speed or pressure commands are sent. Use the physical stop for buffered motion.
3. After motion stops, enter the signed change in edge gap and return error. Verify both readings against this roll. The tolerance applies to each absolute error in mm. **Record readings** saves passing or failed results in Machine Calibration Studio. Check roller alignment for lateral drift and feed grip for slip. Recheck after loading or adjusting stock.
4. **Queue** adds waiting jobs only. Run numbered sections manually in order without changing the origin, advancing stock or enabling automatic feed between jobs. Use separate runs only on cutters that preserve the coordinate origin across initialization and reconnects. Long paths can cross section boundaries. Finish runs last. Check physical completion after each run. Avoid also sending the full preview.

The check is optional. Measurements are operator supplied. Its margin and tolerance checks apply to this dialog, and do not interlock other output routes or verify physical motion.

## Blade calibration and small lettering in 7.6

Open **Cutting → Machine Calibration Studio** with **Ctrl+Alt+F**. Use at least 85 × 85 mm of scrap. Verify blade exposure and disable duplicate hardware compensation. Keep the lower-left origin fixed. Each preview covers one cell. Confirm each send separately.

1. Choose **Lettering AE** at 8 mm or 5 mm. Check the opening inside A, the tips and the inside corners of E. Sizes are nominal before travel correction. Use **Blade offset × overcut** first. Test **Speed × pressure** only when your HP-GL cutter supports VS and FS.
2. Compare **Fine detail** with standard cutting on fresh scrap. Fine detail chooses a start with the greatest available corner clearance among eligible straight edges. The readout counts shifted starts, refined pivots and contours where the requested overcut was reduced. Orange marks the first tool-down point.
3. Inspect each physical sample and select a result. Green means clean and orange marks a defect. Follow the advice for that result. Change one variable at a time. Results and notes follow the cell, pattern, settings and detail mode for this session. **Record result** saves the observation in history.
4. A marked defect blocks both preset buttons. An unrated trial can still be saved and is labelled unrated in history. **Save new material and apply** carries Fine detail into Cut & Plot, Cutting Console and Production workspace. Machine presets show the inspection and detail mode for reference and apply only the six cutter settings.

## Advanced plotter controls in 7.5

**Roll tracking** — Press **Ctrl+Alt+H**, select **Roll tracking** and set **Roll from reference**. Start at the confirmed lower-left origin or a verified jog position. Remove the tool, mark the vinyl at a roller and check the full travel. Start with a short distance. Review the map, remaining Y travel and round trip before confirming. The HP-GL command feeds once along sheet +Y at fixed sheet X and returns with the tool up. Compare the mark and edge against their starting positions. Stop and reload if the vinyl slips. Confirm the return only when the machine is idle.

**Position monitor** — Press **Ctrl+Alt+T** and select **Position (OA)** only on an idle bidirectional HP-GL cutter whose manual supports `OA;`. Remove the tool and verify the profile resolution, axes and origin. Query once or monitor periodically. The terminal expects signed integer X,Y in plotter units and pen state 0 (up) or 1 (down), separated by commas and terminated with CR or LF. It shows the last sample time, sheet coordinates in mm and raw reply. A down indication, negative sheet coordinate or exceeded profile X limit stops polling. No Y maximum is checked in the terminal. These readings never change the jog reference or confirm job completion.

**Interrupted moves** — F12 during transfer requests host cancellation. Use the physical stop for motion already buffered. After a failed move or disconnect before verification, the current panel requires confirmation of a stopped machine, cleared buffers, lifted tool and reset origin before reconnecting. No motion is retried. Always verify zero when opening a new session.

![Simulated position readings](docs/position75.png)

## Print & Cut Registration Studio in 7.4

Open **Cutting → Print & Cut Registration Studio** with **Ctrl+Alt+R**. Choose the cross arm length (2–4 mm) and line width (0.20–0.80 mm) before exporting. Print at 100%. Use **Optical sight and cutter setup** for manual XY readouts. Apply any sight offset once and turn off duplicate onboard correction. Automatic sensor scanning and proprietary mark formats are unsupported.

- Select **Cut sheet** to match the printed page, then enable **Use measured marks**. Enter all three points for an affine fit or all five for a four-corner fit with independent check E. The three-point fit has no independent check.
- Compare the dashed blue original with the pink corrected cut. Review the top and left edge scales, clockwise rotation, skew (positive for an acute angle at A) and centre movement. E shows measured minus predicted position in machine coordinates. Its error must be within tolerance.
- Verify readings against the loaded sheet before each measured preview. Drafts stay separate by page until you change the layout or close the dialog. Reset clears the current page. Always remeasure after reloading. Proof with a pen before fitting the blade.

## Professional Cut Spooler in 7.3

Open **Cutting Manager** (Ctrl+Alt+J). The board shows all saved cutter profiles and queues with pending work. Click a cutter row to filter jobs and history. Choose **All cutters** to return to the full list. The serial column checks the saved COM port and any USB binding every two seconds without opening it. A listed port cannot confirm physical readiness or the status of a Windows or TCP destination.

- **Pause queue** holds new vinyl sends on the selected cutter profile across restarts. **Resume queue** releases that hold without starting jobs. Other profiles remain available. A direct cut submitted to a paused queue stays there. Move to front sets priority. Assign / schedule changes the destination or local release time. Release never starts motion.
- The board stays visible during serial and RAW output. Omega monitors all queues together and sends one confirmed job at a time. Sending describes a host transfer. Sent does not verify the physical cut. Pause sending affects subsequent serial blocks only. F12 requests cancellation. Inspect the machine and any pending Windows jobs. Use the physical stop for buffered motion.
- **Review re-cut** requires confirmation of a stopped machine, cleared buffers and inspection of the partial cut before creating a new full job. Set the origin on fresh vinyl and confirm the run separately. No mid-path resume is attempted. Record usage to resolve an inspection flag.
- **Repeat last sent** in the manager follows the cutter filter. With All cutters selected it uses the latest sent job across the shop. Re-cuts retain the original prepared path data.

![Multi-cutter queue board](docs/spooler73.png)

## Plotter Driver Library in 7.2

Open **Cutting → Plotter Driver Library** (Ctrl+Alt+K). Search by manufacturer or model, or choose **Custom machine** and type both names. The catalogue provides setup guidance. Entries are not hardware certifications or Windows USB drivers.

1. Select a manual setup or a starting template. The serial examples use 9600 baud, 8N1, no flow control and 40 units/mm. The HP-GL small-buffer example uses 32-byte writes with 20 ms between commands. These are examples for comparison with the controller manual, including on Chinese serial cutters. Match the actual handshake, resolution and command mode before activating. GP-GL and proprietary modes are unsupported.
2. Set **Usable X width** to the available travel from the origin after allowing for clamps and roller margins. The optional limit checks sheet X before axis mapping, including compensated paths and jog targets. A wider sheet is allowed if every move fits. Zero leaves the extra limit unset for older profiles. Prepared jobs retain their saved settings. Prepare them again after changing the limit.
3. Verify the offline example and save under a unique name. Activation clears the material override. Use Connection wizard for serial setup, then plot a pen reference to verify scale and direction. Test on scrap before production. Record the inspection in **Driver Manager**, where you can also edit profiles and import or export one driver as JSON. Portable profiles exclude local port, adapter and tool-tap permission.

![Plotter Driver Library](docs/library72.png)

## Plotter connectivity in 7.1

Open a direct or queued vinyl cut. In **Cutting controller → Output**, select the path to your machine. Serial is the default for every job. Selecting a destination never changes a prepared plot or the saved serial port.

- **Serial / USB adapter** refreshes available COM ports every two seconds in setup. If a profile specifies a port, only that port is offered. Use **Connection wizard** to change the binding. A matching USB serial number identifies the bridge, not the attached cutter.
- **Direct TCP / RAW** sends the prepared byte stream to one IPv4 address and port (often 9100). Use only a trusted network and a documented raw plotter service. Traffic is unencrypted. A connection check opens and closes that endpoint without sending plot bytes.
- **Windows printer / RAW** submits the plot to an installed hardware queue with the Windows spooler. This requires a pass-through queue and a cutter that accepts the selected HP-GL or DMPL commands directly. Ordinary graphical printer drivers and virtual file printers are unsuitable. Check the queue in Devices and Printers if output stalls.
- **Check connection** verifies access only. Verify the physical destination and language, then use **Save destination** to remember the address or queue for this profile. Choose **Use for this run** and confirm the job. Registration, jogging, pen plots, calibration and test commands still use serial. Serial pacing, adapter enforcement and buffer queries do not apply to RAW output.
- F12 requests cancellation after the current system call. A slow printer or network can delay cancellation. Use the physical stop for motion. Sent means the host accepted the data. A Windows job can print later. Check the spooler and cutter before restarting. Omega never retries a failed RAW transfer or switches it to another device automatically.

![Output selection](docs/connections71.png)

## Advanced cutting engine in 7.0

In a cut preview, choose **Reduce travel** to shorten carriage moves or **Reduce reverse feed** to prioritize forward motion. The optimizer now considers moving a whole path across up to twelve independent neighbours. Artwork starts with open strokes and smaller bounding areas first to keep nested cuts ahead of surrounding contours. Fine detail uses tighter pivot steps at acute tips when blade offset is enabled.

For long vinyl, set a feed length beside **Sections**, then click **Sections**. The preview shades occupied bands from the lower-left origin. S1 is closest to the origin. Each path stays intact and runs in the section containing its furthest holder point, or later if overlapping artwork must go first. Finishing paths run last. Omega compares nearby moves with a forward sweep, adding a fourfold penalty for tool-up reverse feed. This is a continuous job with no extra stops, seams or origin resets. A large contour or weed frame can still rewind across sections. Review the reverse feed limit and time estimate before sending. This option supports up to 2,000 paths. Reset order restores source sequence.

**Play** simulates travel, cutting, lift cycles and turn delays at the chosen speed multiplier. The rates change the estimate only. **Roll from origin** shows the furthest forward holder coordinate and the corresponding full-width area. Allow additional stock for roller grip, loading margins and any finishing advance. The simulation uses prepared geometry before final driver rounding and excludes serial delays and acceleration.

![Sectional cutting preview](docs/engine70.png)

## Plotter Control Panel in 6.9

Open **Cutting → Plotter Control Panel** (Ctrl+Alt+H) with an HP-GL profile. Press F11 for full screen. Verify the lower-left machine origin, tool removal, roller clearance and axis mapping before opening the port. Opening may toggle control lines. DMPL operators should use the machine panel.

- **Jog** with the direction pad or Alt + arrows. Repeated presses build a target on the map. Alt + 1, 2, 3 or 4 selects 0.1, 1, 10 or 100 mm. Alt + Backspace clears the target.
- **Roll from reference** stages a single feed or rewind from the verified reference, replacing any pending X/Y target. Enter 0.1–5000 mm. Travel outside the sheet clears the target. Check the actual direction at the machine with a small step first.
- **Set work zero** saves the verified position as a local reference. Alt + End stages this point. Alt + Home stages absolute X0 Y0. Neither changes the machine origin. **Mark park** remembers a separate verified point for **Stage park**. Opening or disconnecting a session clears both marks.
- **Lift tool** (Alt + L) stages PU for a supported pen or blade holder. Staging sends nothing. Review the command, check the safety box and confirm Send. Wait for the machine to finish before acknowledging. Port state and TX/RX counts cannot confirm position or tool height. Use the hardware stop for buffered motion.

![Plotter Control Panel](docs/panel69.png)

## Machine Calibration Studio in 6.8

Open **Cutting → Machine Calibration Studio**. Each tile shows a magnified view of the encoded pen-down or blade-down paths. The orange dot marks the first start. Select a tile and preview it before sending a single sample on scrap. Compare corner sharpness, closure and liner condition. Only use speed and pressure commands supported by the cutter.

- **Save machine preset** stores the selected cell’s blade offset, overcut, speed, pressure and current X/Y scale under the active cutter setup. Enter a unique name first. Saving sends no commands.
- **Machine presets** compares saved values with the cutter defaults. Applying a preset replaces those six settings, clears the active material and resets passes to one. The port, adapter binding, communication settings and prepared jobs stay unchanged. A different profile name, model, port, adapter, language or axis setup has a separate library.
- **Pen travel and tracking** adds 2 m and 5 m references. Remove the blade, fit a pen and load 120 mm width plus 20 mm extra length beyond the selected span. Check available travel before sending. Compare the edge gap along the left rail at the 250 mm marks. Enter the final gap minus the starting gap to calculate signed drift per metre. Use **Record measurements only** to preserve scale while checking roller alignment. Scale correction alone cannot fix sideways drift.

![Machine Calibration Studio](docs/calibration68.png)

## Transmission controls in 6.7

Direct and queued vinyl cuts open **Cutting controller → Transmission**. The port list is checked again on acceptance. Omega checks any saved adapter binding and local serial settings at open. These checks cannot confirm the cutter is online or ready. Verify the machine, origin and media before each run.

- **Saved profile** keeps your existing block size and command delay. **Slow serial** starts at up to 32 bytes with at least 20 ms between commands for older or small-buffer controllers. **Long roll** starts at up to 128 bytes and at least 3 ms between commands. Adjust the limits for this run. A positive delay sends at most one command per write. Neither timing preset can detect a full cutter buffer. Use the flow control specified by the manufacturer.
- **Adaptive buffer (HP-GL)** requires a bidirectional link and documented support for ESC . B during cutting with a decimal free-byte count terminated by CR or LF. Verify this in the communication terminal first. Each reply authorizes whole commands within the reported space minus the reserve. See **Adaptive serial transfers in 9.2** for optional batching and timeouts. Invalid or missing replies and stalls stop transmission. DMPL has no adaptive option.
- Check the completion dialog and queue record for active transfer time, payload bytes, write sizes and buffer waits. Query traffic is excluded. A completed transfer does not confirm physical completion. F12 stops further transmission. Use the machine stop for buffered motion and inspect the vinyl before restarting.

![Transmission settings](docs/driver67.png)

## Communication terminal in 6.6

Open **Cutting → Communication terminal** (Ctrl+Alt+T) with an idle cutter. Opening a port may toggle control lines. The terminal is separate from cutting transfers and never inserts a query into a running job.

1. Match baud and flow to the machine. **Rescan** looks for the saved USB adapter by VID, PID and serial number. Verify the attached cutter before opening the suggested port. An unbound profile requires manual identification.
2. Check the manual before enabling each HP-GL query. **Identity** sends `OI;`. **Status** sends `OS;` and displays the returned byte in decimal and hexadecimal. Interpret flags using the model manual. **Free buffer** sends the three bytes `1B 2E 42` (ESC . B) on supported interfaces. A buffer reading does not establish motion or job completion. DMPL permits port and settings checks only.
3. Query once or start periodic status, position or buffer readings. Each reading shows its local time. The interval starts after a complete reply and respects the configured command delay. Stop monitor lets the outstanding reply finish. Unexpected input, invalid replies, serial errors and a 1.8-second timeout close the session. Reopening never restarts monitoring. Copy the timestamped log before closing if needed. It retains up to 300 lines in memory.
4. **Save connection** applies the tested port and communication settings to the active profile. Write block and command delay affect future transfers. Nonzero delay disables the manual tool tap. Existing queue entries retain their saved settings.
5. After a fault, stop the cutter, clear buffered work and inspect the material. Choose **Inspect interrupted jobs** to open Cutting Manager with the inspection filter. Reset the origin on fresh media before queueing a complete replacement. No partial stream is replayed.

![Communication terminal with simulated responses](docs/terminal66.png)

## Cut & Plot in 6.5

Open **Cutting → Cut & Plot** (Ctrl+Alt+X). The window starts with selected artwork when available. Clear **Selected only** for all visible artwork. Choosing one output layer preserves its position relative to the other colours.

- Drag the grid, use the arrow keys or enter the left and bottom offsets in millimetres. Shift with an arrow nudges by 0.1 mm. Rotate in quarter turns. Mirror flips horizontally on the sheet. Reverse changes path direction before blade compensation.
- Set copies across and up, with separate column and row gaps. **Distribute gaps** uses the left and bottom offsets as matching opposite margins. Use **Centre grid** to keep the current gaps. The limit is 500 copies on one sheet.
- For vinyl, choose a weed border of 1–50 mm or zero for none. Separation lines use clear gaps only. Pen mode omits blade offset, overcut, pressure, speed commands and weeding.
- **Plotter controls** opens the HP-GL dashboard with a boundary based on the prepared output. **Review** opens the simulation for export or confirmed sending. The source document stays unchanged.

![Cut and plot window](docs/cutplot65.png)

## Cutting controller in 6.4

Open **Studio → Cutting Manager** (Ctrl+Alt+J), select a ready job and choose **Cutting controller**. Sending a prepared vinyl job directly also opens setup. Press F11 to switch between windowed and full-screen views.

- Confirm the cutter, origin, layout and travel. The motion estimate uses the encoded paths, estimated cut speed, 300 mm/s lifted travel and 150 ms per lift. It excludes acceleration, controller delays and loading. Editing this estimate does not change the speed command.
- For HP-GL cutters that support absolute pen-up moves, optionally enable automatic feed for this run. The final command holds the last X and moves beyond the furthest cut within the declared sheet length. It follows the cut in the same stream. Confirm roller clearance and tool lift support before starting. Re-cuts always start with automatic feed off.
- The live dashboard tracks bytes, active transmission time and estimated transfer time remaining. The map shows the planned path. Physical progress is unknown. Pause and F12 stop further sending only. Use the cutter stop for buffered movement.
- After a fault, inspect the machine, clear its buffer and reset the origin on fresh material. Select the affected entry and **Queue re-cut** for a full replacement. **Repeat last sent** uses the most recently sent cut. Copies creates 1–50 separate ready jobs within a 64 MB limit. Each needs its own confirmation.

![Cutting controller](docs/controller64.png)

## Plotter Compatibility Centre in 6.3

Open **Cutting → Plotter Driver Library** (Ctrl+Alt+K). Choose the model or enter its name. Copy language, resolution, baud and flow from the machine or its manual. The list provides setup guidance for Graphtec, Roland, GCC and other families. A listing does not certify a model. Serial controls require an 8N1 serial or USB serial port with HP-GL or experimental DMPL mode 2. GP-GL, proprietary USB printer interfaces and other command modes are unsupported.

1. Review the offline move and save a new profile. This activates it, clears the material preset and leaves the port unassigned. Optional speed, force and tool tap are off.
2. Use **Connection wizard**. Refresh before and after connecting an idle USB adapter to identify new ports. Check port access sends no commands. Opening a port can toggle control lines.
3. For HP-GL only, if the manual supports Output Identification, remove the tool and choose **Query identification**. After confirmation Omega sends only `OI;` and waits up to 1.5 seconds for a text line. Verify any reply against the machine label. A reply does not validate motion or units. Some cutters do not answer.
4. Check axis direction and scale with a pen on scrap. The centre shows recent calibration records for the active profile name, model, serial connection, protocol and axis settings. Changing those settings starts a separate history. Older untagged records remain in Machine Calibration Studio.

![Compatibility Centre](docs/compat63.png)

## Fine detail cutting in 6.2

Choose **Cutting → Material presets → Small lettering** and save the preset, or tick **Fine detail** in the Cutting Console or Production workspace. The preset uses the cutter offset, one pass and zero overcut. Speed and force remain on device defaults. Verify offset on scrap before a production run.

- On closed artwork up to 25 mm across, Omega looks for a straight edge at least 1 mm long with an interior point on the 0.025 mm grid. It starts near the midpoint and limits any requested overcut to half the first segment. Start positions on curves without a suitable edge stay unchanged. See 8.2 for the small polygon exception.
- With offset enabled, turns of 60° or more use pivot increments of at most 7.5° before rounding. A closed contour with no overcut finishes the blade swivel at its seam. Open strokes stay open.
- Fine detail orders nested artwork from smaller bounds to larger and attempts to shorten tool-up travel for up to 2,000 paths. Each production layer uses the same initial cutting plan for preview and batch queueing. Manual preview edits only apply to output from that preview.
- In the animated preview choose **Inspect path**, select a contour and press **Play**. Blue shows the holder route, dashed orange shows the nominal contour when compensated, and the ring marks entry. The local timeline includes repeat passes. Turn inspection off to review the whole sheet. Playback uses planned coordinates before final device rounding.

![Inspecting a letter contour](docs/lettering62.png)

## Plotter dashboard in 6.1

Open **Cutting → Plotter Control Panel** (Ctrl+Alt+H) with an HP-GL profile. Confirm the absolute origin, driver axes, resolution and travel limits at the machine. Remove the tool before testing motion. Opening a serial port may toggle control lines.

- **Jog / feed** stages relative steps from 0.1 to 500 mm or an absolute X/Y target. Work zero is a local reference. The cutter origin stays unchanged.
- **Trace boundary** stages a pen-up rectangle around the prepared cut, followed by a return to the operator reference. The main dashboard uses all visible colours and current cut settings. For nested work use **Production workspace → Plotter** for the current panel and displayed layer selection. Check the full travel including approach and return. Hover over the command preview to inspect HP-GL.
- **Speed / force** uses VS and FS only when enabled by the active profile. Check the cutter manual for units. Changes sent to the machine can persist. A subsequent job may override them.
- **Serial log** shows command requests, transfer results and received bytes in hex. TX/RX counts do not establish position or completion. Verify the actual position after every command. After a disconnect, stop the machine, verify tool lift and restore X0 Y0 before reconnecting. No interrupted command is replayed. Use the physical stop for buffered motion.

![Plotter dashboard](docs/dashboard61.png)

## Production workspace in 6.0

Open **Cutting → Production workspace** (Ctrl+Alt+W) to arrange visible artwork on the current stock. Grouped copies keep colours together. Use separate objects for independent single-colour pieces or overlapping tiles for oversized designs. Tiles stay locked to preserve the seam.

- Drag a piece, use arrow keys (Shift for 0.1 mm), or enter X and Y from the lower left and choose Move. Undo move restores the previous position. Auto nest replaces manual moves. Placements last until the workspace closes.
- Squares or diamonds reserve 9 mm around the artwork. Each colour on a panel gets identical alignment marks and feed. These are manual alignment marks. Colour separation keeps full paths, including hidden overlaps. This workspace omits automatic weed boxes.
- Choose a single layer to preview its toolpath. Queue all layers checks every panel and colour before adding the run to Cutting Manager. Load the corresponding vinyl and confirm the origin before sending each job. Total feed counts each colour separately.
- Position head opens HP-GL positioning for the selected lower-left corner. Verify the machine origin and travel before moving. Opening the workspace and queueing jobs send no motion commands.

![Production workspace](docs/workspace60.png)

## Weeding Studio in 5.9

Open **Cutting → Weeding Studio** with visible artwork on the sheet. Choose the vinyl colour. The studio uses the current machine, material, copy count, spacing and mirror setting. Its margin and dividers apply to this job only.

![Individual weed boxes](docs/weeding59.png)

- **Individual letter boxes** frames separated contours. Nested holes, overlapping frames and nearby details share a box. Grouping follows geometry. Detached accents and dots can form their own frames. Inspect them before cutting.
- **Automatic panels** finds clear horizontal bands, then looks for vertical gaps independently within each row. **Horizontal strips** and **Vertical strips** divide along one axis. **Outer box only** frames the selected colour once per copy.
- Set **Box margin** from 1 to 50 mm. The planner checks spacing against blade offset, calibration and driver resolution. Increase the margin or copy gap if output is blocked. **Min. strip size** skips dividers that would create narrow strips. **Protect up to** gives contours with a width or height at or below this threshold extra space. Use the preview to check small letters and narrow features.
- The area comparison uses nominal frame dimensions. It estimates the share of one enclosing rectangle left outside the smaller boxes. Actual vinyl consumption depends on how the operator removes and reuses the material.

![Automatic weed panels](docs/panels59.png)

Choose **Artwork then weeding** for one job with artwork first, dividers next and frames last. The selected pass count repeats every path. For repeated artwork with single-pass weeding, use **Artwork only** followed by **Weeding only**. Keep the origin, stock, machine settings, margin, colour, mirror and copies unchanged. Do not advance the vinyl between jobs. Grey paths are excluded. **Simulate and review** opens the cutting preview for playback, machine checks, export or confirmed sending. Test on scrap first.

## Cutting production in 5.8

![Machine queues and release times](docs/production58.png)

Open **Studio → Cutting Manager** with **Ctrl+Alt+J**. Each cutter profile has its own queue view. Choose **All cutters** for a shop-wide view. Omega transmits one job at a time.

1. Select a waiting job and choose **Assign / schedule**. Save its original connection or a compatible profile. The prepared paths, scale, blade settings and pass count stay fixed. A one-time change in the routing dropdown applies only at dispatch unless saved through this dialog.
2. Select **Hold until local time** to release the job for review later. **Scheduled** lists held jobs. Clear the hold to release early. **Move to front** prioritises a ready job. Neither release nor priority sends commands. Verify the port, cutter, origin and material before confirming a send.
3. The transfer window displays job ID, profile, serial port, progress and throughput. Pause or resume the active transfer, or use F12 to stop sending. Buffered motion may continue. Use the machine stop when needed.
4. Check **Needs inspection** for failures, interruptions and transfers stopped during sending. Inspect the machine and clear buffered commands according to its manual. **Queue re-cut** creates a new full job linked to the original. Reset the origin on fresh stock before sending it. Never resume from an assumed blade position.
5. Choose **Record usage** after physical inspection. Mark a sent job completed, record scrap or a partial cut, or confirm no vinyl was used. Enter stock width and actual feed in millimetres, including setup waste. Multiple passes use the same sheet. Editing replaces the measurement for that transfer. Production inventory remains separate.
6. **Daily report** uses the local transfer date and current cutter filter, across all final transfer states. Export CSV for job IDs, source jobs, outcomes, dimensions and area. Unrecorded jobs are excluded from usage totals. The scrap figure includes all entered stock on scrap or partial jobs.

![Daily vinyl usage report](docs/daily58.png)

## Plotter Driver Manager in 5.7

![Driver Manager with offline test commands](docs/drivers57.png)

Open **Cutting → Plotter Driver Manager**. This manages Omega’s serial plotter profiles. Install any required Windows USB serial driver separately.

1. Select **New profile** or **Edit profile**. Select or type the manufacturer and model. The list provides names for identification only. Check that the cutter supports HP-GL or the exact experimental DMPL mode 2 dialect. Verify units, axes, flow control, baud rate and supported commands against the machine manual. Saving activates the selected profile and clears any material override.
2. With the machine idle, run **Connection wizard**. Identify the COM port by unplugging and reconnecting the adapter, then refresh. Where VID, PID and a serial number are present, **Require this USB adapter** checks that identity before opening a serial port. The check follows the profile, including stored jobs using that profile. If the COM number changes, select the new port for the same adapter. To change adapters deliberately, clear the binding and complete the access check, then bind the replacement. Identical or cloned USB identifiers and a different plotter on the same adapter cannot be distinguished.
3. **Refresh ports** and profile selection send nothing. **Check port access** opens and closes a port and can toggle control lines. Check **Diagnostics** if the port is unavailable. Local encoding verifies command generation only. It cannot establish compatibility with the actual machine.
4. Review the generated bytes and **Preview test** for the active profile. Test with the tool removed before attempting a pen proof or blade test on scrap. Check travel direction, size, closure and cut quality. **Record inspection** stores your latest pass or fail and notes locally for that exact named configuration, pattern and output. This is an operator observation. It does not authorize any subsequent transfer.
5. **Export one** writes one JSON profile without its port, USB binding or stationary tool-test permission. **Import one** adds a uniquely named draft. Review settings before saving. Use **Cutter profiles → Driver and transmission → Back up profiles** for a full local backup including connection details.

## Fine detail and roll tracking in 5.6

![Cut preview with reverse feed estimates](docs/engine56.png)

1. For small lettering, open **Cutting → Plotter Control Centre** and enable **Fine detail** for the current vinyl job. It removes alternating, nearly straight vertices on closed contours within 0.025 mm of a chord up to 2 mm long, preserving turns above 12°. Eligible loops up to 25 mm across start near the midpoint of a straight segment at least 1 mm long, on the working grid. See 8.2 for the small polygon exception. With blade offset enabled, larger swivels can use finer arc steps. Inspect a scrap cut before production. This setting leaves source artwork, pen plots, test patterns and separate batch exports unchanged.
2. Choose **Simulate and review**. Smaller closed contours precede enclosing outlines. Adjacent manual moves are limited to disjoint artwork bounds. Review repeated edges in red. Whole duplicates are suppressed automatically. **Cut shared edges once** remains optional for uncompensated paths.
3. For long rolls try **Reduce reverse feed**. It reorders up to 2,000 paths, keeping overlapping artwork in sequence and weed cuts at the end. A reduction in reverse feed can add sideways travel. Compare distance and time before choosing. **Reset order** restores the generated order.
4. **Reverse limit** is off by default. A positive value blocks output from this preview above the cumulative backward sheet-Y distance, including cutting, lifted travel and repeat passes. This calculation assumes Y is the feed axis. It uses planned coordinates before final device rounding. It cannot detect actual slip or restrict independent exports, queued jobs or the cutter panel. Use the pen tracking test and split long work into panels as needed.
5. The time estimate includes an adjustable allowance for changes in cutting direction. The default 15 ms per 90° is an assumption. Set it to zero for the previous timing model. This setting has no effect on machine speed.

## Cutter calibration in 5.5

![Calibration grid](docs/calibration55.png)

1. Open **Cutting → Machine Calibration Studio**. Load at least 85 × 85 mm of fresh scrap. Check the blade depth and machine settings. Keep the same lower-left origin for all nine tests. Cell 1 is at the lower left and cell 9 at the upper right. The numbers are screen labels only.
2. Choose a square with triangle, circle with diamond or stepped corners. Use **Blade offset × overcut** with hardware compensation disabled. Move right for more offset and up for more overcut. Inspect rounded corners, hooks and gaps at closure.
3. **Speed × pressure** requires a supported HP-GL setup with VS and FS enabled. The active settings are the upper limits. The step sizes determine the lower trials. Start at cell 1. Check weeding and the liner after each cut.
4. Preview and confirm each cell separately. A Previewed label tracks positions opened during this session. Check the scrap because opening a preview does not confirm a cut. Never reuse a cut position. Change scrap when changing grids. Enter observations and choose **Record result**. **Save new material and apply** creates a one-pass preset using that cell. Saved results include the latest 200 entries on this computer.
5. For feed accuracy choose **Pen travel and tracking**. Remove the blade, fit a pen and check alignment and roller pressure. Compare the return gap and lateral drift before applying scale correction. Scale cannot fix slipping rollers.

## Manual plotter control in 5.4

Open **Cutting → Plotter Control Panel** with an HP-GL profile. Check absolute coordinates, driver axes, units, travel and origin against the machine manual. With the tool removed and machine idle, verify X0 Y0 before connecting. Opening a port may change control lines.

![Manual plotter control](docs/control54.png)

- Click the travel map or use the step buttons to propose an absolute target. Review the bytes before arming. **Set work zero** bookmarks the last operator-confirmed position for this connection. **Go to zero** stages a return there. **Origin** always stages machine X0 Y0. Set hardware origin on the machine.
- **Lift tool** sends PU. **Speed / force** sends only VS and FS fields enabled in the profile. Values are device-specific and may persist on the machine. Manual adjustments leave saved profiles unchanged.
- **Down + up test** requires explicit permission under **Cutter profiles → Driver and transmission** and zero command delay. Verify standalone PD and PU support first. Load scrap, install the tool safely and keep clear. The stationary test sends PD and PU together. A transfer failure can leave the tool down. Check the actual lift before removing the tool or jogging.
- Confirm each command separately. Verify that motion has stopped and acknowledge the result. TX and RX count serial bytes. Neither confirms machine position, tool state or job completion. Disconnect and restore a known machine state after a mismatch.
- **F12** in the active transfer window stops further transmission and requests clearing pending host output. **Use the machine stop for moving or buffered commands.** Follow the machine manual to clear its buffer before reconnecting.

## Four-corner print and cut in 5.3

![Measured sticker sheet](docs/printcut53.png)

1. Set artwork width, contour offset and spacing. **Vector edge bleed** extends vector colours under the original artwork by the specified distance from the artwork edge. For 0.5 mm beyond a 2 mm outline use 2.5 mm bleed. Inspect small holes and overlapping colours. For photos prepare bleed in the original image. Studio labels retain their own bleed settings.
2. Choose **Four corners + check cross E** before exporting. Enter a total quantity to split copies across sheets or use **Fill sheet** for one full page. Print the PDF at 100%. Page numbers, registration crosses and bleed stay out of the cut paths.
3. Select the matching **Cut sheet** and enable **Use measured marks**. Set the machine origin at the sheet’s bottom left. Measure A (dotted upper left), B (upper right), C (lower left) and D (lower right) in mm, X right and Y up. Drag rings for rough placement and enter precise coordinates from the machine.
4. Measure E at the top centre independently. Omega fits a projective transform to A–D and blocks preview when the predicted E misses the measured E by more than the tolerance (default 0.50 mm). This checks one location. Local paper stretch and blade tracking still require a pen proof.
5. Preview and send one sheet at a time. Changing layout resets readings. Switching sheets clears confirmation. Remeasure after loading each sheet, including partial final pages. Leave four-corner mode off for older three-cross prints.

## Plotter compatibility and diagnostics in 5.2

Open **Cutting → Cutter profiles → Driver and transmission** to record a model, choose the command language and set a delay. Model names are labels. Omega does not infer command support from an adapter or model name.

![Plotter protocol configuration](docs/protocol52.png)

- **HP-GL** remains the default for new and existing profiles. Manual positioning and post-cut feed advance require HP-GL.
- **DMPL mode 2** is experimental. Verify the exact dialect and units/mm with the manufacturer. Omega uses the absolute mode 2 initialisation and U/D movement syntax illustrated by the [Inkcut DMPL protocol reference](https://github.com/codelv/inkcut/blob/master/inkcut/device/protocols/dmpl.py). It uses the configured resolution and axes. Set speed and pressure at the machine. DMPL export uses .dmpl files. Import still reads HP-GL only. DMPL has no production cost attachment, manual jog or automatic advance.
- **Command delay** spaces serial commands by 0–1000 ms. Zero uses the normal block transfer. This is a host-side pacing setting. It does not change cutting velocity, exported file contents or flow control. Long delays can add substantial transfer time.
- The cutter queue stores validated absolute paths with the saved profile. Subsequent dispatch uses the saved language. A job cannot be rerouted between protocols. Prepare a new job to change languages.

### Check a cutter before production

![Plotter compatibility report](docs/diagnostics52.png)

1. Choose **Cutting → Plotter diagnostics**. Refresh after plugging in the adapter. Check the port, description, USB vendor and product IDs and serial number where supplied. The selected inspection port applies to the diagnostic test preview. Use the connection wizard to save it permanently.
2. With the machine idle and safe, choose **Check access**. This opens and closes the port without issuing plotter commands. Opening it can toggle control lines. Close other programs using the port if access fails.
3. Review **Test commands**. Choose the square, circle, corner ladder, axis steps or diagonal cross. The nominal pattern spans 15 mm with a 5 mm inset. Remove the tool and use **Preview test → Machine check** before testing on scrap. Initialisation may reset machine settings. Use **Calibrate travel** with a pen and 120 × 120 mm of scrap for the 100 mm reference.
4. **Save report** records local configuration, adapter details, access and encoding results. It excludes the session log. A successful report does not confirm hardware compatibility or physical motion.
5. **Session log** shows up to 30 recent transfers, including the first 2,048 bytes reported written for each. This can include artwork coordinates. The log stays in memory and can be cleared. Inspect the cutter after any interruption before sending again.

## Roll production in 5.1

Choose **Cutting → Roll production** or **Roll production** in the Cutting Console. The planner uses the document width, visible artwork, mirror setting and active cutter profile. Opening from the console carries over its vinyl speed and pressure. Roll layout has its own placement, edge spacing and finishing settings.

![Roll production with mixed rows and cumulative feed](docs/roll51.png)

1. Choose a vinyl colour and copy count. For separate colour passes, keep layout settings consistent. The planner positions the full design before filtering colours so layers stay registered. **All visible colours** combines them into a single cut.
2. Set **Max panel feed** to the longest piece you want to track at once, up to the document length. **Group copies** keeps each design together. Allow rotation to compare upright, turned and mixed rows. Leave rotation off for directional material. **Tile oversized art** splits a design with the specified overlap. Review the row, column and source coordinates before assembly.
3. Set **Edge to artwork** and **Copy gap**. A weed border of 1–50 mm surrounds the panel artwork. Zero disables it. Allow extra edge space for the border, blade offset and calibration. **Separate clear gaps** adds lines only through sufficiently wide empty bands. **Reduce tool-up travel** preserves overlapping contour order and keeps finishing cuts last. Panels above 2,000 paths retain their original order.
4. Enter the material cost per square metre in your currency and the estimated cutting speed. **Calculate layout** updates the panel table. **End mm** is cumulative feed for this pass. The area includes the full roll width. The unused percentage measures space outside the rectangular design footprints, excluding internal cutouts. Motion time includes passes, travel at 300 mm/s and a 150 ms lift cycle. It excludes loading, acceleration and operator time. These rates do not change the machine speed.
5. Select a row to inspect the panel. **Preview panel** opens simulation. Changes inside that preview apply only to the individual panel action. **Export PLT set** writes a new folder with one file per included panel and a roll.csv manifest. **Queue panels** adds the checked panels together for individual review in Cutting Manager. Nothing is sent automatically. Set the origin and check tracking for every panel. Queue status measures transmission. Verify physical completion on the cutter.


## Cutting Console in 5.0

Choose **Cutting → Plotter Control Centre** (Ctrl+Alt+C). The roll map uses the document width and length. The orange marker is a proposed position measured from the lower-left origin. It does not track the physical carriage.

![Cutting Console with a staged position and sheet margins](docs/console50.png)

- **Position the tool** — Click the map or enter X and Y. Choose **Position tool** to open manual control. Remove the tool, set the machine origin and verify clearance. Open the saved port and choose **Stage console target**. Review and confirm one move. Map clicks alone never send commands.
- **Place artwork at target** — Enable this to move the lower-left corner of the visible design for this job. All colours share the same reference. Copies, mirroring, compensation and calibration still apply. This leaves the project and machine origin unchanged.
- **Margin** — The blue band reserves the same minimum clearance on all four sides. The console checks production paths including weed boxes and blade compensation after device rounding. The margin applies to production artwork, independently of manual moves and scrap tests.
- **Test on scrap** — Preview one square with triangle, circle with diamond or stepped corner pattern. Each uses a 15 mm nominal footprint starting 5 mm from X0 Y0. Check blade depth and pressure on fresh material.
- **Queue and history** — Review transfers and interrupted jobs. **Queue last cut again** copies the last sent vinyl job with its original settings for review. It never sends automatically. For partial jobs, inspect the work, reset the cutter and use fresh material before a full re-cut.
- **Advance vinyl** — After a queued or direct vinyl transfer, wait until the cutter has stopped. Inspect the cut, remove the tool and check the end position and origin. Select **Advance vinyl** in the transfer dialog. Enter the extra feed past the greatest cut Y, then review and confirm. This absolute tool-up move retains the final X, respects the saved axis mapping and stays within the job length. It does not return to zero. Reset the origin before another job.

## HP-GL driver and communication settings in 4.9

Open **Cutting → Cutter profiles**. Duplicate a profile for each cutter, give it a unique name and select **Driver and transmission**. Check the machine manual before changing these settings.

![Driver and transmission settings](docs/driver49.png)

- **Resolution** sets the output units per millimetre from 10 to 1000 in increments of 10. Existing profiles default to 40. At 100 units/mm a 10 mm move uses 1000 units. A mismatched resolution can cause excessive travel.
- **Axes** refer to the sheet. Reverse X or Y to send negative coordinates about the origin, then optionally swap the two axes. Check the sample command shown for a 10 × 5 mm target. Only enable reversal if the machine accepts negative coordinates and has clearance on that side of zero. This setting is separate from mirroring artwork.
- **Serial write block** sets the maximum number of bytes per write from 16 to 1024. Start with 256. Smaller writes can help older adapters. Match baud and flow control to the cutter. The setting does not change the machine's internal buffer.
- **Back up profiles** saves the current draft, including ports and driver settings, to JSON. **Restore profiles** adds selected copies or replaces the entire draft. Review all settings, then save or cancel. Material presets and queued jobs are stored separately.
- **Connection wizard** shows USB vendor and product IDs and the serial number when the operating system supplies them. If the port is missing, check the adapter driver and cable, then refresh. For an access error, close other programs using the COM port. A successful access test does not verify the cutter language or settings.

**First run** — Remove the tool, verify the machine origin, and start with a small manual move on each axis. Verify actual travel before framing a job or fitting the tool. The driver settings apply to new PLT files, direct sends, tool-up checks and queued output. Existing queued bytes retain their original mapping. Reprepare the job to change it.

The editor and simulation retain the 0.025 mm artwork grid. Output rounds to the selected device resolution. Higher output resolution cannot restore detail lost on that grid. Lower resolution can merge nearby features. Check small details on scrap. PLT import still assumes standard axes at 40 units/mm. Keep the project file for editing.

## Manual plotter control in 4.8

Choose **Cutting → Plotter Control Panel** or open it from the Cutting Console. Use this with an idle HP-GL machine configured for absolute coordinates with the matching profile resolution and axes. Check the machine manual first. No model-specific commands are assumed.

![Manual positioning in offline preview](docs/jog48.png)

1. **Remove the blade or pen.** Set and verify the lower-left origin on the machine. Check roller clearance, available travel, axis directions and media size. Sheet limits come from the document. The software cannot detect hardware limits.
2. Choose a saved cutter profile with a COM port. Use **Connection wizard** to diagnose access and save port settings. **Open port** may toggle serial control lines. It clears any offline target and sends no positioning command. Verify X0 Y0 again before arming.
3. Start with a small step. The direction buttons adjust the proposed target. **Feed** increases Y and **Rewind** decreases Y within the sheet. **Origin** targets X0 Y0 without changing the machine origin. **Clear target** restores the last operator reference. Absolute entries round to one device unit. Manual positioning uses raw device coordinates without job calibration.
4. Review the command and target. Check the readiness box, choose **Send one move** and confirm. The machine controls travel speed. Wait for the holder to stop and verify the position before acknowledging it. The reference depends on your confirmation. There is no live position readback.
5. If motion is unexpected, **use the machine stop**. Disconnecting cannot stop buffered motion. After a mismatch or interruption, clear the device buffer per its manual and re-establish X0 Y0 before reconnecting. Return to origin and verify the setup before a job.

**Vinyl speed and pressure** — The Cutting Console loads VS speed and FS force from your active profile or material. Changes apply to the current centre session, including its preview test cut. Choose **Device** to omit a command. Only use values supported by the machine. These numbers are device-specific. The profile and material editors reload the saved values. Pen plots, manual positioning and tool-up checks omit both commands.

## Plotter control in 4.7

Use **Cutting → Plotter Control Centre** (Ctrl+Alt+C) with an HP-GL plotter configured to match the active driver profile. Choose the profile and colour, then select **Vinyl blade** or **Pen plot**. The centre starts in blade mode each time.

- **Vinyl blade** uses the active cutter and material settings. Review blade depth and make a test cut on scrap.
- **Pen plot** keeps travel calibration, colour selection, copies and mirroring. It omits blade offset, overcut, weed lines, weed boxes and VS/FS commands. Set pen speed and pressure on the machine. The preview starts at one pass. Use direct send or export a PLT. Pen plots bypass the vinyl job queue.

### Check travel before lowering the tool

![Plotter travel check](docs/plotter47.png)

1. Open the preview and finish any path reordering, shared-edge changes or pass adjustments. Choose **Machine check**. Read the holder coordinates from the lower-left origin. They include compensated paths and any finishing cuts. Check physical clearance separately.
2. **Remove the blade or pen.** Confirm the machine is idle, set the origin and check roll travel and pinch rollers. Initialisation can reset settings. Verify your machine's HP-GL behaviour on scrap first.
3. Choose **Frame job boundary** to trace the holder limits once or **Dry run full route** to follow every point and pass. Both use absolute tool-up moves at device travel speed and return to X0 Y0. The return is an extra move outside the displayed path bounds. The check does not simulate cutting pressure or speed.
4. Export a separate check PLT or choose **Send motion** and confirm. Wait for the machine to stop. Transfer completion only confirms bytes sent. Use the hardware stop for unexpected motion.
5. Fit the correct tool, verify the origin and settings again, then send the production job separately. Repeat the check if you change the job.

## Workspace controls in 4.6

![Compact Artwork toolbar and docked panels in dark mode](docs/workspace46.png)

- Choose **View → Artwork toolbar** to switch to icons only, hide individual tools or restore the full labelled toolbar. Hidden tools keep their keyboard shortcuts.
- Arrange panels using **Toolbars**, choose a theme and select **View → Workspace → Save workspace as**. Give the layout a name. Under **Saved workspaces**, choose a name to apply or delete it. Applying a preset restores its mode, panel layout, theme and Artwork toolbar choices. Theme and tool choices apply across modes. Projects and artwork stay open.
- Click a vinyl swatch to recolour the selection and set the drawing colour. Right-click to change only the colour for new artwork. The tick marks the drawing colour when it matches a swatch.
- Follow the teal cursor marks on both rulers. While moving artwork, pink marks show snap targets. The badge identifies the source for each axis as Guide, Sheet, Object or Grid. Hold **Alt** while dragging to bypass snapping.

## Batch Production Studio in 4.5

Open **Studio → Batch Production Studio** or use the button in the Trace workspace. Convert multiple images to SVG locally without sending a job to the cutter.

![Batch Production Studio showing five completed designs and one damaged input](docs/batch-studio.png)

1. Select **Add images** and choose PNG, JPEG or BMP files. Add more files from other folders if needed. Duplicate paths are skipped. The queue accepts matching filenames from different folders. Each source can be up to 24 megapixels. Tracing uses a working copy up to 1,200 pixels on the longest side.
2. **Colour logo** detects up to eight colours independently per design. Choose edge-connected background removal, global background removal or keep the original colours. **Auto black and white** chooses a threshold per image. **Pen centrelines** traces strokes and may produce open paths.
3. Set the image width, minimum island size, smoothing and node tolerance. **Save** stores these settings as a local batch preset. Presets exclude source paths and the output folder. Each design keeps its aspect ratio.
4. Choose a parent folder and press **Start batch**. Each run creates a new `Omega-batch-…` folder. Each completed design gets a numbered subfolder. With colour separation enabled it contains `all-colours.svg` and aligned `pass-…svg` files. Otherwise it contains `artwork.svg`. Keep the common page origin for separate vinyl passes.
5. **Pause**, **Cancel batch** and closing a running queue take effect after the current image finishes. **Resume** continues a paused queue in the same session. Completed outputs are retained. Starting another batch creates a new run.
6. **Open output** opens the current run. Check `report.csv` for each source path, status, output folder, colour count, paths, open strokes, nodes and error details. If an image fails, processing continues. Correct the input at its original location and use **Retry failed** to replace the queue with just the failed rows and run them in a new folder. The report contains local filenames and paths, so review it before sharing.

## Image Tracing Studio in 4.4

Choose **Design → Image Tracing Studio** or use **Image Tracing Studio** in the Trace workspace to open a PNG, JPEG or BMP. This entry starts **Auto logo**. **Ctrl+I** still opens the general artwork importer. Bitmap tracing uses a working copy up to 1,200 pixels on the longest side.

![Image Tracing Studio with the original and vector nodes](docs/trace-studio.png)

1. **Auto logo** separates flat colours and removes similar background pixels connected to the edges. **Auto B&W** estimates a brightness threshold from opaque pixels and uses the edge colour to decide whether to trace light or dark areas. Check **Trace light pixels** if the image has a border. **Pen lines** produces centrelines for plotting, which can include open paths.
2. Click the source to isolate a colour. Choose **Remove sample** before clicking to discard matching background pixels everywhere. Adjust RGB distance, minimum area and island removal. Inspect thin strokes and small holes before increasing smoothing or node tolerance.
3. Use **Compare** and move the slider to reveal the original on the left and vectors on the right. Use the wheel to zoom, drag the vector pane to pan, and choose **Fit both** to reset. **Nodes**, **Cut lines** and **Overlay on source** affect the preview only.
4. In **Separate colours**, assign source colours to vinyl or exclude them. Matching assignments merge before tracing. Choose one pass to inspect it. **Insert vectors** keeps all assigned passes.
5. Set **Image width** in millimetres. **Export SVG** saves the combined vectors. When a single pass is visible, **Export pass** saves only that colour. **SVG set** creates a fresh folder with `all-colours.svg` and a file per vinyl colour. The files share the same origin and full image dimensions, including transparent margins. Preserve the page origin when importing them. Use one colour at a time for cutting to avoid retracing shared edges. Open centrelines remain stroked paths.
6. In **Print & Cut Studio**, select an unlocked bitmap layer and choose **Trace image** to replace it with closed vectors. Original scale and rotation are preserved. **Undo** restores the bitmap. Use **Edit shapes** for node editing. The trace dialog's width controls standalone SVG exports.

## Shape & Vector Studio in 4.3

Open **Design → Shape & Vector Studio** to build artwork for the vinyl canvas. From **Print & Cut Studio**, use **+ Shapes** for a new vector layer or **Edit shapes** on an unlocked vector layer, including artwork reopened from an `.ovlabel` file.

![Shape and Vector Studio](docs/shape-studio.png)

- Drag to draw rectangles, ellipses, polygons and stars. The white drawing area is 160 × 110 mm with grid lines every 10 mm. Use **Snap 1 mm**, hold Alt to bypass snapping, or hold Shift to draw equal width and height. Wheel to zoom and use **Fit** to see the complete design.
- Adjust the corner radius, side count or star inner radius while the primitive is selected. Radii are capped at half the shorter side. **Fill colour** changes selected artwork in Select mode and sets the next colour in drawing modes.
- **Freehand** smooths a stroke. Turn off **Close freehand** for open lines. **Bézier pen** accepts clicks for corners and drags for tangents. **Nodes** edits one selected path, including anchors, segments and curve handles.
- Ctrl-click shapes or rows to select several paths. **Weld** joins the filled areas. **Intersect** retains their common area. **Subtract** removes higher numbered shapes from the lowest numbered selection. **Exclude** removes areas covered an even number of times. The result uses the lowest numbered selection's colour. Boolean operations require closed shapes.
- Enter a positive contour distance to expand, or a negative distance to inset. Inspect the pink preview. Choose round, bevel or mitre joins. **Apply offset** replaces the selection unless **Keep original** is ticked. Reset the distance to zero to dismiss the preview.
- **Save selection** stores a reusable vector preset in the local shape library. **Add preset** places a copy. **Insert artwork** sends the entire drawing to the canvas as grouped paths when it contains multiple objects. Ungroup to edit individual paths. Print & Cut accepts closed artwork and fits it to the layer width. Saved artwork keeps paths and colours. Primitive controls are available during drawing, with node editing available after reopening.

## Print & Cut Studio in 4.2

Open **Design → Print & Cut Studio** to build a layered label and repeat it or merge a CSV. **Label Designer** below remains available for simpler grids and paired SVG exports.

![Print and Cut Studio](docs/print-studio.png)

1. Set the trim size, safe inset and background bleed in millimetres. The default 82 × 42 mm label with 2 mm bleed fits ten copies on A4. Pink shows the cut, teal marks the safe area and blue indicates the selected element. Guides stay off the print.
2. Choose **+ Image** for a PNG, JPEG or BMP up to 24 megapixels or **+ Canvas** for visible closed vector artwork. A transparent PNG is best for silhouette cutting. Opaque white counts as artwork. Set a heading and optional QR, Code 128 B or EAN-13 value. Drag the artwork, heading or symbol, or set its X, Y and width under **Selected layer**. Coordinates start at the top left of the label.
3. **Artwork contours** follows the logo silhouette and wraps the heading and symbol in protective rectangles. The safe inset becomes the outer offset. Separated elements can produce multiple cuts. Use rectangle or rounded rectangle for a single label. Bleed extends the background colour beyond trim. Inspect narrow gaps and small features before cutting.
4. Choose **Arrange sheet** to position copies, set spacing between bleed edges and adjust the three registration crosses with **Mark inset**. Check the cut overlay and export the PDF. Keep the dialog open and leave the layout unchanged. Save the design separately with **Save as**. Sheet and calibration settings belong to the current job.
5. Print at actual size, scan a sample and load the sheet. Choose **Calibrate from printed marks**. Set the cutter origin at the bottom left. Measure A (top left beside the dot), B (top right) and C (bottom left) in cutter coordinates, X right and Y up. Review the correction, confirm and preview the contour job. Re-measure after changing paper or reloading. This is manual registration. The correction adjusts cutter paths only. Test with a pen or scrap before production.

### Label typography

Select an unlocked text layer and click **Typography**. Edit the text or insert CSV fields, choose an installed scalable font and inspect the live preview. The preview shows the current record and actual printed dimensions including effects. **Apply typography** commits one undoable change. **Cancel** leaves the layer unchanged.

![Label typography](docs/typography.png)

- Choose **Straight** for up to 16 lines and 512 characters. Align shorter lines left, centre or right within the block. Adjust letter spacing and line spacing. Use **Arch**, **Reverse arch** or **Circle** with one line. Arch radius changes the curvature. Circle fits the text around one revolution.
- Choose bold, italic or underline and select separate text, edge and shadow colours. Increase outline width to show the edge. Set shadow X and Y to zero to remove the shadow. Percentages are relative to the font size before fitting. Positive shadow offsets move right and down.
- Width and height are maximum dimensions in millimetres. The whole block scales proportionally including outlines and shadows. Review placement on the label after applying, then use **Arrange sheet** to check every CSV record. The cut surrounds the text block and effects without tracing individual letters.
- Existing v4.1 projects retain their original text layout until typography is applied. Projects with styled text require v4.2 or later. Install the same fonts when moving projects between computers. The status bar warns when Qt substitutes a different family. Font files are not embedded in projects. Exported PDFs use vector outlines.

### Layers and editable projects

- Use **+ Text**, **+ Code**, **+ Image** or **+ Canvas** for up to 32 independent layers. Keep the combined artwork within 24 megapixels and 40,000 vector points. Raster images are embedded as PNG. Closed vector art remains vector.
- Select a layer in the list or on the label. Drag the square to change width, the circle to rotate, or enter precise values. X and Y locate the top left of the rotated bounding box. Text fits the specified maximum width and defaults to a 12 mm height limit. Visible bounding boxes must stay inside the safe area without overlap.
- Ctrl-click multiple layers to align their edges or centres. **Space X** and **Space Y** distribute at least three elements with equal gaps across their current span. Hidden and locked layers are skipped. Hidden layers stay out of both print and cut output. Use **Undo** and **Redo** to restore edits.
- **Save as** writes an editable `.ovlabel` file up to 32 MB. **Open** restores artwork, layer settings, field patterns and trim. Save before closing. CSV contents are separate and must be reimported.

### Personalised sheets

Import a UTF-8 CSV up to 2 MB with unique headers and up to 500 records. Use **Field** in text or code layers to insert a column or the four-digit serial `{number}`. For example, load a CSV with headers `Tea,SKU`, use `{Tea}` for the name and `{SKU}` for the symbol. Select **Record** to preview rows. **Clear CSV** returns to repeated copies.

Choose rectangle or rounded trim for a consistent cut across records. **Arrange sheet** checks every row before output. Correct the reported record and layer if a value is missing, a symbol is too dense or an element no longer fits. **Export all pages PDF** prints the whole batch. The last page centres only the remaining labels. **Cut sheet** selects one page at a time. Load the matching print and measure the marks again for each sheet.

## Label Designer in 3.9

Open **Design → Label Designer** to make numbered or CSV-driven sheets. Pick QR, Code 128 B or EAN-13. Each label includes a heading, a symbol and its readable value. Twelve-digit EAN input gets a check digit automatically. Check any retail requirements separately.

![Label Designer](docs/labels.png)

1. Set label width and height, the sheet size (A4, A3 or custom), equal outer margins and a shared horizontal and vertical gap. Labels start at the top left and run across each row. Wheel to zoom, drag to pan, and use **Sheet** to review later pages.
2. **Numbered** uses Count, First, Step and Digits. Use the **Field** menu beside either line to insert `{number}` or a CSV column. **Import CSV** accepts UTF-8 with unique headers, up to 2 MB, 64 columns and 500 records. One record creates one label. For example, use `{Product}` as the heading and `{SKU}-{number}` as the value for this file.

```csv
Product,SKU
Jasmine Tea,TEA-01
Earl Grey,TEA-02
```

3. **Save template** stores layout settings and field patterns locally. CSV rows are excluded. Reimport the matching CSV when reusing the template. Resolve errors before exporting. Label QR content is limited to 512 UTF-8 bytes. Keep visible text on one line.
4. **Export PDF + SVG set** creates a new subfolder with a multipage vector PDF and separate print and cut SVGs for each sheet. Crop marks are optional and appear only in print artwork. Dashed preview outlines never print. Print at 100% on the specified paper and scan a sample.
5. **Open cuts in new tab** sends just the current sheet’s rectangular outlines to the editor. Check the placement against the printed sheet before cutting. Crop marks are for manual alignment and do not register a cutter automatically.

## QR Code and Barcode Studio in 3.8

Open **Design → QR Code and Barcode Studio**. Generation is offline. Enter text, an HTTP(S) website, a phone number, an email address or Wi-Fi credentials. Choose the QR correction level. Higher correction can increase the number of modules. A Wi-Fi code reveals the credentials to anyone who scans it, including in saved vector artwork.

![QR preview](docs/qr.png)

- **Code 128 B** accepts 1–128 printable ASCII characters. **EAN-13** calculates the last digit for 12 digits or validates all 13 digits. The preview shows the number. Output contains bars only. Retail labels may require additional human-readable text and verification.
- **Overall width** includes the left and right quiet zones. QR uses four modules on all sides, Code 128 uses ten on each side and EAN-13 uses eleven on the left and seven on the right. QR height equals width. Barcode height is adjustable separately.
- **Cut warning below** is a configurable minimum module size, initially 0.5 mm. Insertion is disabled below 0.1 mm. Adjust for your material, blade and weeding requirements. Warnings do not certify scan quality.
- **Save SVG**, **Save PDF** and **Print** preserve the quiet zones. Print centres the symbol at actual size and rejects oversized jobs. **Insert vectors** adds black paths only, with the symbol origin 10 mm from the sheet edges. Keep surrounding artwork clear. Resizing and tight artwork cropping can change the size or lose the margins. Use a light background and scan a test at final size.

![Barcode preview](docs/barcode.png)

## Photo Halftone Designer in 3.7

Open **Design → Photo Halftone** or choose **Halftone** in the Trace workspace. Open a photograph or paste a bitmap with Ctrl+V. The image is processed locally. The project saves only the resulting vector artwork.

![Halftone preview](docs/halftone.png)

1. Set the image width in millimetres. Height follows the image proportions. **Dot pitch** is the distance between centres. Reduce it for more detail. Choose circles, squares or diamonds.
2. Set the smallest cuttable dot and largest desired dot. The effective maximum is capped at pitch minus the minimum gap and a 0.025 mm plotter rounding allowance. Size means diameter for circles, side for squares and diagonal for diamonds. Smaller dots are omitted.
3. Adjust brightness and contrast. Darker tones produce larger dots. Invert for a light pattern on dark vinyl. Fully transparent areas stay clear. Use **Show original** to compare, the wheel to zoom and drag to pan.
4. **Insert dots** creates a single vector object with the image origin 10 mm from the top and left edges. Empty margins do not create a cut border. Check the material size and test small details on scrap. For a stencil or perforated panel, the dots mark openings. Choose a gap strong enough for the material.

Limits are 1,800 pixels on the longer side for sampling, 50,000 grid cells, 10,000 dots and 500,000 flattened points. Copies and cutter compensation can increase the final point count. Review the actual job in cut preview.

## Rhinestone Designer in 3.6

Select one path or single-layer text object and open **Design → Rhinestones**. The original is hidden when you create the template. Document Undo restores it.

![Honeycomb star](docs/honeycomb.png)

- **Contour** follows open or closed paths. **Rectangular fill** and **Honeycomb fill** place holes inside closed shapes and leave internal cutouts clear.
- Choose SS6, SS8, SS10, SS12, SS16, SS20, SS30, SS34, SS40 or Custom. The preset hole diameters are starting points. Test the actual stones and template material on scrap. Edge gap is the minimum distance between hole edges in the drawing.
- Click to add. Right-click or use **Remove stone** to delete. A red cursor marks a collision or an invalid fill position. In Contour mode you can add stones off the guide. Use the wheel to zoom and **Fit** to see the full template.
- Undo and Redo cover 50 manual edits. Changing pattern, diameter or spacing regenerates the layout and clears manual edits.
- The count includes a separate purchase estimate rounded up for spares and full packs of 144. Blank size uses the outermost hole edges plus the selected margin on all four sides, rounded up to 0.1 mm. The margin does not add a cut border. Estimates cover one template.
- Output is limited to 5,000 holes. Check sheet placement and plotter resolution in cut preview before cutting.

## Stencil Maker in 3.5

Select single-layer lettering or unlocked, closed shapes of the same colour. Choose **Path → Stencil Maker**. Ungroup artwork first. For multi-layer signs or lettering, use **To paths** and select the layer you want to cut.

![Floating islands in lettering](docs/islands.png)

1. Dark areas are cutouts. Coral areas are loose material, such as the centres of O and B. Choose the **Width** of the material to leave in place. The 2 mm default is a starting point. Allow for material strength and the width of the actual cut.
2. Choose **Horizontal**, **Vertical** or **Angled** and press **Auto bridge**. Positive angles run clockwise on the sheet. Changing direction affects new bridges. Clear existing bridges before regenerating them in another direction.
3. Drag across a stroke to add another bridge. Drag its square centre to move it or a round endpoint to adjust its length and angle. Select a handle and press Delete to remove the bridge. Width affects all bridges. Undo and Redo cover the last 50 bridge edits.
4. Use **Clean preview** to hide markers. Apply is disabled while islands remain, when a cutout disappears completely, or if the nominal 0.025 mm plotter grid closes an opening. Check narrow strokes and corners visually, especially when increasing the width.
5. **Apply stencil** replaces the selection with one vector object in the same colour. Curves become straight segments. Document Undo restores the originals, including editable text. Check the cut preview and test on scrap. For laser software, export the selected artwork as SVG or DXF and set kerf, speed and power in the laser controller.

![Retained stencil bridges](docs/stencil.png)

The tool supports up to 24,000 flattened input points and 256 bridges. Automatic placement looks for short connections along the chosen direction. Use manual placement for unusual shapes or extra reinforcement.

## Smart Cut in 3.4

Open **Preview and cut** or use **Simulate and review** in Cutting Console. Red lines show repeated artwork edges on the artwork grid (0.025 mm). The scan includes reversed, partial and shared segments across all copies of the active cut job. Choose one vinyl colour per pass for separate sheets.

![Shared cut warning](docs/smart.png)

1. Review the red edges. **Cut shared edges once** keeps the first occurrence of each segment and lifts the blade over subsequent overlaps. It may open a contour or split a path. Leave it off for intentional retracing. Software blade offset and overcut disable removal. Weeding lines and boxes are excluded.
2. Choose **Reduce travel** to try a shorter order for up to 2,000 paths. It preserves the original order of overlapping artwork bounds and keeps finishing cuts at the end. Toggling edge removal resets ordering.
3. Check the comparison and play the simulation. Estimates use cut and travel distances divided by the displayed rates plus one lift cycle per path per pass and the displayed turn allowance. The starting values of 100 mm/s, 300 mm/s and 150 ms are assumptions. Adjust them for your machine. These fields do not set cutter speed. Acceleration and communication delays are excluded.
4. Export, queue or send from this preview to use the reviewed sequence. Source artwork stays unchanged. Equally shaped duplicate contours are already removed before the comparison. Each requested material pass still runs.

![Optimised cut](docs/smart-after.png)

## Shape Builder in 3.3

Select closed, unlocked, ungrouped vector shapes and open **Path → Shape Builder**. Convert lettering and signs to paths first. Each overlap starts with the topmost vinyl colour. Hover to highlight a region. Empty enclosed gaps have diagonal hatching.

![Shape Builder](docs/builder.png)

- **Merge regions** — Drag through filled regions to unite them in the first region’s colour. Merged shapes occupy the highest participating layer.
- **Delete regions** — Click or drag to remove selected areas.
- **Create / recolour** — Fill a gap or recolour regions using the current vinyl. Choose your colour before opening the dialog.
- **Keep only** — Click an intersection or drag across several regions to isolate them. Empty regions become shapes in the current colour.
- **Apply regions** replaces the selected objects. Applying directly splits them into visible pieces and removes hidden overlaps. Local Undo and Redo cover 40 gestures. Cancel discards the preview. Document Undo restores the original objects.

The tool converts curves to line segments. Check fine details and shared edges in cut preview. Merge adjacent same-colour regions to avoid cutting a shared boundary twice. Limits are 24 objects, 4,000 input elements and 512 regions.

## Bézier pen in 3.2

Choose **Pen**. Click for a corner or drag from a new anchor to set the direction and length of its handles. The dashed line previews the next segment. A dragged anchor has mirrored handles so the curve passes smoothly through it.

![Bézier pen](docs/pen.png)

- **Continue a stroke** by selecting one unlocked, ungrouped, open vector path before opening Pen. Choose **Continue from start** or **Continue from end** before adding points. Starting from the first anchor reverses the path direction. **New path** keeps the original untouched.
- **Snap endpoints** uses a nine-pixel radius around visible open endpoints. Snapping aligns points without merging objects. Hold Alt to bypass proximity snapping or Shift to constrain a segment or handle to 45° increments. Endpoint snaps take priority over angle constraints.
- **Close** by clicking the first anchor or pressing C. Backspace reopens a closed contour or removes the newest anchor. Original segments are protected.
- **Finish path** or Enter applies one document edit. Escape cancels. Wheel to zoom and use Fit to see the sheet again. For explicit control-point placement choose **Path → Three-click pen**.

## Node editing in 3.1

Select one vector object and open **Nodes**. The limit is 3,000 path elements including control handles.

- **Select** teal squares with Shift-click or drag a box from empty space. Shift adds a box to the selection. Click empty space to clear. Blue squares move together with the red active anchor. Orange circles are individual Bézier handles.
- **Position** the red point with X and Y in millimetres, then choose **Set position**. The other selected anchors move by the same distance. After a box selection, the first selected anchor in path order is active.
- **Bend** a curve by dragging its stroke. Dragging a straight segment creates a cubic curve. Endpoints stay fixed. Handle modes apply when editing orange handles. Use **Fit** to bring off-screen points back into view.
- **Close path** connects the endpoints of one open contour. **Break path** immediately finishes the edit and creates two objects at an interior anchor. To join separate open paths of the same colour, select both in the main window and use **Path → Join nearest endpoints** (Ctrl+Shift+J).
- **Undo** (Ctrl+Z) and **Redo** (Ctrl+Shift+Z) step through up to 80 local changes. **Cancel** discards the session. **OK** applies the geometry as one document edit.

## Workspaces in 3.0

Choose **Design**, **Trace** or **Cut** in the top toolbar or the **View → Workspace** menu. Switching workspaces keeps the current document, selection and undo history. It never sends a job.

![Design workspace](docs/design30.png)

| Workspace | Shortcut | Main controls |
|---|---|---|
| Design | Ctrl+Alt+1 | Edit dimensions and transforms, insert symbols, open Text Studio or draw precise geometry. |
| Trace | Ctrl+Alt+2 | Import artwork, trace a clipboard bitmap, clean vectors, edit nodes and export. |
| Cut | Ctrl+Alt+3 | Set copies and spacing, separate colours, optimize vinyl, preview jobs and open Cutting Manager. |

- **Selection bar** — The bar above the rulers shows sheet or selected artwork dimensions in mm. Its actions change for paths, editable text and signs, groups and multiple objects.
- **Layers** — Search names or hex colours. The checkboxes control visibility and cut inclusion. Ctrl-click to select more than one object. Select a row to rename it, lock or unlock it, or move it to the front or back. Stacking and locking apply to the entire group. Search only filters the list.
- **Layouts** — Drag dock titles to move or float panels. Use **Toolbars** to bring back hidden panels. **Reset layout** restores the current workspace. Each workspace remembers its layout independently. **View → Dark theme** changes the main editor and welcome screen. The material stays white.
- **Welcome** — Select **OMEGA / 10.4.0** or **View → Welcome** to start a project, open recent work, import an image, browse the project library or open Cutting Manager. Clear **Show at startup** to go straight to the canvas. The splash preference is separate.

![Cut workspace in dark mode](docs/cut30.png)

[Trace workspace](docs/trace30.png) · [Welcome screen](docs/welcome30.png)

## Shape and symbol library in 2.9

Open **Design → Shape and symbol library** with **Ctrl+Alt+B**. The floating window stays open while you work. The ten quick shapes remain available under **Design → Shapes and symbols**.

![Shape and symbol library](docs/symbols.png)

- **Browse** — Search names and categories across 46 designs. Select **Favourite** to pin an item in **Favourites**. The signs and safety category contains general artwork. It has no regulatory certification.
- **Customize** — Choose **Star** or **Polygon** to set 3–64 points or sides. For a star, adjust the inner radius as a percentage of the outer radius. **Long side** sets the size before rotation. The preview reports the final bounding dimensions. Built-in symbols use the current vinyl colour.
- **Insert** — Drag a thumbnail onto the sheet to place its centre. Double-click or choose **Insert** to use the centre of the current view. Placement shifts inward at sheet edges. Oversized designs must be reduced first. Undo removes the whole insertion.
- **My artwork** — Select visible objects on the canvas and choose **Save selection**. The library saves a vector copy with relative positions, colours and centreline flags. Editable text and signs become paths in the saved copy. Multiple paths return as one group. Deleting a saved copy leaves inserted artwork and source projects intact.
- **Storage** — Back up symbols.ini in the local application data folder with the app closed. Each saved selection can contain up to 500 paths and 100,000 path elements. Check cut lines before sending personal artwork, especially open strokes and fine details.

## Text Studio in 2.8

Open **Text** with **Ctrl+T**. Double-click existing live lettering to edit it. Select a continuous path first to use it as a guide. Choose **Browse fonts** to compare your wording and manage favourites.

![Text Studio with one raised and rotated glyph and four vinyl layers](docs/text-studio.png)

1. Set the wording, font, direction, tracking and pair spacing first. Choose a baseline such as **Arch up**, **Full circle** or **Selected path**. Check the preview for missing or substituted glyphs.
2. Select an outline in the glyph strip. **Across** and **Down** move that glyph in millimetres before horizontal stretching and bending. Negative Down raises it. Rotate and scale around its centre. The neighbouring advances stay fixed. An underline marks an edited glyph. Use **Reset selected** or **Reset all** to remove edits.
3. The strip shows rendered glyphs in font engine order. A ligature can represent several letters and a combining mark can have its own entry. Spaces have no outline. Edits follow strip positions. Review them after changing the font or wording.
4. Enable **Weld overlapping letters** to remove interior seams in the face automatically as you edit. **Cut lines** reveals contours without fills. Welding can flatten Bézier curves. Keep a copy before converting to paths.
5. Scroll to **Vinyl layers**. Set an outline, an additional outer width and shadow offsets. Use different colours for separate vinyl passes. Generated backing loops smaller than one 0.025 mm device step are discarded. Preview each colour before sending. Use grouped copies for registered layers.
6. **OK** retains the lettering as one editable object. Projects with glyph edits, welding or an outer outline require v2.8 or newer. Presets save welding and outline settings. Glyph edits belong to the artwork and are excluded from presets.

## Bitmap vectorization in 2.7

Open **Import / Trace** with **Ctrl+I** and select a bitmap. Choose **Auto logo** for flat-colour artwork. It starts with five colours, removes similar background pixels connected to the image edges, keeps enclosed white details and filters islands smaller than six pixels. Review fine details at the final image width before cutting.

![Tracing a five-colour sailboat for vinyl separation](docs/separations.png)

1. In **Separate colours**, choose a detected **Source** swatch below the preview. The pixel count measures the classified image before island filtering. **Vinyl** assigns an output colour. Choose **Custom** to match a roll or **Exclude** to omit the source. A star marks a changed colour.
2. Assign touching source colours to the same vinyl to eliminate the dividing cut. The tracer combines pixels before generating contours. **Reset inks** restores all original assignments. Assignments match exact detected RGB values, so review them after changing the background or colour count. They stay local to this image and are excluded from saved presets.
3. Switch **All vinyl passes** to one colour to inspect it. **Insert vectors** keeps every assigned pass. Use **Exclude** to leave a colour out of the artwork. Each inserted colour keeps its original position. Undo removes the entire insertion.
4. Use **Cut lines** and **Overlay on source** to check holes, islands and alignment. **Node tolerance** shows a millimetre equivalent at the selected width. **Round gentle turns** optionally adds Bézier curves to softened bends. The tolerance applies to individual simplification and rounding steps. Smoothing and successive operations can shift an edge further. For exact matching seams, set smoothing and tolerance to zero and leave rounding off.
5. Inspect **Preview and cut** for each vinyl colour. Separate passes may share a boundary. Cutting all colours together can trace those edges twice.

## Cutting Manager in 2.6

Open **Studio → Cutting Manager** with **Ctrl+Alt+J** or use **Cutting Manager** beside **Cutting Console**. The local transfer queue is separate from the Production ledger. Sending a job does not mark an order complete or deduct vinyl.

![Cutting Manager with example jobs](docs/cutting-manager.png)

1. In **Preview and cut**, review the paths, order and passes. Choose **Add to cutter queue** and give the job a name. The manager saves the prepared HP-GL, dimensions, pass count and cutter profile. Editing the artwork later leaves that snapshot unchanged. **Send job** also records normal direct transfers. Calibration and test patterns bypass the queue.
2. Select a ready job to inspect the stored commands. **Move to front** gives it priority. **Cancel job** removes it from the ready list and preserves the record. The manager never starts the next job automatically.
3. Choose the saved connection or another profile with matching scale, blade offset, overcut, speed and force. Create profiles in **Cutter profiles**. To change tool settings, prepare a new job from the artwork. Each send requires a separate confirmation. Verify the machine, loaded media, blade clearance and origin.
4. Progress measures serial bytes written. **Pause sending** holds new blocks and suspends the stall timer. **Resume sending** continues the same connection. **Stop sending** cancels further output. Buffered motion can continue after pausing or stopping. **Use the cutter's hardware stop to halt motion.** A Sent record confirms software transfer only.
5. Check **Needs inspection** after a disconnect or interrupted session. Inspect the cutter, clear any buffered job according to its manual and reset the origin on fresh material. **Queue re-cut** creates a separate ready job from the complete saved plot. It starts from the beginning after confirmation. There is no automatic retry or mid-path recovery.
6. The header counts ready, scheduled, sent and uninspected problem jobs for the selected cutter. History and plot data remain in transfers.sqlite under local application data. The Production database backup does not include this file. Close the app before copying it.

## Contour nesting and offcuts in 2.5

Open **Production → Optimize / tile** and choose **Contour nesting**. Use separate objects that can move independently. Choose **Grouped copies** instead for registered layers, loose lettering or separate cutouts that need to stay together.

![Eight interlocked pieces on a saved offcut](docs/nesting.png)

1. Set **Copies**, **Edge margin** and **Spacing** in millimetres. Allow quarter turns to try 0°, 90°, 180° and 270°. Disable rotation for directional material. A piece can fit inside another object's hole, so check the weeding order.
2. To use leftover vinyl, choose **Save offcut**, name the material and enter the measured usable rectangular width and length. The suggested length uses the unused tail of a single panel when available. Leave room for rollers and loading. Saved pieces are available locally under **Stock**. A job must fit one saved piece within the configured cutter width. Choose **Current material** to resume roll planning.
3. Review the panel and colour. Estimated fill samples the filled artwork on the selected pass, excluding centrelines. Stock area and costing use the selected width and feed length. Savings compare total feed for the full layout against rectangular nesting with the same settings. In the example above, eight pieces use 184.3 mm instead of 279 mm.
4. Preview or export the PLT set. The original vector geometry is preserved through placement. Normal weed settings apply. After cutting, **Remove** the consumed offcut from the library and save any measured remainder separately. Preview and export leave the stock list unchanged.

Contour mode supports up to 200 pieces including copies. A conservative grid tests occupied space, reserving clearance around each shape. Open paths and centrelines reserve their rectangles. The optimizer keeps the row layout when the contour search reaches its work limit or fails to improve feed or sheet count without worsening the other. Check the preview and allow for blade offset, calibration and weeding when choosing spacing.

## Vector cleanup in 2.4

Open **Path → Vector cleanup** with **Ctrl+Alt+V**. Select paths to limit the operation. With nothing selected, cleanup uses all visible, unlocked vector paths. Editable lettering and signs are skipped. To clean those designs, duplicate one and use **To paths** on the copy first.

![Vector cleanup with synchronized before and after previews](docs/cleanup.png)

- **Inspect** — Drag or zoom either pane to see the same area in both. Orange circles mark open endpoints, red crosses mark self-intersections and green rings locate proposed repairs in the original. Turn on **Show nodes** to inspect the geometry.
- **Gaps** — Close short gaps in contours or join nearby ends of separate single-contour paths. Joins require matching colour, group, fill rule and stroke type. Ambiguous junctions stay open for manual repair. Disable these options for deliberate openings.
- **Duplicates** — Keep the topmost matching object. Reversed paths and closed contours with a different start vertex can match. Compound objects are compared as a whole. Partial overlaps and differently segmented curves are outside this check.
- **Small objects** — Enable this to remove whole objects whose longest bounding-box side falls below the threshold. This keeps small holes in larger objects intact. Cleanup also strips isolated move points from processed paths.
- **Nodes and curves** — Reduce nodes on polylines using a maximum chord deviation in millimetres. Smoothing converts gentle bends to cubic curves. Existing Bézier contours retain their original controls. **Protect centrelines** excludes centreline objects from edits.
- **Apply** — The editor records the cleanup as one undo step. Review the Cutting Console before sending. Self-intersection detection checks nonadjacent segments of individual contours using flattened curves. It does not resolve intersections or detect collinear overlaps. A warning appears if the scan limit is reached.

**Path → Quick prepare for cutting** uses a 0.2 mm gap, a 0.025 mm reduction tolerance, duplicate removal and centreline protection. Smoothing and small-object removal stay off. Ambiguous joins or unresolved crossings open the preview for review.

## Precision drawing in 2.3

Open **Design → Precision drawing** with **Ctrl+Alt+D**. Choose millimetres, centimetres or inches. **Apply** saves the drawing and unit choice in the project. The workspace rulers and pointer readout use that unit. Cutter settings, grid spacing and the main properties panel remain in millimetres.

![Precision drawing with aligned dimensions](docs/precision.png)

- **Measure** — Choose aligned, horizontal or vertical distance. Set a signed offset for the dimension line and click two points. For an angle, click the vertex first, then one point on each ray. Angles show the smaller angle in degrees. Right-click cancels an unfinished measurement. Select a dimension in the list to highlight or remove it.
- **Snap** — The precision canvas snaps to path nodes, straight segment midpoints, centres and alignment guides. Hold Alt to bypass. Use the wheel to zoom, Ctrl and drag to pan and **Fit drawing** to see the sheet again. Moving artwork in the main workspace also shows temporary alignment guides.
- **Construct** — Choose Exact line or Exact arc. Click to set the start point or arc centre, or type X and Y from the top left. Positive Y runs down the page. Angles start at the right and increase anticlockwise. Enter length and direction, or radius, start and signed sweep. **Add path** adds a real plot path to the preview.
- **Corners** — Select one straight-sided closed polygon in the workspace before opening the tool. Enter a fillet radius or chamfer setback. **Update corners** rebuilds every corner from the original selection. Reduce the value if adjacent corners overlap.
- **Print** — **Dimensioned PDF** saves a landscape A4 drawing from the current preview. The page is scaled to fit. Use the printed values for fabrication. [View an example](docs/dimensioned.pdf).

Dimensions are fixed reference annotations. They stay at the measured positions when artwork changes. Remeasure after moving or resizing artwork. These annotations are excluded from cutter jobs and standard artwork exports. Projects with annotations or non-default ruler units require version 2.3 or newer.

## Multi-colour production in 2.2

Use **Cutting → Multi-colour production** or **Ctrl+Alt+M** to prepare aligned vinyl passes from visible, closed artwork. Hide open or centreline paths first. The dialog uses the current sheet dimensions, copies, gap, mirror and cutter settings. It positions the job from a common lower-left origin and leaves the editor artwork unchanged.

![Multi-colour production and application order](docs/multi-colour.png)

1. Read the **application order** from top to bottom, starting with the base vinyl. Matching colours are combined where the stacking order permits. One colour can appear in separate steps when it crosses other layers. Use **Earlier** and **Later** to change the order. Review the assembled design after making changes.
2. Switch the preview between all layers, the result through the selected step, the selected pass alone and a view with other colours faded. The purple dashed rectangle shows the selected weed box. Set its margin separately for each pass. Each box surrounds all copies in that pass.
3. **Full backing** keeps the material under upper colours. **Knockout** removes covered areas. Set overlap to zero for flush edges or increase it to keep a narrow strip beneath the upper vinyl. Inspect fine detail and test on scrap. Fully covered passes with no remaining geometry are skipped. The preview and CSV report contours that collapse on the 0.025 mm device grid. If every contour of a remaining pass collapses, export is blocked.
4. Choose three squares or diamonds for manual alignment. They cut outside the weed boxes in the same positions on every roll. Keep the marks when weeding and transfer them with the artwork. Align the marks on each layer, then remove them after assembly. Choose **None** to omit marks.
5. **Preview pass** opens the cutting simulator for the selected step. **Export PLT set** writes numbered HP-GL files and **application-order.csv** in a new folder. Process them in order with the same cutter origin. Batch export never sends a job to the cutter.

Feed is measured from the common origin. Area estimates use full roll width times feed, including margins and marks. Shared marks normally require equal feed on each roll. The estimates exclude loading waste. Production settings in this dialog last until it closes.

## Sign designer in 2.1

Choose **Design → New sign** to start lettering. **Ctrl+Alt+S** opens the sign designer for a selected closed vector shape or editable sign. With nothing selected it creates a new sign. For existing lettering from the Text tool, duplicate it first if you need the original, then use **To paths** and select one closed layer.

![Interactive sign designer with layered outlines and a double frame](docs/sign-designer.png)

1. Choose Shopfront, Vehicle lettering, Race number, Heritage plaque or Oval badge. The templates apply effect settings to your text or path. For a text sign, enter the wording, typeface and size.
2. Drag the four blue corner handles for perspective. Drag the orange circles for envelope bends or enter percentages on **Shape**. Extreme settings that would fold the artwork over itself are rejected. **Reset distortion** restores a straight rectangular envelope.
3. Use the two outline widths and the corner join to build backing layers. Extrusion X and Y sweep the outline into a solid vector backing for a 3D appearance. Set both to zero to disable extrusion.
4. **Inline / frame** adds a narrow band inside the lettering and an optional rounded, double rail, clipped or oval border. Set inline width to zero to switch it off. Narrow details can disappear at larger insets. Check letter counters and bridges.
5. Choose a colour for each layer on **Vinyl**. **Apply sign** keeps the whole design together. Double-click to revise the settings. The palette on the main canvas changes the face colour.
6. Use the Cutting Console to preview and cut each colour separately. The backings are full shapes beneath the face. Cutting all colours on one piece of vinyl can produce unwanted cuts. Use **To paths** to split the result into ordinary paths for individual editing.

Projects containing editable signs require version 2.1 or later. They store both the settings and finished geometry. The saved paths can be displayed and cut without the original font. Editing the wording or font can change the geometry. Effect dimensions are in the sign's original coordinate system, before any canvas scaling or rotation. The designer accepts up to 256 text characters or 6,000 source path elements, with further limits on the generated geometry.

## Cutting Console in 2.0

Open **Cutting → Plotter Control Centre** with **Ctrl+Alt+C**. Select a vinyl colour or all visible colours. You can check artwork, simulate motion and export HP-GL with the cutter disconnected.

![Cutting Console and artwork preflight](docs/cutting-centre.png)

### Connect and check the cutter

Use **Connection wizard** to select the COM port and match the baud rate and flow control on the cutter. The wizard uses 8N1. Refresh scans for serial devices. Install the Windows driver if a USB serial adapter is missing. Put the cutter in a safe state before checking access. Opening the port can toggle control lines. **Check port access** opens and closes the port without sending commands. Finish saves the verified port settings to the current cutter profile. A successful check does not establish the cutter language, baud agreement or mechanical readiness. Test on scrap before running artwork.

### Prepare the blade and material

- **Material presets** offers starting settings for adhesive vinyl, heat transfer film, stencil film and cardstock. They use device speed and force, the active cutter's offset and zero overcut. Cardstock starts at two passes and the films at one. Review all settings and choose a name before saving. Check the mirror option separately for heat transfer work.
- **Blade offset calibration** previews a square and triangle, star or small lettering at a trial offset. Each test uses one pass with zero overcut. Use fresh scrap for each trial. Increase offset in 0.05 mm steps for rounded corners or decrease it for hooks. Use zero if the device already compensates. Save offset updates the active material preset, or the active cutter profile when no material override is selected. Travel calibration remains separate.

### Review before sending

Preflight checks the selected artwork with the current copies, compensation and sheet limits. Blocked jobs must be corrected before simulation. Open contours and repeated segments deserve inspection. The engine removes matching contours on the 0.025 mm grid even with reversed direction, changed start vertices on closed loops or extra points along straight sections. Source numbers refer to input contours before copies. Simulation highlights full and partial collinear overlaps in red. Individual crossing points and endpoints in common do not count as duplicate cuts.

**Simulate and review** shows travel, cutting, path and pass numbers, and holder coordinates measured from the lower left. Playback percentage measures route distance. During a serial transfer the monitor shows elapsed time, bytes and average transfer rate. Finishing a transfer only confirms host-side transmission. Check the cutter for physical completion. Stop sending cannot stop buffered motion. Use the machine's stop control.

## Project library in 1.9

Open **Studio → Project library** with **Ctrl+Alt+P**. Search thumbnails by title, customer name or project path. Double-click a design to open an unsaved copy in a new tab.

![Customer artwork in the project library](docs/project-library.png)

- **Projects** automatically records local copies when you open or save a project. Choose a thumbnail and a timestamp, then **Restore copy**. Up to ten versions per full file path are kept, newest first. Consecutive identical saves share one version. When overwriting a file, the editor first backs up the existing contents. A version first encountered during overwrite may have a generic icon.
- **Save template** stores the whole active tab, including guides and media settings. Reuse it from **Templates**. Use Save as to give the new project its own file.
- **Add customer artwork** stores the active tab under a customer name. Choose a name from Production or type a new one. Names are stored as labels and remain independent of later changes in Production.
- **Remove version** and **Remove copy** delete the selected library entry after confirmation. The original project file stays on disk. Clearing Recent projects leaves the library intact.

Each tab with unsaved changes gets a separate local recovery file after committed edits, including undo and redo. After an unexpected exit, choose **Open** at startup to recover those tabs as unsaved copies, **Cancel** to defer, or **Discard** to delete those recovery files. Save recovered copies before closing. Clean tabs, undo history and zoom are excluded. Recovery also recognises the older single recovery file.

Library copies are local and can include customer data. They share the same drive as the application data. For protection against drive failure, close all instances and back up **projects.sqlite** from the user's local application data folder to a secure separate drive. The Production database backup excludes this library. Keep independent copies of important project files.

## Production layout in 1.8

Set the media width and maximum page length in the editor. Open **Studio → Production layout** with **Ctrl+Alt+L**. Choose **Artwork** to repeat the selection as a single piece, including its vinyl colours. With no selection, the whole visible design repeats. For independent objects or tiling oversized artwork, use the existing material optimizer.

![Twelve numbered CSV labels in a rectangular array](docs/production-layout.png)

- **Automatic nesting** packs rectangular footprints into rows, trying quarter turns when enabled. It can reorder labels. It estimates savings against step and repeat. Figures cover one full pass across all pages. Multiply by the number of vinyl colours for separate full passes.
- **Step and repeat** fills as many equal cells across as will fit. **Rectangular array** lets you choose columns and maximum rows per page. Both keep input order and start new pages as needed. The widest and tallest pieces set cell size. Gap controls horizontal spacing and Row gap controls vertical spacing.
- **Circular array** places one ring on the media, starting at the top and moving clockwise. Set the radius to the centres of the pieces. Turn off rotation to keep all pieces upright. The ring must fit one page. Overlapping rectangular footprints, including the gap, are rejected even if the paths might fit more closely.

### Names and serial numbers

For numbered labels, set Pieces on the Layout tab. Under **Label data**, use a pattern like `OMEGA-{number}`. With first 7, increment 3 and three digits, the first two labels read OMEGA-007 and OMEGA-010. The current editor colour supplies the vinyl colour.

For one label per record, import a UTF-8 CSV up to 2 MB with unique column headings. Use up to 500 records and 64 columns. The field `number` is reserved. For example, import this file and set the pattern to `{Name}  {Team}-{number}`.

```csv
Name,Team
Avery,Blue
"Lee, Sam",Gold
```

**Save as** stores a layout template locally with its pattern, font and arrangement settings. Import the matching CSV when reusing the template. The artwork, media size, CSV file path and rows stay out of the template.

Check page and colour before **Preview cut**. **Export PLT set** writes a new folder with the selected pass and a panel manifest. **Open page in new tab** takes all colours on the current page into the editor as grouped outlines, leaving the original project intact. Copies and mirroring are already applied.

## Export artwork in 1.7

Press **Ctrl+E** or use **Studio → Export artwork**. Save an editable project separately. Export uses visible design geometry, including lettering converted to outlines and its vinyl layers. Hidden artwork, rulers, guides, cutter offsets, weed borders, mirror and copy settings are excluded. For cutter-ready HP-GL, continue to use **Preview and cut → Export PLT**.

![Export artwork](docs/export.png)

1. Choose **All visible artwork** or **Selected artwork**. Choose **Artwork bounds** for a close fit or **Whole sheet** to retain page margins. Whole sheet blocks artwork extending outside the media.
2. Set the page width or height in millimetres. Unlock proportions only when intentional stretching is required. **Actual size** resets both dimensions.
3. Check one or more formats. Choose **Composite**, **One per colour**, or **Composite + colours**. Every separation uses the same frame and scale. Select a filename in the list to preview it.
4. The filename template supports **{project}**, **{colour}** (six RGB digits or all), **{index}** (channel number) and **{format}**. The extension is automatic. For example, **{project}-{index}-{colour}** produces **Vinyl-02-087870.svg**. Duplicate filenames and invalid Windows names are blocked.
5. A single export opens Save As. A batch creates a new Omega-export folder inside the directory you select. Cancelling removes the unfinished set. A batch can contain up to 500 files.

| Format | Output |
| --- | --- |
| SVG | Millimetre page with vector paths, cubic curves, compound holes and strokes. |
| DXF | ASCII drawing in millimetres. Y increases upward from the bottom of the page. Cubic curves become polylines. Layer names identify RGB colours. CAD programs can display colours differently. |
| PDF | One RGB vector page with outlined text and no font dependency. Maximum side length is 5,080 mm. |
| EPS | RGB vector paths with integer and high-resolution bounding boxes in points. |
| PNG | Transparent background with resolution metadata, 36–1,200 dpi. Maximum 40 megapixels and 32,000 pixels per side. The preview checkerboard represents transparency. |

Open contours and centreline traces use a 0.2 mm stroke at actual size in SVG, PDF, EPS and PNG. DXF preserves the tool centre paths. Check the scale and colour registration in the destination program, particularly when importing files that automatically trim blank margins.

## Advanced image tracing in 1.6

Press **Ctrl+I** and select a bitmap. Choose **Outline** for vinyl silhouettes or **Centreline** for pen plots and line drawings. Both modes use the source image on the left and a live vector preview on the right. Use the mouse wheel to zoom both panes, **Fit both** to reset and **Overlay on source** to inspect registration. **Cut lines** shows the paths without fills.

![Two-colour centreline preview](docs/centreline.png)

### Selecting the background and vinyl colours

- **Keep** leaves opaque pixels available for tracing. In Separate colours mode, uncheck **Remove near-white** if you need white vinyl.
- **Auto from edges** finds the dominant colour on the image border and removes connected pixels of similar colour. It preserves isolated patches such as a white highlight inside a logo.
- **Auto whole image** removes the detected colour everywhere. Use this to clear paper inside letters. Automatic detection skips predominantly transparent borders.
- **Remove sample** lets you click the source to choose a colour to remove everywhere. Otherwise, clicking the source switches to **Sampled colour** and traces that colour alone. The swatch opens a colour picker. **RGB distance** is the allowed difference from the target in RGB space. Zero means exact matches.
- **Single colour** applies a brightness threshold after background removal. **Separate colours** groups the remaining pixels into up to eight vinyl colours. Use the overlay to check small details before accepting.

### Cleaning up a trace

**Remove islands** discards connected colour patches smaller than the pixel count you enter. **Min. area** filters outline contours and holes. For centrelines, **Min. stroke** filters short runs by the number of skeleton pixels before simplification. Junctions split into separate strokes. Very small marks can disappear during thinning. Inspect open paths before cutting vinyl.

Increase **Smoothing** to soften stair steps and **Node tolerance** to simplify the result. Set **Protect turns** to a smaller angle to preserve more corners through smoothing and simplification. Automatic uses the original long-edge smoothing rule. Use zero smoothing and node tolerance to retain raw trace geometry.

Save frequently used settings with **Save...** and reload them from **Trace presets**. Presets include the sampled colour and processing controls. Image width and the current single-colour ink stay independent. Back up **tracing.ini** with your other settings. Centreline projects require v1.6 or later. Ordinary outline traces retain the earlier project format.

## Typography in 1.5

Open **Text** with Ctrl+T. Choose **Browse fonts** to compare your wording in installed scalable fonts. Search for a family, mark favourites or review the last twelve fonts used in accepted lettering. The sample field is for comparison only. Double-click a row to select its font.

![Font browser](docs/fonts.png)

- **Spacing** — Tracking adjusts letter spacing. Word spacing changes spaces, and Width stretches the final lettering horizontally. Toggle Font kerning to use the font’s own spacing rules. To adjust one pair, enter two Latin letters or digits, such as AV, and change Pair adjustment in millimetres. This applies to every matching pair and is case-sensitive. Set the adjustment to zero to remove it.
- **Multilingual text** — Use Automatic direction for ordinary text or choose the reading direction explicitly for mixed scripts. The preview lists substitute fonts when Qt uses fallback. Use zero tracking for joined scripts and check the vector preview for missing shapes. The bundled Meetei Mayek font remains available.
- **Vertical stack** — Stacks upright character clusters in a single column and keeps combining marks together. Line spacing sets the vertical step. Use this for signs made of independent characters. Joined scripts and traditional vertical typesetting may require different shaping.
- **Circular and distorted lettering** — Full circle fits the shaped text around the circle. Change the start angle to rotate it. Taper changes character height progressively across the design. Try positive and negative distortion levels to switch the wider end.
- **Text along a guide** — Select a continuous path and choose **Design → Text along path**. Drag along the preview guide or use the position slider to set the starting point within the available space. The orange dot marks the start. Choose **Use alignment** to return to left, centre or right alignment. Reverse guide changes the travel direction. Path offset moves the lettering perpendicular to the guide in millimetres. Inspect bends and tight corners before cutting.

![Interactive path position](docs/path-type.png)

Use **Save...** above the type controls to save a named style. **Apply** keeps the current text, face colour and guide. Presets include the font, spacing, layout, outline, shadow and their effect colours. Select a guide first when using a Selected path preset. Fonts are not embedded. Back up typography.ini separately to keep presets, favourites and recent font names.

The editor reads older projects. Projects using the new typography settings require v1.5 or later. Keep a separate copy when sharing with older installations.

## Vector editing in 1.4

**On the canvas** select artwork and drag a square corner to resize from the opposite corner. Drag the round green handle above the selection to rotate around its centre. Hold Shift for proportional scaling or 15-degree rotation steps. Escape cancels a handle drag. These handles also work on editable lettering and groups.

**Nodes** opens a single vector object. Zoom with the wheel. Drag a teal anchor to move its attached handles or drag an orange handle to reshape a curve. Choose a mode for the current edit before dragging. Corner moves handles independently. Smooth aligns the opposite handle while preserving its length. Symmetrical matches both lengths. The last two modes require a curve on each side of the anchor. Use Line to cubic on adjacent straight segments first. The resulting geometry is saved with the project.

![Node editor](docs/nodes.png)

### Path menu

| Command | How to use it |
| --- | --- |
| Freehand | Drag one stroke. Adjust tolerance in mm and smoothing from 0 to 3, then optionally close it. A new stroke replaces the preview. |
| Nodes and break | Select an internal teal node on a single contour and choose Break path to create two separate objects immediately. Use Split segment first to add an anchor at a midpoint. |
| Join nearest endpoints | Select two ungrouped, open, single-contour objects of the same colour. The nearest ends connect with a straight segment if there is a gap. |
| Reduce nodes | Preview the element counts on one path. Higher tolerance removes more detail. Reduction can flatten curves to straight segments. Check tight corners and holes. |
| Knife | Drag through one closed object. The cut extends in both directions, leaving the specified gap between two independent pieces. Default gap is 0.2 mm. |
| Eraser | Draw one or more strokes on a closed shape. Diameter applies to every stroke. Clear strokes resets the preview. |
| Offset | Select one or more paths. Choose round, bevel or mitre joins, adjust the mitre limit and optionally keep the original. Positive distances expand closed shapes or create an outline around open lines. Negative values inset closed shapes. |

![Knife preview](docs/knife.png)

Convert editable lettering with **To paths** before editing individual contours. Check the cut preview after editing. An open line can look filled on the canvas. Zoom in on small gaps and verify scale with a pen before cutting.

## Workspace in 1.3

- **New**, the plus button and **Open** create tabs. Ctrl+Tab moves to the next project and Ctrl+W closes the current one. Opening a file that is already loaded selects its tab. A star indicates unsaved changes. Ctrl+S opens Save As. Each tab keeps its own artwork, guides, zoom, selection and undo history. Cutter and material settings are shared.
- Save each project to its own file. Each modified tab has its own recovery copy until saved or discarded. You will be prompted about unsaved changes when closing.
- **Studio → Recent projects** lists the last eight opened or saved files with thumbnails. **Clear recent list** removes paths and thumbnails from interface.ini without changing your project files.
- Drag **Design properties**, **Layers** or **Navigator** by their title bars to reposition or float them. Use **Toolbars** to reopen a panel or reset the layout. Click or drag in Navigator to centre the canvas. Use the zoom buttons or **Fit**. At 100%, one design millimetre corresponds to one screen pixel.
- **View → Dark theme** changes the editor surround while keeping the design sheet white. Press F11 to enter or leave full screen.
- **View → Customise shortcuts** lists assigned commands. Select the key field and enter a new shortcut. Backspace clears it. Resolve conflicts before saving, or choose **Restore Defaults**. The Help reference lists factory bindings.

## Advanced cutting in 1.2

1. Choose **Cutting → Material presets**. Enter a name to save speed, pressure, offset, overcut and passes. Selecting a saved name loads its values. Saving under the same name updates it. Choose **Use cutter defaults** to clear the override. Presets are stored in materials.ini. The active override lasts until you restart, clear it or accept a cutter profile edit. Calibration and connection settings stay with the cutter.
2. For a weed box around each copy, enable the **3 mm weed border**. **Cutting → Automatic weed lines** enables the border and adds horizontal and vertical separators across clear gaps between complete contour bounds. It skips narrow gaps and cannot split a continuous outline. Inspect purple lines before sending. The automatic line switch is session-only and turns off when you disable the border.
3. Open **Preview and cut**. Select a path in the list to highlight it. Move it up or down, or choose **Reduce travel** for jobs with up to 2,000 paths. Automatic ordering tries nearby start points while preserving the original order of overlapping artwork bounds. It moves weed paths to the end and applies only a shorter route. Manual moves keep overlapping artwork and finishing cuts in sequence. Check that inner contours cut first. **Reset order** restores the original sequence.
4. Set one to eight passes per path. Each contour, including any weed path, repeats before the next starts. The 500,000-point limit covers all passes. Repeated cutting can damage the backing. Start with one pass on scrap. Test patterns run once except for explicit multi-pass calibration trials.
5. Use **Play** or drag the slider to inspect motion. Playback speed changes the animation only. Dashed paths show raised-tool travel. Distances use commanded tool positions. Sheet area outside the nominal copy rectangles estimates unused material. Internal gaps, holes and weed margins count as used. All visible colours share the same copy bounds.
6. **Export PLT**, **Cost / queue** and **Send job** use the current preview sequence and passes. These edits apply only to this preview. Batch panel export uses the original sequence and active material pass count. Before sending, confirm the profile, pass count, origin and travel. Use the cutter's hardware stop if necessary.

![Cut sequence and simulator](docs/sequence.png)

### Calibrate cutter travel

Choose **Cutting → Calibrate cutter**. Fit a pen. Choose 100, 250, 500 or 1000 mm of travel. Load scrap at least 120 mm wide with 20 mm extra feed. Preview the uncorrected reference rectangle. Check the device defaults before exporting or sending. Measure the horizontal and vertical dimensions between pen-line centres. Enter the measurements in millimetres and review the scale factors before finishing. Each axis uses nominal length divided by measured length. Enter the nominal dimensions to reset. Measurements outside 91–111% of nominal require checking the device units and mechanics first.

The saved factors scale coordinates from the lower-left origin before blade compensation. Corrected jobs that exceed the sheet are blocked. Verify with a normal 100 mm rectangle on scrap before production. The wizard reference itself always bypasses correction.

## Design tools in 1.1

- **Design → Shapes and symbols** inserts one of ten vector designs. Set its dimensions and position in the inspector.
- **Nodes** opens a vector path for editing. Pick the end of a straight segment and choose **Line to cubic**. Drag an orange handle to its new position. **Split segment** adds a midpoint to a line or cubic without changing its shape. Cancel discards the entire edit.
- **Design → Text along path** starts editable lettering on a selected baseline. The source is hidden after acceptance so it will not cut. Double-click the text to change the lettering.
- **Design → Outline** and **Shadow** add a separate backing layer behind one vector path. Choose the vinyl colour and preview the width or horizontal and vertical offsets. These are full backing shapes. Review overlaps before cutting the same colour. For editable text use the lettering dialog's built-in effects.
- **Design → Rhinestones** places circular holes along a selected path. Set hole diameter and minimum edge gap in millimetres. The preview reports how many fit. Tight corners can skip holes to preserve clearance. Up to 5,000 holes can be generated. The source stays hidden. Check hole size on scrap first.

![Rhinestone template preview](docs/stones.png)

### Arranging artwork

Ctrl-click objects and choose **Group** to move, align or distribute them as a unit. Grouping replaces earlier groups in the selection. Visibility changes apply to the whole group. Ungroup to edit members individually. **Lock selection** protects objects against edits. Locked artwork still cuts when visible. Use **Unlock all** to edit it again.

Select at least three objects or groups and use **Design → Distribute**. Choose equal gaps or equal centre spacing horizontally or vertically. The outer two stay in place. For equal gaps leave enough room between them.

Drag toolbar grips to rearrange the workspace. Use **Toolbars** to hide or show bars or reset the layout. The layout is saved when the window closes.

## Backup and recovery

Close Production and other instances before backing up. In **Studio**, choose **Back up production database** and use a new filename on a secure drive. The SQLite file contains customers, stock, jobs, history and any attached project and plot data. It can contain personal information. Save standalone projects, cutter profiles and preferences separately.

To recover, choose **Studio → Restore production database** and select a trusted backup. Restore replaces the database after checking integrity and schema. It keeps a safety copy of the previous healthy database next to production.sqlite and displays its location. Reopen Production and check stock and recent jobs. To undo a restore, select the safety copy in the same dialog. If the live database is damaged, close the application and preserve the entire local data folder before moving the damaged database and its SQLite sidecars aside.

Use trusted local artwork and projects only. Both Windows 7 and this Qt version are legacy software. Keep production machines offline.

## Production management

Open **Production** (Ctrl+J) to manage the local queue, customers, vinyl rolls, activity history and reports. The application starts with an empty database. The screenshots and [example PDF](docs/quotation-example.pdf) use synthetic records.

![Production queue](docs/production.png)

1. Add customers and rolls or choose **New quote** and enter the first customer and roll when prompted. Give each roll a unique name, width, remaining length and purchase cost per metre. Use **Adjust balance** for replenishment, waste or corrections. Record a reason. Use a new roll for a new purchase rate.
2. Enter total feed in mm for the complete job, including copies and any loading allowance. From **Optimize / tile**, use **Cost selected pass** to prefill the selected colour's feed across all panels. From a cut preview, **Cost / queue** uses the sheet dimensions and saves the prepared PLT. For several colours or materials, create a separate record for each roll pass. Review the dimensions before saving.
3. Enter the business name, customer and job description. Material cost uses the entire feed at the selected roll's purchase cost per running metre. Add labour and other internal costs. Selling by square foot uses billable width times feed, and running-foot pricing uses feed only. These rates set the full selling price. Target margin computes price as total cost divided by one minus the margin fraction. For example, a cost of INR 300 at 25% margin gives INR 400. Money is stored in paise. Taxes are excluded.
4. Select the saved quote and choose **Quotation PDF**. This generates an A4 quotation with the original customer and price. It excludes internal cost, profit and margin. The app does not send it or generate a tax invoice.
5. Use **Advance stage** for Quoted → Queued → In progress → Completed. Starting and completing require sufficient remaining stock. The queue shows planned demand separately from on-hand stock. Completion deducts feed exactly once. Cancellation leaves stock unchanged. Record any actual waste separately. The queue never drives the cutter automatically.
6. **Save project** retrieves the editor snapshot if artwork was present. Temporary optimizer and print-sheet settings are outside the project file. **Save PLT** retrieves the exact job output when captured from a cut preview. Check the original cutter profile before reuse.
7. In **Reports**, set the inclusive local date range and run or export a completed-job CSV. Totals use quoted prices and recorded costs, not payments. History lists stock adjustments and job transitions.

![Pricing and profit](docs/costing.png)

The local SQLite file is **production.sqlite** in the application data folder (normally %LOCALAPPDATA%\OmegaVinylStudio on Windows). It contains private customer information and job files. Keep the folder protected and back it up with the app closed. Retain the sqldrivers folder when extracting the ZIP.

## Editable lettering

![Lettering preview](docs/lettering.png)

1. Click **Text** or press **Ctrl+T**. Type or paste Unicode text, select an installed scalable font and adjust the preview. The size is the font em in millimetres. Tracking adds space between characters. Line spacing is a multiple of the type size. Use zero tracking for joined scripts. The font button loads the bundled Noto Sans Meetei Mayek family. Use your system keyboard or paste text.
2. Choose Straight, Arch up, Arch down, Full circle, Selected path, Wave or Envelope. Arches use the radius setting. Full circle fits a single line around a circle whose circumference follows the shaped text width. Start angle rotates the circular baseline. Wave and Envelope bend or stretch the artwork. Check small counters and tight curves at production size.
3. For lettering on a path, select one continuous path before clicking Text and choose **Selected path**. The app takes a copy of the baseline and hides the original when you accept. It remains in the object list. Showing it again includes it in cutter output. Curved lettering takes one line. Reduce size or tracking if the text exceeds the path.
4. Outline width creates a filled backing layer. Set Shadow X or Y for a separate translated layer. Choose different colours to cut these as individual passes. Use Grouped copies for registered layers. Preview each pass before sending. Nest separate objects can separate the layers.
5. Double-click lettering or select it and press **Ctrl+T** to edit. Deselect to start a new object. **To paths** (Ctrl+Shift+O) turns lettering into ordinary vector layers for node editing, offsets or boolean operations. Undo restores the editable version.

Projects containing editable text store the font family, lettering settings, copied baseline and generated paths. Basic editable lettering requires v0.8 or later. The advanced settings above require v1.5. Existing projects open without regenerating their artwork. Text already converted to paths in older versions stays as paths. Other than the bundled Meetei Mayek font, fonts must be installed separately for editing. Stored geometry remains available for cutting without the font.

The [bundled Noto Sans Meetei Mayek font](docs/meetei-mayek.png) is distributed under the [SIL Open Font License 1.1](third_party/Noto-OFL.txt).

## Print and contour cutting

![Sticker sheet and manual alignment](docs/print-contour.png)

1. Set usable cutter dimensions in Production. Choose **Print + contour**. Use the visible closed vector artwork as one design, or load an original PNG, JPEG or BMP up to 24 megapixels. The image option preserves colour for printing and traces a mask up to 1200 pixels on the longer side. Transparent pixels below 50% opacity are excluded. Ignore white excludes near-white pixels from the outline only.
2. Choose A4, A3, US Letter or the current material size (up to 3000 mm per side). Set artwork width including any bitmap margins. Automatic outline combines overlapping shapes and follows separate islands individually. Enable Cut holes to include internal contours. Choose Rectangle for a single sticker around disconnected elements. Outer offset adds space outside the artwork. Check the pink preview before printing.
3. Set spacing and copies, or Fill sheet for a centred grid up to 500 copies. Choose a mark inset that prints all three crosses. **Export print PDF** creates one or more pages with the artwork and marks, without the pink cut lines. Print at actual size (100%) with scaling disabled. Keep this dialog open and the layout unchanged. Sheet settings and original bitmaps are temporary and are not saved in .cutproj.
4. Align the lower-left of the paper to the cutter origin. For manual registration, locate each printed cross centre using the machine and enter its coordinates in millimetres, X right and Y up. A is top left beside the dot, B top right and C bottom left. Select **Use measured marks**. A three-point affine correction adjusts translation, rotation, scale and small skew for cutting only. With this option off, the sheet uses the nominal mark positions. This workflow does not read optical sensors.
5. **Preview contour cut** displays the corrected toolpaths and allows PLT export or confirmed serial transfer. It uses the selected cutter profile, including blade compensation, but ignores regular copy, mirror, colour-pass and weed controls. The print and marks are never sent as cutting paths. Verify with a pen on scrap first. Check that the sheet fits the machine and that the cutter origin matches the physical paper.

## Material optimization

Set the usable roll width and maximum sheet length in Production. Open **Optimize / tile** to plan the visible artwork. The layout is temporary. Closing the dialog leaves the artwork, copy count and normal Preview and cut workflow unchanged.

![Material layout](docs/material-layout.png)

| Layout | Behaviour |
|---|---|
| Grouped copies | Keeps all visible artwork together, including relative positions across vinyl colours. Repeats wrap onto additional rows and sheets. |
| Nest separate objects | Each object is an independent piece. Use only for items that can move apart. A separate inner cutout, letter or colour layer can move away from its parent. |
| Contour nesting | Fits independent shapes into unused spaces and accepts saved rectangular offcuts. See the v2.5 guide above. |
| Tile large design | Splits a design across the usable panel width and length after margins. X and Y in the panel list are measured from the top left of the full design after mirroring. Set overlap to repeat strips along seams. Closed shapes are clipped at seams. Open strokes are trimmed without closing them. Crossing curves are flattened. |

- The optimizer compares rectangular shelf layouts with and without quarter turns. Disable rotation for directional vinyl. This is a heuristic, with no guarantee of globally optimal packing. Keep sufficient spacing for the tool and weeding. Edge margins reserve space for active blade offset and weed border. One weed border surrounds each panel when enabled.
- The length estimate adds the used feed of each sheet in the selected pass, including margins. Vinyl area uses full roll width. For rectangular layouts, estimated waste is the share outside allocated rectangles. Grouped designs include internal gaps and holes in their footprint. For tiles, overlap and blank space within each allocated panel count as used. Allow extra material for machine loading and test cuts.
- Select a colour and panel, then **Preview selected panel** to simulate, export or send it once. **Export PLT set** writes numbered files and panels.csv in a new folder without sending to hardware. Panels with no matching colour are skipped, keeping numbering consistent across passes. Keep the layout unchanged across colours. Check the assembly positions and test with a pen first.
- Limits include 500 copies, 2,000 nested pieces, 500 tile panels and 500,000 source nodes across copies. Split larger jobs.

## Workspace

- The rulers follow the sheet origin in millimetres as you zoom and scroll. Drag down from the top ruler for a horizontal guide or right from the left ruler for a vertical guide. Use Guides for exact positions. Right-click a line to remove it. Guide edits support undo and redo.
- Grid controls the grid display and grid snapping. Choose a spacing from 1 to 50 mm. At low zoom only major grid lines are drawn. Snap (F8) aligns moving selection edges and centres to guides, visible artwork and sheet anchors within six screen pixels. The grid snaps the top-left corner when no other target is close. Hold Alt while dragging for free movement.
- Ctrl-click several objects. Align to Selection moves objects independently within their combined bounds. Align to Sheet moves the whole selection together. Centre X and Centre Y act on one axis each.
- Click a vinyl swatch to recolour selected objects and set the colour for new artwork. The first large swatch opens a custom picker. Use the object checkboxes to exclude artwork before separating colours.
- Guides and grid lines never cut. The editor reads v0.1 projects. Save a new copy before editing older projects. Projects with groups or locks need v1.1 or later.

## Import drawings and pages

Choose **Import / Trace** (Ctrl+I). For vector drawings check the dimensions, path preview and any warnings before choosing **Insert paths**. The top-left of the drawing bounds is placed at (10, 10) mm. Relative offsets are preserved. Source colours, pen settings and the original page origin are discarded. Imported paths use the current vinyl colour. Undo removes the entire import.

| Input | Workflow |
|---|---|
| ASCII DXF | Editable XY lines, arcs, circles, simple 2D POLYLINE and LWPOLYLINE including curved bulge segments. Reads common $INSUNITS values or asks for units. Only model space is imported. Explode blocks and outline text first. Check the skipped entity list for missing geometry. |
| PLT, HPGL, HPG | Editable HP-GL at 40 units/mm. Supports IN, DF, PA, PR, PU, PD, CI, AA and AR. SP, VS and FS are ignored. Unsupported instructions such as SC stop the import. Source commands are never forwarded to hardware. |
| PDF | Choose a page number starting at 1. The crop box is rendered for tracing at 144 dpi. |
| EPS | The bounding box is rendered for tracing at 144 dpi. |

PDF and EPS require **a separate, patched Ghostscript 10 or 11 installation**. On Windows use the normal Program Files/gs/gsVERSION/bin location with gswin64c.exe or gswin32c.exe. The runtime is not bundled. Check OS compatibility separately, particularly on Windows 7. If no maintained build supports the machine, convert trusted artwork on a supported system first. Export outlined SVG for editable original paths or PNG for tracing.

Page import creates a raster preview. It does not preserve source text, layers or original curves. The Trace dialog starts at the estimated page width in mm, including margins. Check scale and small details before cutting. The working preview is limited to 1200 pixels on the longer side. Password-protected PDFs are unsupported.

Limits are 16 MB, 10,000 paths and 500,000 nodes for vector drawings. PDF/EPS files are limited to 64 MB, 24 megapixels at render resolution and a 30-second rendering timeout.

## Trace a logo

1. Use Import / Trace (Ctrl+I) with a JPG, PNG or BMP. The source and vector previews share the same image bounds. The longest side is limited to 1200 pixels. Pixels with alpha below 128 are excluded.
2. Choose Single colour for a threshold mask in the current vinyl colour. Invert with Trace light pixels. Separate colours instead creates up to 2–8 colour groups by RGB similarity. Turn off Remove near-white to keep white vinyl. For that option, near-white means every channel is at least 245.
3. Set minimum contour area in working pixels squared. It affects both specks and holes. Increase smoothing to soften pixel steps and node tolerance to simplify paths. For precise adjoining colour boundaries use zero smoothing and zero tolerance. Check small lettering and shared edges with Show cut lines.
4. Set the width of the full image including margins. Insert vectors adds one editable compound object per colour with the same image origin at (10, 10) mm. Undo removes the whole import in one step.
5. Keep all required layers visible and use Preview and cut to select one colour per pass. Mirror axis, weed box and copy pitch use the bounds of all visible artwork for registration. Do not hide or move layers between passes. Check each preview and test with a pen before cutting. All visible colours can retrace shared edges.

## Cutter profiles and test cuts

Open **Cutter** in the production panel. Duplicate the generic profile, give the copy a unique name and select a serial port or choose it when sending. Refresh rescans ports. Save activates the selected profile and stores the list in cutters.json under local application data. Cancel discards edits. Project files cannot change these settings.

- Profiles default to generic HP-GL at 40 units/mm with a lower-left origin and 8N1. Match baud rate and flow control (none, RTS/CTS or XON/XOFF) to the manual. A saved offline port must be reselected explicitly.
- Software blade offset (0–2 mm) advances the holder along each segment and swings it around corners. Preview shows holder motion. Orient the blade along the initial cut direction. Overcut (0–5 mm) repeats the beginning of closed paths only. Both default to zero. Avoid duplicating compensation on the device.
- VS speed and FS pressure are independent opt-in commands. Values 1–100 are raw parameters. Units and permitted ranges vary by model. Leave each unchecked unless the device manual confirms the command and range. Initialization (IN) may reset device settings.
- **Test cut** previews a 15 mm square around a triangle, 5 mm from the lower-left origin. It ignores artwork, copies, mirror and weed borders. Preview, PLT export and transmission share the same output. Sending requires explicit confirmation.
- Start with a pen and clearance on all sides. Use scrap vinyl for blade checks. Stop sending only cancels queued software output. Use the cutter stop control for buffered movement. Stalled or disconnected jobs are never automatically replayed.

## First plot

1. Set media width and length to the actual usable travel in millimetres. Create a rectangle, select it and apply 50 × 25 mm at X=10, Y=10. Add a 10 mm circle inside it. Wheel zooms and Ctrl+0 fits. Drag to move, Ctrl-click to multiselect.
2. Save a .cutproj file. Reopen it and check dimensions. Toggle object visibility to exclude paths. If several colours are visible, choose a single colour or all visible colours before preview.
3. Preview and cut shows blade motion, dashed travel, open paths and removed duplicates. Verify the circle comes first. Export PLT. The rectangle must span 2000 × 1000 device units.
4. Use **pen and paper** before a blade. Check scaling, feed direction and origin. Artwork coordinates start at top left. The plotter uses bottom left, so top-aligned jobs may feed nearly the full sheet length.
5. Send only to a verified HP-GL device with matching settings and a working COM or USB serial driver. A successful transfer does not confirm cutting completed. Inspect interrupted jobs before sending again.

## Tools and limits

- Pen draws lines and cubic curves. Nodes moves endpoints or handles. Set sizes in mm. Subtract cuts later objects from the earliest selected object.
- Import reads basic SVG paths at 96 dpi and traces monochrome or multicolour PNG, BMP or JPEG artwork. SVG text should be outlined first. Default image width is 100 mm. Check geometry before production.
- Mirror, horizontal copies and individual 3 mm weeding boxes are applied to the output only. Closed contours sort by absolute area for simple nested shapes. Identical point sequences are filtered after quantization. Open contours are allowed.
- Local recovery and up to 50 history states. Save important work separately. No optical scanning or vendor-specific protocols yet.

## Build

Use Git, CMake 3.20 or newer, Visual Studio 2019 desktop C++ (v142) and Qt 5.15.2 MSVC with Qt Declarative, Concurrent and Serial Port. In a developer command prompt:

```bat
set "QTROOT=C:\Qt\5.15.2\msvc2019_64"
set "PATH=%QTROOT%\bin;%PATH%"
cmake -S . -B build -G "Visual Studio 16 2019" -A x64 -DCMAKE_PREFIX_PATH="%QTROOT%"
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
windeployqt --release --no-compiler-runtime build\Release\OmegaVinylStudio.exe
```

For 32-bit, use the x86 Qt kit, -A Win32 and a separate build directory. On Linux, install Qt 5.15 Widgets, PrintSupport, Network, Qml, Concurrent, Sql, SQLite driver and SerialPort development packages, build with CMake and run CTest using QT_QPA_PLATFORM=offscreen. Network tests require a loopback listener. No external devices are contacted.

Tests cover material packing, tile clipping, colour-specific PLT sets, DXF units and polylines, HP-GL round trips, tracing, mirroring, copies, duplicate removal, clipping prevention, project restoration, undo and preview. When Ghostscript is detected, tests also render a generated multipage PDF and cropped EPS. The Linux VirtualSerial test uses a pseudo-terminal to check byte integrity, timeout, cancellation and disconnect handling. No physical cutter is used.

NanoSVG header from memononen/nanosvg commit 239e102ec2c691f2902e20ace2ed36ee4a35cfe6 retains its original licence. Review Qt redistribution terms and include required notices and source access before distribution.

The Windows workflow stages the portable folder, compiles packaging/Omega.iss with Inno Setup 6.3 or later in the 6.x series, and tests silent installation, both shortcuts, installed application self-tests and removal on Windows Server 2022. Before deployment, test on an offline Windows 7 SP1 machine with the matching runtime. Verify startup, SQLite restore, project round trips and a small pen plot before cutting vinyl.
