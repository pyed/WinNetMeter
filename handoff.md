# Handoff

Living status document. Update it at every milestone (see `CLAUDE.md`).

## Status

- Current release: **v0.4.0** (tag on `d8141b7`, 2026-12-23), x64 and ARM64: M17 and M18. Before
  the commit, on the dev machine (x64, 300% scaling), with the new version number: `.\build.bat`
  clean, `.\run_tests.bat` ALL TESTS PASSED, all 33 integration checks pass. Tagged once CI was
  green on `main` (run 51314551015). Release run 51315283887 passed at the first try and published
  eight files; the four `.sha256` files match GitHub's digests. Deployed on the dev machine the
  same day (see "Dev machine and CI notes").
- Previous releases: **v0.3.1** (tag on `05fc1fc`, 2026-11-17; the end of M16 says how that went)
  and **v0.3.0** (2026-10-09). 0.2.0 (same day) completed the plan below, driven by the second
  audit (2026-10-08).
- Last completed milestone: **M18** (an app icon of its own), 2026-12-22, on top of **M17**
  (fourth audit: usability, size and cost), same day, both through PR 6. Before them, **M16**
  (0.3.1: audit fixes) and **M15** (0.3.0: embedded by default, redraw skipping, ARM64).
  See "Open items" for what next.
- Third audit, 2026-11-14: see "Audit findings (2026-11-14)". All of it was addressed in
  **M16** (0.3.1), see the milestone log; what was left out, and why, is listed there.

## Open items

- Ideas from the fourth audit, not decided: usage today and this month next to the running
  total; a tooltip on the meter with the adapter and totals; check boxes that apply at once like
  every other setting (closing the window now drops a ticked box silently); a dark settings
  window; code signing or a winget package.
- Vertical taskbars (M14) are verified against a stand-in only; check on a real taskbar moved
  to the left or right (a user setting, not changed from tests).
- Real multi-monitor hardware: meters on secondary taskbars are only tested against a
  stand-in window (M11), including the Windows 10 class names and the per-monitor DPI path.
- Windows 10 is not a testing target (owner's decision, 2026-10-09): nothing since 0.2.0 has
  run on it. The manifest and imports still allow 1607+.
- ARM64 is built and tested on GitHub's `windows-11-arm` runner only; there is no Arm
  hardware here. That image starts with a fullscreen account prompt and Search open:
  `prepare_ci_desktop.ps1` closes them. If Arm checks fail, read the "Prepare and Describe
  the Runner's Desktop" step first.
- A real Explorer restart with embedded mode on (only `TaskbarCreated` is tested).
- `StartMenu` recovery budget: 450 ms; measured 78-202 ms (CI x64), 24-47 ms (CI ARM64),
  5-125 ms (dev machine). Watch for flakes before tightening or loosening it.
- `ABN_POSCHANGED`/`ABN_STATECHANGE` now reach the meter thread and are ignored; they could
  trigger an immediate re-layout instead of waiting for the 1 s refresh.

## Audit findings (2026-11-14)

Fixed in M16 except where M16 says otherwise. Kept as found, for the reasoning.

Third audit, of `e513602` (0.3.0). **Done by reading, on Linux: nothing was built or run**
(no MSVC, no Windows), so nothing here is "confirmed" in the sense used further down. The
only experiment was `overlay.h` compiled natively against stand-in types (finding 4).
CI run 37876796228 is green on that commit; the repository has no issues. No code changed.
Reproduce each finding on Windows before fixing it; line numbers are for `e513602`.

Correctness, most useful first:

1. **Totals are not saved at shutdown, restart or sign-out.** `MainWndProc` has no
   `WM_ENDSESSION` case. Windows ends the process without `WM_DESTROY`, so the flush at
   `main.cpp:1289` never runs: up to 60 s of counted traffic is lost every time, plus any
   edit still inside the 750 ms debounce. The comment at `main.cpp:657` treats this as
   abnormal termination; for an autostarted app it is the usual exit.
   Fix: `PersistSettingsNow()` on `WM_ENDSESSION` when `wParam` is TRUE.
2. **A settings file that cannot be read is treated as a first run, then overwritten.**
   `LoadSettingsCustom` (`settings.cpp:187`) returns nothing; if the file exists but cannot
   be opened at that moment (held exclusively, transient I/O error), every key takes its
   default, and the next automatic save (within 60 s of traffic, or at exit) replaces the
   real file: totals, date and settings gone. Rare, but it is the one path that loses the
   saved totals. Fix idea: distinguish "missing" from "unreadable", retry briefly, and do
   not save automatically over a file that could not be read.
3. **Apply always writes the Run key** (`main.cpp:991`), changed or not. Where `HKCU\...\Run`
   cannot be written, no check box can be applied at all ("Windows startup registration
   could not be updated"). And because `IsStartWithWindowsEnabled` (`settings.cpp:494`) is an
   exact, case-sensitive comparison with this exe's path, a copy started from another
   folder (or the same path typed in another case) shows the box unticked, and any Apply
   then deletes the other copy's entry. Fix: touch the registry only when the box changed.
4. **Anchors assume the tray is at the right or bottom end** (`overlay.h:107-125`). With a
   right-to-left display language the taskbar is mirrored and the notification area is at
   the left. Simulated (1920 px bar, tray at x 0-300): "next to the tray" and "left edge"
   both put the meter at x 2-134, on top of the tray; `MirrorTrayArea` reserves the whole
   secondary taskbar. Not checked on an RTL Windows; the embedded mapping there is also
   untested (see M10).
5. **The meter may only be clickable on its glyphs.** `PaintMeter` leaves the background at
   alpha 0 (`meter.cpp:511`), and Windows hit-tests per-pixel-alpha layered windows by alpha.
   If that holds for these windows, a double-click opens the window only when it lands on a
   stroke of the text. Every check injects `WM_LBUTTONDBLCLK` with `SendMessage`/`PostMessage`,
   so none would notice. Needs a real mouse to settle; an alpha-1 background makes the whole
   box clickable but then also swallows taskbar clicks there.
6. **A failed tray-icon add is never retried.** The results of `Shell_NotifyIconW` are
   ignored (`main.cpp:455`, `491`); if `NIM_ADD` fails (busy shell at logon), `NIM_MODIFY`
   fails every second until `TaskbarCreated`. With the meter off, the app then has no visible
   entry point. Fix: on a failed `NIM_MODIFY`, try `NIM_ADD`.
7. Smaller:
   - The repository link reacts to every notification code (`main.cpp:1197`): a double-click
     sends `STN_CLICKED` and `STN_DBLCLK` and opens the page twice.
   - `PickFont` accepts any size, but loading keeps only 4-72 pt (`settings.cpp:206`): a
     larger or smaller size works until the next start, then silently becomes 8 pt. A
     cancelled font dialog still saves (`main.cpp:1094-1095`; `PickColor` reports Cancel).
   - A second launch shows the window with `ShowWindowAsync` (`main.cpp:1340`), skipping
     `RefreshSettingsControls` and the save-failure report in `ShowMainWindow`. After the
     tray menu toggled the meter while the window was hidden, the check box is stale and the
     next Apply turns the meter back on.
   - A failed save from a live edit is only reported the next time the window is opened
     (`ApplyLiveMeterSettings` ignores the result), though the user is looking at it.
   - `FormatBytes` stops at GB (`network.cpp:72`); the deployed totals pass 1024 GB soon.
   - README "Building from source" still lists "Windows x64" as the requirement.

Hardening and release pipeline:

- `build.bat:26` passes no hardening options to the linker. `IPHLPAPI.DLL` and `DWMAPI.DLL`
  are static imports that are not KnownDLLs, so a DLL of that name beside the exe (a
  Downloads folder) is loaded first. `/DEPENDENTLOADFLAG:0x800` restricts static imports to
  System32 from Windows 10 1607, the stated minimum. `/guard:cf` and `/CETCOMPAT` (x64) are
  optional extras; the `StaticRuntime` check could then assert them.
- `release.yml` grants `contents: write` to the whole workflow (lines 9-10); only the
  `publish` job needs it. Actions are referenced by major tag, not commit SHA, and nothing
  updates them (no dependabot). A tag publishes whether or not CI passed on that commit
  (`236f720`, the 0.3.0 bump, was red; the tag was put on the next, green commit by hand).
  No job has `timeout-minutes`, and the behavioral checks can block on a modal dialog.
- `WINNETMETER_VERSION` (numeric) and `WINNETMETER_VERSION_STRING` are bumped by hand and
  only the string is checked (`Metadata`, the tag check). A numeric left behind ships.
- The `.sha256` files sit next to the binaries: they detect corruption, not substitution.

Efficiency (unmeasured):

- The tray icon is rebuilt and sent to Explorer every second even when its text is the same
  (`UpdateTrayIcon`, `main.cpp:441`), up to ten trial fonts per 48 px icon. M15's redraw skipping
  covers the meter only. Skipping an unchanged icon would also thin out the overlap behind
  the M8 GDI observation.
- Both WinEvent hooks are installed whatever the mode (`meter.cpp:958-961`), but their
  messages only act on overlays. In embedded mode, the default since 0.3.0, the location hook
  still wakes the meter thread for every cursor move system-wide. This is not the redraw cost
  rejected below; it is whether to hook at all while no overlay exists.

Tests and documentation:

- `prepare_ci_desktop.ps1:34-35` and `describe_desktop.ps1:79` pass `$null` as the window
  title, the M8 gotcha (it searches for an empty title; use `[NullString]::Value`).
- No check covers a graceful exit (every instance is killed), session end, a real mouse
  click on the meter, or a right-to-left taskbar.
- The README promises Windows 10; nothing has run there since 0.2.0 and the default mode
  changed in 0.3.0 (already an open item; the README does not say so).

Looked at and found sound: settings parsing (lengths bounded, values validated, legacy and
version 2/3 migration as documented), the atomic save and its fallback order, sampler
arithmetic, meter-thread ownership and shutdown, test isolation from the deployed instance,
no personal data or secrets in tracked files. `src/icon.ico` is byte-identical to the
upstream project's icon (Apache-2.0, the licence kept here); all current source is new.

## 0.2.0 milestone plan

Order is chosen so that test isolation comes first (the suite is run constantly next to a
live deployed instance), low-risk fixes come before the meter-thread refactor, and the
refactor lands with no behavior change before features are built on it.

- [x] **M0** `CLAUDE.md` + this file.
- [x] **M1** Test isolation and tooling: `--settings <path>` and a separate Run-key value name
      in `--integration-test` mode; harness uses a temp settings file; `run_tests.bat` uses
      `.\unit_tests.exe`; CI actions `checkout`/`upload-artifact` v4 -> v7.
- [x] **M2** Settings save hardening: POSIX-semantics rename, retry, in-place fallback; fix the
      stacking save-failure dialog.
- [x] **M3** Application manifest (Common Controls v6, PerMonitorV2, supportedOS, asInvoker);
      drop the runtime DPI call; `Metadata` check asserts the manifest.
- [x] **M4** Adapter selection: "Automatic" mode that follows the default route (new default),
      remembered manual choice, re-evaluated while running.
- [x] **M5** Formatting: bits-per-second option; locale-aware "since" date.
- [x] **M6** Theme-aware default meter colours, with a settings-version migration.
- [x] **M7** Tray icon rendered at the shell's icon size for the taskbar DPI, with alpha.
- [x] **M8** Meter thread: move everything taskbar-related (meter windows, rendering, WinEvent
      hooks) to a dedicated thread fed by state snapshots. No behavior change.
- [x] **M9** Placement anchors (next to tray / after apps / left edge / legacy) with offsets
      relative to the anchor; legacy files keep their exact old position.
- [x] **M10** Embedded mode (opt-in): the meter is a layered child window of the taskbar, so it
      stays visible while Start is open. Automatic fallback to the overlay.
- [x] **M11** Meters on secondary-monitor taskbars (opt-in).
- [x] **M12** Shell fullscreen signal (`ABN_FULLSCREENAPP`) as an extra trigger, if it proves
      reliable for an appbar that reserves no space.
- [x] **M13** README, version 0.2.0, push, CI, tag, release, deploy to the dev machine.

## Verified findings that drive this work

From the 2026-10-08 audit. "Confirmed" = reproduced on the dev machine.

1. **Adapter can get stuck (confirmed mechanism).** `PopulateAdapters(true)` picks the first
   adapter whose OperStatus is Up, in `GetIfTable2` order; the choice is not persisted; and the
   timer only re-scans when `NetSampler::Sample()` fails, which it never does for an adapter
   that exists. On the dev machine, three zero-traffic virtual adapters
   (`Local Area Connection* 6/7/8`, type 6, Up) sort ahead of Wi-Fi, so a Wi-Fi-only session
   would meter one of them at 0 B/s forever. With nothing Up at launch, index 0
   (`Ethernet (Kernel Debugger)`) is picked.
2. **No application manifest (confirmed).** 0 `RT_MANIFEST` resources; the process binds
   comctl32 5.82 (legacy controls). Adding a standard manifest in a scratch build loaded only
   comctl32 6.0 and passed 15/15 integration checks. `SetProcessDpiAwarenessContext` is a
   static import, so the exe cannot start on Windows 10 before 1703.
3. **Tray icon fixed at 16 px (confirmed).** At 288 DPI (300%) `SM_CXSMICON` is 48.
4. **0.1.6 atomic save regression (confirmed, rare).** `MoveFileExW(REPLACE_EXISTING)` fails
   with error 5 whenever another handle is open on `settings.ini`, even with full sharing.
   The old in-place write succeeded with READ|WRITE|DELETE and READ|WRITE holders.
   0 failures in 600 saves under Defender real-time scanning alone. A POSIX-semantics rename
   (`SetFileInformationByHandle(FileRenameInfoEx, REPLACE_IF_EXISTS | POSIX_SEMANTICS)`)
   succeeds with a READ|WRITE|DELETE holder; a READ|WRITE holder needs an in-place fallback.
5. **Stacking save-failure dialog (traced).** `ReportSettingsSaveFailure` clears
   `g_settingsSaveFailed` only after `MessageBoxW` returns; double-clicking the meter during
   the modal loop opens a second box.
6. **Offset anchored to a hardcoded point (measured).** `overlay.h` places the meter at
   `taskbar.right - 350 logical px - width + offset`. `TaskbarOffset=-796` means "left edge"
   only on a 3840 px / 300% display; on 1920 px / 100% it lands at x=642.
7. **Integration tests are not isolated (traced).** They write the real settings file; the
   `Preferences` check deletes and later restores the real Run-key value.
8. Smaller: `run_tests.bat` runs `unit_tests.exe` by bare name; CI actions pinned at v4 (v7 is
   current, v4 runs on the deprecated Node 20 runtime); the "since" date is hardcoded
   DD/MM/YYYY; README describes the CI and the known limitation inaccurately.

Rejected during verification (do not re-investigate): `1024.00 KB/s` rounding is asserted as
intended by the unit tests; `IsStartWithWindowsEnabled` sizing does not overflow (canary test);
the WinEvent location-hook redraw cost is about 1.6% of one core while dragging.

## Platform facts (experiments on Windows 11 build 26300)

Probes are solid-colour windows over an empty part of the taskbar; visibility was read from
DWM-composed screen pixels.

- Every normal window, including `Shell_TrayWnd` and the meter, is in z-order **band 1**.
  When Start opens, the shell moves `Shell_TrayWnd` to **band 6** (the band of the Start
  `Windows.UI.Core.CoreWindow`, hosted by `SearchHost.exe` on this build). Nothing in band 1
  can be drawn over band 6, so a `WS_EX_TOPMOST` overlay is covered while Start is open, and
  re-raising it then has no effect.
- When Start closes, the taskbar returns to band 1 **above** the overlay. A re-raise issued
  ~50 ms after closing is lost (the taskbar is still in band 6); one issued after it returns
  to band 1 works. The shipped 0.1.6 app recovered ~300 ms after Start closed and was not
  occluded when the taskbar took focus.
- Measured in M10 with the real Start menu (`StartMenu` check, magenta meter, pixels counted
  on screen): overlay **0 of N** pixels visible while Start is open, embedded **N of N**.
  After Start closes, the overlay is back 200-950 ms after Start loses the foreground when
  only the 1 s refresh re-raises it, and within ~150 ms with the 100 ms re-raise burst.
- WinNetMeter does not hide itself while Start is open: Start's window (720,108)-(3120,2016)
  does not cover the 3840x2160 monitor, so the fullscreen heuristic stays false.
- **Embedding:** a plain child window of `Shell_TrayWnd` is invisible even with Start closed
  (the XAML taskbar content composites over child windows; the probe was the topmost sibling).
  A plain child of `Windows.UI.Composition.DesktopWindowContentBridge` is also invisible.
  A **`WS_EX_LAYERED` child of `Shell_TrayWnd` is visible** with Start closed, open, 50/300/
  1000 ms after closing, and with the taskbar focused. Layered child windows require a
  manifest that declares Windows 8+.
- While the taskbar is in band 6 (Start or Search open), creating a child window under
  `Shell_TrayWnd` fails with `ERROR_ACCESS_DENIED`, whatever the class. The meter then shows
  the overlay and retries every second; measured: embedded within 2 s of Start closing. An
  embedded meter does not keep the taskbar in band 6 (Start cycles with one attached return
  it to band 1).
- Observed once (2026-10-09, dev machine): the taskbar stayed in band 6 for several minutes
  with Start closed and Explorer not restarted; it cleared by itself and could not be
  reproduced. Not caused by an embedded meter (experiment: band back to 1 with and without
  one). While it lasts, overlays are covered and new embedding is refused.
- Cross-process parent/child windows attach the two threads' input queues: if the thread that
  owns the child blocks, taskbar input can stall. Only the meter thread may own such windows,
  and it must never block (no disk I/O, no modal UI, no `SendMessage` to other processes it
  can avoid).
- Taskbar children readable on this build: `TrayNotifyWnd` (tray area), `ReBarWindow32` ->
  `MSTaskSwWClass` (task-button area), `Windows.UI.Composition.DesktopWindowContentBridge`
  (full-width XAML host). The Start button and Widgets have no HWND.
- UIAccess would also place a window above Start, but needs a signed exe installed under
  Program Files. Not pursued (incompatible with portable, unsigned distribution).

## Dev machine and CI notes

- Windows 11 build 26300, one 3840x2160 monitor at 300% scaling, dark taskbar, centered icons.
  On 2026-10-09 the display was 1280x720 at 100% instead (changed outside this work); all
  checks pass in both configurations, so do not hardcode either.
- A deployed WinNetMeter runs from a user folder with autostart (Run key). It runs **0.4.0** since
  2026-12-23: embedded, `Anchor=left` (chosen by the owner), tray icon off, `MinimumSpeedUnit=KB/s`,
  automatic adapter. New releases must keep that placement after an upgrade. The exes and settings
  of 0.1.6, 0.2.0 and 0.3.0 are kept next to the originals as `*.<version>.bak`.
- Updating it (only when the owner asks): check the download's SHA-256, post its own Exit command
  (2024) to `WinNetMeterMain` so that it saves its totals, back up exe and settings, replace the
  exe, start it with `explorer.exe`. For 0.4.0 the meter came back at the same rectangle, and its
  first save changed only the two totals. From a Claude session in the desktop app, run this in
  the Terminal panel: what the app's own tools create in `%APPDATA%` can end up in a private copy.
- `NoDefaultCurrentDirectoryInExePath=1` is set (see `CLAUDE.md`).
- **CI machines are not quiet**, least of all in their first minutes: traffic flows, other
  programs' tray icons come and move the meter, a network adapter arrives late (x64). So a check
  must not compare the app with something it read once, or with values that traffic changes. Read
  it again while waiting, use `$noTraffic`, or repeat a disturbed measurement. Left as it is:
  `UnreadableSettings` expects "0 B" with the real adapter, but is done 1.2 s after its start.

## Milestone log

### M0: documentation (2026-10-08)
Added `CLAUDE.md` (repo guidance, including the rule to update this file per milestone) and
this handoff. No code changes. Baseline before starting: build clean, all unit tests pass,
15/15 integration checks pass locally.

### M1: test isolation and tooling (2026-10-08)
- `--integration-test` now also redirects the settings file (`--settings <path>`, else
  `%TEMP%\WinNetMeter-integration-test\settings.ini`) and uses the Run-key value name
  `WinNetMeter.IntegrationTest` (`ApplyCommandLine` in `main.cpp`; `SetSettingsPathOverride` /
  `SetStartupValueName` in `settings.cpp`). `--settings` is ignored outside test mode.
- The harness creates a per-run temp directory (`WinNetMeter-it-<guid>`), passes it to every
  launch, and deletes it in `finally`. `Preferences` uses the test value name and asserts the
  real `WinNetMeter` value was not written. The old backup/restore of the real file and real
  Run value is gone.
- The settings-path fallback (only when `SHGetFolderPathW` fails) is now absolute, next to the
  exe; the old bare `settings.ini` was read from `%WINDIR%` but written to the working dir.
- `run_tests.bat` calls `.\unit_tests.exe`. CI and release use `actions/checkout@v7` and
  `actions/upload-artifact@v7` (not yet exercised on CI; first push will tell).
- New unit test `TestSettingsPathOverride`.
- Verified: build clean; unit tests pass via `.\run_tests.bat`; 15/15 integration checks;
  the real settings file's user keys and the real Run value were unchanged across the run
  while the deployed instance kept running; no temp directories or test Run values left.
- Gotcha: GNU `sed` treats `\u` in a replacement as "uppercase next char"; it turned
  `.\unit_tests.exe` into `.Nit_tests.exe`. Use the editor for edits containing backslashes.

### M2: settings save hardening (2026-10-08)
- `WriteFileAtomic` (`settings.cpp`) now swaps the temp file in with
  `SetFileInformationByHandle(FileRenameInfoEx, REPLACE_IF_EXISTS | POSIX_SEMANTICS)`, falling
  back to `MoveFileExW`; retries up to 4 times (15/30/45 ms) on access-denied or sharing
  errors; then rewrites the file in place (`TRUNCATE_EXISTING`, full sharing), which is what
  pre-0.1.6 releases did. Worst-case extra delay on a genuine failure: ~90 ms.
- `SaveSettingsCustom` normalizes the path with `GetFullPathNameW` (the rename API needs a
  fully qualified target).
- `ReportSettingsSaveFailure` (`main.cpp`) clears the flag before showing the box and refuses
  to re-enter, so the modal loop cannot stack dialogs; a new failure is reported once, later.
- Tests written first and seen failing on the old code: unit `TestSaveWithOpenHandles`
  (holder with read|write|delete sharing -> saved atomically; read|write -> saved in place;
  read only -> fails, file unchanged) and integration check `SaveFailureDialog` (read-only
  test settings file, two open requests -> exactly one dialog; the old code showed 2). The
  stacking-dialog bug is therefore reproduced, not just traced.
- CI now reads the behavioral check list from the harness `ValidateSet` (minus the three PE
  checks run by the build job), so new checks run in CI automatically. Fails if fewer than 12
  are parsed.
- `.gitignore`: `src/tests/*.ini`, `*.ini.tmp`, `test_override/` (left only by aborted tests).
- Verified: build clean; 40 unit tests; 16/16 integration checks; isolation guard clean.

### M3: application manifest (2026-10-08)
- `src/app.manifest`, embedded by `app.rc` as resource 1 of type 24: Common Controls 6,
  `asInvoker` (`uiAccess=false`), supportedOS Windows 10 (also what makes layered child windows
  legal for M10), `PerMonitorV2` with a `true/pm` fallback. No `assemblyIdentity`, so there is
  no version string to keep in sync with `version.h`.
- Removed the runtime `SetProcessDpiAwarenessContext` call; the manifest sets awareness at
  process creation. `InitCommonControls()` (a no-op under v6) became
  `InitCommonControlsEx(ICC_STANDARD_CLASSES | ICC_UPDOWN_CLASS)`.
- Minimum OS is now **Windows 10 1607**: the only DPI-era import left is `GetDpiForWindow`.
  Mention this in the README (M13); re-check imports if later milestones add APIs.
- Harness: `Metadata` asserts the manifest content (read via `LoadLibraryEx` +
  `FindResource`); `WindowStyles` asserts the process loads comctl32 6.x and not 5.82; `Dpi`
  asserts the overlay window is PerMonitorV2. Negative control: the manifest assertion
  reports "absent" on a pre-manifest build.
- Verified: build clean; 40 unit tests; 16/16 integration checks; isolation guard clean.

### M4: automatic adapter selection (2026-10-08)
- New in `network.cpp`: `GetDefaultRouteLuid` (`GetBestInterfaceEx` to 1.1.1.1, then
  2606:4700:4700::1111; addresses are written byte-wise so there is no ws2_32 import) and the
  pure `ChooseAdapter`. Mobile broadband types 243/244 are now listed.
- Settings: `[Network] Adapter=auto | <16 hex LUID>`, `AdapterName=<hex-encoded alias>`
  (`AppSettings::adapterAuto/adapterLuid/adapterAlias`). Missing or invalid -> Automatic, so
  every 0.1.x user starts in Automatic (on the dev machine that resolves to Ethernet, the
  adapter 0.1.6 happened to pick).
- `main.cpp`: combo item 0 is "Automatic (<default-route alias>)", adapters follow (the combo
  maps item i+1 to `g_comboLuids[i]`). Automatic re-resolves every tick and switches with
  `Rebind` (session totals kept); a user pick switches with `Reset` and is saved at once.
  Manual mode recovers a vanished adapter by LUID, then unique name, every 3 s, and never
  substitutes another adapter. The combo is no longer rebuilt every 3 s while disconnected.
  `ApplySettings` now preserves the adapter fields (it previously would have reverted a combo
  change made while the window was open, the same way it already protected the totals).
- Tests: `TestChooseAdapter` (includes the dev-machine adapter order that exposed the bug),
  `TestAdapterSettings` (round trip, legacy file, garbage values), `TestDefaultRouteLookup`
  (live); `TestAdapterRebindAndNoFallback` now calls `ChooseAdapter` instead of re-implementing
  it. Integration `AdapterSelection`: Automatic selected and labelled with the default-route
  adapter (compared against `GetBestInterface` + .NET; exercised here: "Ethernet"), manual
  choice saved and restored across a restart, switching back saves `auto`.
- Verified: build clean; 44 unit tests; 17/17 integration checks; isolation guard clean.

### M5: bits per second and localized date (2026-10-08)
- `FormatSpeed`/`FormatCompact` take `bool bits = false`. Bits use decimal multiples
  (`bps/Kbps/Mbps/Gbps`, 1 Mbps = 10^6 bit/s); the minimum-unit floor maps to Kbps/Mbps/Gbps.
  Compact bits are `800b`, `1K`, `100M`; the multiply saturates instead of wrapping. The
  byte path is unchanged (its tests are untouched).
- Setting `[Overlay] SpeedUnits=bytes|bits` (`AppSettings::speedBits`; missing/invalid ->
  bytes). UI: "Show speed in" combo (IDs 2029/2030); the minimum-unit combo relabels its
  choices in the chosen units (`RelabelMinimumUnitChoices`); stored values are unchanged.
- `FormatLifetimeSinceDate` uses `GetDateFormatEx(DATE_SHORTDATE)` with an optional locale
  (unit tests pin `en-GB`/`en-US`/`de-DE`); buffers widened for long formats.
- Settings panel laid out in its final shape now (window height 490 -> 590 logical). Free
  slots: y=322 for the M9 position row, y=427 right for M11, y=457 for M10.
- Tests: `TestBitRateFormatting`, `TestSpeedUnitsSetting`, `TestLocalizedSinceDate`;
  integration `SpeedUnits`; `CustomizationTotals` computes its expected date with the same
  API (it hardcoded DD/MM, which would fail on en-US runners).
- Verified: build clean; 48 unit tests; 18/18 integration checks; isolation guard clean;
  screenshot of the new window checked.

### M6: theme-aware colours (2026-10-08)
- `METER_COLOR_AUTO` (0xFF000000, never produced by ChooseColor) is the new default for both
  colours. `ResolveMeterColor` maps it to white on a dark taskbar and RGB(28,28,28) on a
  light one (`IsSystemThemeLight` reads `HKCU\...\Themes\Personalize\SystemUsesLightTheme`).
  `g_taskbarLight` is read at startup and on `WM_SETTINGCHANGE("ImmersiveColorSet")`.
- Files now carry `[General] SettingsVersion=2`. Migration: a file without it (0.1.x) that
  has white (16777215, the old default) gets Automatic; any other colour is kept. The dev
  machine's deployed file has white for both, so it migrates to Automatic and still renders
  white on its dark taskbar. Colours are saved as `auto` or decimal; values above 0xFFFFFF or
  non-numeric fall back to Automatic.
- UI: an "Automatic" checkbox beside each colour button (IDs 2031 up, 2032 down). Picking a
  colour unchecks it; unchecking pins the colour currently on screen. `PickColor` now reports
  Cancel (it used to re-apply and save the unchanged colour) and opens on the resolved colour.
- Contract change, deliberate: "Reset meter" restores Automatic colours, so
  `CustomizationTotals` now expects `auto` instead of 16777215.
- Tests: `TestFreshColorDefaults` (now Automatic, still white on dark), `TestMeterColorResolution`,
  `TestMeterColorSettings` (migration, explicit, garbage, round trip); integration
  `ThemeColors` (legacy migration, pin on screen colour computed from the same registry value,
  back to auto).
- Verified: build clean; 50 unit tests; 19/19 integration checks; isolation guard clean.

### M7: DPI-sized tray icon (2026-10-08)
- New `src/render.{h,cpp}` (added to `build.bat` and `run_tests.bat`, so icon rendering is
  unit-testable): `GetTrayIconSizeForDpi` (`SM_CXSMICON` for a DPI) and `CreateMeterIcon`
  (two lines, transparent background, largest bold Segoe UI that fits, clipped below a third
  of the height). `main.cpp` sizes it for the taskbar window's DPI.
- Measured, not assumed: `CreateIconIndirect` icons take **straight** alpha (50% white over
  black came out 128; a premultiplied pixel came out 64). Hence `ApplyIconAlpha` in
  `overlay.h`, separate from the premultiplied `ApplyOverlayAlpha` used for layered windows.
- The old icon used `DEFAULT_QUALITY` text on an opaque dark square, which renders ClearType
  colour fringes; scaled 3x at 300% it was unreadable. A side-by-side render confirmed the
  new 48 px icon is crisp.
- Tests: `TestIconAlpha`, `TestMeterIcon` (sizes 16..64, 32-bit, transparent corners, drawn
  text, and no GDI growth over 150 icons). First run of that test failed: the first icon
  allocates 5 GDI objects for process-wide GDI/font caches. A probe showed the count flat
  across 1000 further icons (no leak), so the test now warms up first. Unit test stdout is
  unbuffered so diagnostics print before an `assert` aborts.
- Verified: build clean; 52 unit tests; 19/19 integration checks; isolation guard clean.

### M8: meter thread (2026-10-08)
- New `src/meter.{h,cpp}` (in `build.bat`; not in the unit-test build). A dedicated thread
  owns a message-only command window (`WinNetMeterMeterHost`), the `WinNetMeterOverlay`
  window, both WinEvent hooks and the overlay font. The UI thread calls `UpdateMeter()`
  (`main.cpp`), which posts a heap `MeterState` snapshot; the meter thread takes ownership,
  coalesces queued snapshots, and renders. It never sends to the UI thread: a double-click
  posts `WM_OPEN_FROM_METER`. `StartMeterHost` runs in `WM_CREATE`; `StopMeterHost` in
  `WM_DESTROY` (waits up to 3 s; the meter thread never waits on the UI thread, so no
  deadlock). Overlay logic was ported unchanged (fullscreen heuristic, auto-hide, hooks).
- Renders are throttled on the leading edge to at most one per 33 ms; `RenderOverlay` no
  longer uses `GetDC(NULL)` (memory DC + null destination DC for `UpdateLayeredWindow`) and
  only passes `SWP_SHOWWINDOW` when the window is hidden.
- Test contract changes (deliberate): `WindowStyles`/`Preferences` wait for the window to
  appear after a meter double-click (`Wait-WindowVisible`), since it is now posted.
  `ResourceLeak` was redesigned, see below.
- **GDI investigation (keep this):** with the meter thread, a 200-tick burst left +1/+2 GDI
  objects. Per-type counts (read from the GDI shared handle table, `GdiCounts` in the
  harness) showed REGIONs, later also a DC. Facts: the 0.1.x/M7 single-threaded build stays
  flat under the same burst; with the tray icon off the M8 build stays flat; at the real
  1 Hz cadence it stays flat for 40 s; 5000 burst ticks plateau at +1; counts sometimes fall
  back by themselves. Conclusion: window-manager caches (regions, cached DCs) that grow when
  the UI thread's tray update overlaps the meter thread's layered-window update; bounded,
  not a leak. The throttle cut the frequency sharply but cannot remove it.
  `ResourceLeak` therefore runs a 200-tick warm-up, then 600 measured ticks, and asserts
  USER objects exactly equal and GDI growth <= 3 (catches leaks of 1 per 150 ticks or
  faster). Negative control: the same build with `DestroyIcon` removed from the tray update
  fails with USER 264 -> 866.
- Gotcha: **PowerShell passes `$null` to a .NET `string` parameter as `""`.**
  `FindWindowW('Class', $null)` therefore searches for an *empty title* and silently misses
  titled windows; two early probes sent all their ticks to a null window. Use
  `[NullString]::Value`.
- Verified: build clean; 52 unit tests; 19/19 integration checks; 8/8 `ResourceLeak` runs;
  5/5 each for ForegroundZOrder, Fullscreen, WindowStyles, Preferences, ExplorerRecovery.

### M9: placement anchors (2026-10-08)
- `overlay.h`: `MeterAnchor` {Legacy, BesideTray, AfterApps, LeftEdge}, `TaskbarLayout`
  (taskbar, edge, tray, apps), `CalculateAnchoredMeterRect` (pure; 4 logical px gap from the
  anchor part; offset moves along the taskbar; clamped inside the padding; vertical taskbars
  run top to bottom). `CalculateMeterBox` is shared with the legacy function, which Legacy
  still uses unchanged. A missing or off-taskbar part falls back (tray -> far end, apps ->
  left edge).
- `meter.cpp` reads the parts each render: `TrayNotifyWnd` and `ReBarWindow32` ->
  `MSTaskSwWClass` under `Shell_TrayWnd` (visible ones only).
- Settings: `[Overlay] Anchor=tray|apps|left|legacy` (`AppSettings::meterAnchor`). A file
  with `TaskbarOffset` but no `Anchor` (every 0.1.x file) loads as Legacy, so the dev
  machine's `-796` keeps the meter at the far left after the upgrade. Otherwise the default
  is "next to the tray". Unknown values -> tray.
- UI: "Meter position" combo (IDs 2033/2034; order tray, apps, left, classic). Changing it
  resets the offset to 0 (offsets are anchor-relative); "Reset meter" restores tray/0.
- Tests: `TestMeterAnchors` (horizontal, fallbacks, 300%, vertical), `TestAnchorSettings`
  (round trip, legacy detection, defaults); integration `Anchors` (exact pixel placement
  against the live `TrayNotifyWnd` / `MSTaskSwWClass` rects, offset reset, persistence);
  `CustomizationTotals` asserts its 0.1.x-style file stays Classic and reset restores tray.
- Gotcha: PowerShell unwraps `Nullable<T>` returned from .NET, so use `$rect.Left`, not
  `$rect.Value.Left`.
- Verified: build clean; 57 unit tests; 20/20 integration checks (Anchors 3/3 extra runs).

### M10: embedded mode (2026-10-09)
- `meter.cpp`: with `MeterState::embedded`, the meter is a `WS_EX_LAYERED | WS_EX_NOPARENTNOTIFY`
  `WS_CHILD` window of class `WinNetMeterEmbedded` under `Shell_TrayWnd`, drawn with the same
  `PaintMeter` as the overlay (shared now) at parent-client coordinates (`MapWindowPoints`
  with a rect, so a mirrored RTL taskbar maps correctly; not testable here) and kept
  `HWND_TOP` among the taskbar's children on every render. Only one of overlay/child exists
  at a time. Layout uses the taskbar's DPI and its window rect, so an auto-hide taskbar
  carries the meter. No fullscreen or auto-hide tracking is needed: the child hides with the
  taskbar. If the child cannot be created (no taskbar, or creation fails), the overlay is used.
  A taskbar that is recreated (Explorer restart) is detected by `IsWindow`/parent checks on the
  next render (at most 1 s). **Not exercised with a real Explorer restart** (too disruptive on
  the dev machine); `TaskbarCreated` itself is tested.
- The window procedure handles `WM_SETCURSOR`, `WM_MOUSEWHEEL/HWHEEL`, `WM_CONTEXTMENU` and
  `WM_APPCOMMAND` itself, because `DefWindowProc` forwards those from a child to its parent with
  `SendMessage`, i.e. a cross-process wait on Explorer. `WM_DPICHANGED_AFTERPARENT` refreshes.
- Overlay mode improvement found while testing Start: after a foreground change the overlay is
  re-raised immediately and then every 100 ms for 800 ms (`RAISE_TIMER`), because the taskbar
  drops back from band 6 after the foreground has moved and lands above the overlay.
- Setting `[Overlay] Embed=0|1` (`AppSettings::embedInTaskbar`, default 0, any non-zero = on).
  UI: checkbox 2035 "Embed in taskbar (stays visible over Start)" at y=457, applied with
  **Apply** like the other check boxes beside it. "Reset meter" does not change it (it resets
  looks and position, not the mode).
- Opt-in, not default, because it places a window inside Explorer's taskbar: untested
  third-party taskbar mods and future shell changes could break it, while the overlay is the
  long-proven path.
- Tests: unit `TestEmbedSetting`. Integration `Embedded` (child of the taskbar, `WS_CHILD` +
  layered, no overlay, taskbar DPI, size, exact tray-relative placement, double-click opens
  the window, `TaskbarCreated` does not duplicate it, reset keeps the mode, Apply switches to
  the overlay and back and persists). `StartMenu` opens the real Start menu with the Win key
  (Escape only while Start has the foreground) and counts magenta meter pixels on screen:
  overlay covered while open (informational), overlay back within 450 ms of Start closing in
  3 of 3 timed closes, embedded visible while open. Prints `START_MENU_SKIPPED` (and a GitHub
  warning) if Start cannot be opened. `ResourceLeak` now measures both modes.
- Negative control for the re-raise burst: without it, `StartMenu` failed 4 of 4 runs (overlay
  back after up to 953 ms). With it, 8 of 9 runs passed (back 11-123 ms after Start lost the
  foreground); the failure was the first close after a long idle (cold Start menu), so the
  check now opens and closes Start once, untimed, before the timed closes. With that warm-up:
  6 of 6 passed (5-125 ms).
- Harness gotchas: `ABM_GETTASKBARPOS` does not fill `APPBARDATA.hWnd` (use
  `FindWindow("Shell_TrayWnd")`); under StrictMode, `$x = if (...) { @() }` is `$null`, so wrap
  such assignments in `@(...)`.
- Verified: build clean; 58 unit tests; 22/22 integration checks; `StartMenu` 5/5 extra runs;
  `ResourceLeak` flat in both modes (GDI 21->21; USER 68->68 overlay, 67->67 embedded);
  isolation guard clean.

### M11: meters on all taskbars (2026-10-09)
- `meter.cpp` now keeps one `MeterSlot` per taskbar: the primary (`Shell_TrayWnd`, located
  through the appbar API as before) and, when `MeterState::allTaskbars` is set, every visible
  top-level `Shell_SecondaryTrayWnd`. Each slot has its own overlay or embedded child (same
  mode for all, same per-slot fallback to an overlay). Slots are reconciled on every sync
  (at least once a second): taskbars that appear get a meter, ones that disappear (monitor
  unplugged) lose theirs. Hooks and the fullscreen heuristic treat any slot window as ours.
- Secondary taskbars have no appbar API: their edge comes from the window and monitor rects
  (`TaskbarEdgeOnMonitor`), auto-hide from how much of the window is on its monitor
  (`IsTaskbarMostlyOnMonitor`), fullscreen per monitor as for the primary.
- Anchors on a secondary taskbar: Windows 11 has no window for its clock, so "next to the
  tray" reserves the primary's notification-area length (in logical px) at the far end
  (`MirrorTrayArea`), which keeps the meter off the secondary clock. Windows 10 class names
  `ClockButton` and `WorkerW` -> `MSTaskListWClass` are used when present; they come from
  public taskbar tools and are **not verified here**. "After the app buttons" falls back to the
  left edge where there is no task list window.
- Font cache: one font per DPI (bounded), so monitors at different DPIs do not recreate it on
  every render.
- Setting `[Overlay] AllTaskbars=0|1` (default 0). UI: checkbox 2036 "Show on all taskbars" at
  y=427 right, applied with Apply.
- **Not tested on real multiple monitors** (the dev machine and CI runners have one). The
  `AllTaskbars` check creates a stand-in `Shell_SecondaryTrayWnd` (`FakeTaskbar` in the
  harness, its own thread and message loop) along the top of the primary monitor and asserts:
  a second meter appears on it at the mirrored position, double-click works, the option off/on
  removes/restores it, embedded mode puts one child in each taskbar, and removing the stand-in
  removes its meter while the primary one stays. Negative control: without the mirroring the
  check fails ("right edge is 1276, expected 1018").
- Tests: unit `TestAllTaskbarsSetting`, `TestSecondaryTaskbarGeometry`; integration
  `AllTaskbars`.
- Gotcha: the Bash tool turns a double backslash into a single one, even inside a quoted
  heredoc, so Python patches containing C++ string escapes (`L"\r\n..."`) silently fail to
  match. Use the Edit tool for those.
- Verified: build clean; 60 unit tests; 23/23 integration checks; `AllTaskbars` 4/4 runs;
  settings window screenshot checked (new rows fit); isolation guard clean.

### M12: shell fullscreen signal (2026-10-09)
- Probe (`abprobe.cpp`, scratch): an appbar registered with `ABM_NEW` only (no `ABM_SETPOS`),
  as a hidden popup and as a message-only window, logged notifications while a window went
  through fullscreen states. Both variants identical: `ABN_FULLSCREENAPP` OPEN/CLOSE within
  ~20 ms of borderless-monitor-sized + foreground, back to windowed, minimized, restored and
  destroyed; nothing for a normal maximized window; work area unchanged; the taskbar's
  `WS_EX_TOPMOST` bit tracked the same state. Key finding: when a **smaller window takes the
  foreground** while the fullscreen window stays, the shell sends nothing and keeps its
  taskbar behind the fullscreen app, but the old heuristic (foreground window only) showed
  the overlay over the fullscreen content.
- Adopted (`meter.cpp`): the host window (message-only) registers as such an appbar,
  re-registers when `Shell_TrayWnd` changes (Explorer restart) and unregisters on shutdown.
  OPEN records the foreground app window and its monitor; CLOSE clears it. The overlay is now
  hidden if the foreground window is fullscreen (unchanged heuristic) **or** the recorded app
  is still visible, not minimized and on that monitor, unless the shell's own taskbar or
  desktop is in front. Anything inconsistent drops the record, so a missed CLOSE cannot hide
  the meter for long. Embedded meters are unaffected (they hide with their taskbar).
- Limits: one record at a time (two fullscreen apps on two monitors fall back to the heuristic
  after the first CLOSE); whether the shell sends this for fullscreen apps on secondary
  monitors to an appbar with no position is unknown (untestable here). Test instances are
  killed without `ABM_REMOVE`; Explorer drops appbars whose window is gone, and an empty
  registration reserves nothing.
- Test: `Fullscreen` gained step 6b (smaller topmost window takes the foreground over the
  fullscreen probe: the overlay must stay hidden), asserted when the taskbar has dropped
  `WS_EX_TOPMOST`, i.e. when the shell agrees it is fullscreen. Negative control without the
  shell state: fails 2/2 ("Overlay came back over a fullscreen app...").
- Verified: build clean; 60 unit tests; 23/23 integration checks; `Fullscreen` 4/4 runs;
  isolation guard clean.

### M13: README, 0.2.0, release, deploy (2026-10-09)
- README rewritten for 0.2.0: features, settings (which check boxes need Apply), the known
  limitation with the measured numbers and the embedded-mode trade-offs, multi-monitor
  caveat, minimum Windows 10 1607, and what CI and the release workflow actually run (the
  release job repeats unit and PE checks only; behavioral checks run in CI on `main`).
- `version.h` -> 0.2.0. Full local verification of that build: 60 unit tests, 23/23
  integration checks, isolation guard clean.
- Upgrade rehearsal on a copy of the dev machine's live 0.1.x settings file
  (`--integration-test --settings <copy>`, scratch `m13/rehearse.ps1`): the 0.2.0 meter sat at
  exactly the running 0.1.6 meter's rectangle ([2,676,134,716] on the 1280x720 display);
  Classic position, Automatic colours, Automatic (Ethernet) adapter, bytes, KB/s floor,
  1 decimal, tray off, totals preserved (471.28 GB / 144.88 GB since 31/08/2026); the saved copy
  gained `SettingsVersion=2`, `Anchor=legacy`, `Embed=0`, `AllTaskbars=0`, `SpeedUnits=bytes`,
  colours `auto`, `[Network] Adapter=auto`; the live file was untouched.
- Pushed `main` (14 commits); CI run 37853022463 green: build + unit tests on VS 2026, PE
  checks, and all 20 behavioral checks on the runner. Start opened there too: overlay 0 of 553
  pixels with Start open, back 202/78/191 ms after it closed; embedded 553 of 553; Fullscreen
  step 6b asserted (the runner's shell went fullscreen); ResourceLeak flat in both modes.
- Tagged `v0.2.0` (annotated); release run 37853244379 published `WinNetMeter v0.2.0` with
  `WinNetMeter-v0.2.0-windows-x64.zip`, `WinNetMeter.exe` and both `.sha256` files.
- Deployed on the dev machine (scratch `m13/deploy.ps1`): downloaded the release exe and its
  checksum into a fresh directory, SHA-256 matched (`e45a2204...c651`), stopped 0.1.6 through
  its Exit command (it saved its totals), backed up the exe and settings as `*.0.1.6.bak`,
  replaced the exe and started it through `explorer.exe` (parent: explorer, as at logon). The
  0.2.0 meter came up at the same rectangle [2,676,134,716]; the Run value is unchanged; the
  live settings file migrated on 0.2.0's first save exactly as rehearsed.

### M14: vertical taskbars, upload-first order (2026-10-09)
- Reported after 0.2.0: on a taskbar at the left or right the meter was cut off (the 132 px
  two-line box was only shrunk to the taskbar's width); the status panel listed download
  above upload, unlike the meter and the settings.
- Order: status rows, the tray icon's lines and its tooltip are upload-first now.
  `CustomizationTotals` asserts the status order (fails on the 0.2.0 build).
- Vertical: `IsStackedMeterTaskbar` (vertical and narrower than the 132 px box) switches to
  a stacked meter: as wide as the taskbar, four centred lines, value over unit
  ("↑ 1.50" / "MB/s" / "↓ 230" / "KB/s"). The font is the user's, shrunk by
  `CreateFittingFont` (render.cpp, also usable elsewhere) until the widest possible lines fit:
  `FormatStackedSpeed` builds "prefix 8888.88" for the configured decimals, plus every unit.
  Sizing for the widest possible text, not the current one, keeps the font from changing as
  the speed changes. Floor about 6 pt (8 px at 96 DPI). The box height is 4 rows plus padding;
  anchors and offsets work along the length as before. Horizontal taskbars are unchanged.
- Tests: unit `TestStackedSpeedText`, `TestStackedMeterGeometry`, `TestFittingFont`;
  integration `VerticalTaskbar` (stand-in `Shell_SecondaryTrayWnd` along the left edge, as
  thick as the real taskbar; overlay and embedded): stacked size, text in both halves, none
  at the sides. Negative control without stacking: fails (132x120, not stacked). Note: pixels
  at the sides cannot prove text is not clipped, because DrawText clips inside the meter's
  padding; the fitting itself is what `TestFittingFont` asserts.
- The harness stand-in taskbar is now `WS_EX_TOPMOST`, like real taskbars, so an embedded
  meter in it is not hidden by other windows during pixel checks.
- Looked at (scratch `m14/look.ps1` + `grab.exe`): 48 and 40 logical px wide at 300%, 8 and
  10 pt, 1 and 2 decimals: centred and legible.
- Measured on the deployed 0.2.0 for planning: idle CPU 31 ms per 30 s (~0.1% of one core),
  private memory 3.5 MB, working set 21 MB (mostly shared system DLLs: shell32,
  windows.storage, combase), 2 threads, 39 modules.
- Gotcha: in `New-Object Type(a, b - c)` PowerShell binds the comma before the minus; compute
  arguments into variables first.
- Verified: build clean; 63 unit tests; 24/24 integration checks; isolation guard clean.

### M15: 0.3.0 (2026-10-09)
- CI went red on `AdapterSelection` (a docs-only push): it started 0.25 s after the previous
  check killed its instance and still saw it. `Wait-Process -Id` can return while a process
  is still being torn down. `Stop-TestApp` now waits on the process handle, and
  `Start-TestApp` gives stragglers up to 5 s (`Wait-NoRunningApp`).
- **Embedded by default.** `AppSettings::embedInTaskbar` defaults to 1, also for files
  without the key (new installs, 0.1.x). 0.2.0 wrote `Embed=0` into every file while
  embedding was opt-in, so files with `SettingsVersion=2` get 1 whatever they say; from
  `SettingsVersion=3` (0.3.0) an explicit 0 is respected. The overlay stays as the option
  and the automatic fallback. Harness: checks that exercise the overlay now pin `Embed=0`;
  `Embedded` starts from a file without the key, and also shows a real, painting fullscreen
  window (`ThreadWindow`, which replaced `FakeTaskbar`) and asserts the embedded meter is
  covered (0 pixels) and comes back. Measured first with a probe (`m15/fsprobe.cpp`): with a
  fullscreen app, 5286 -> 0 -> 5286 meter pixels in both modes, taskbar 100% covered.
- **Redraw skipping** (`PaintSlot`, `PaintedMeter` in `meter.cpp`): each meter window keeps
  what it last drew (destination, size, DPI, font, colours, text, and for a stacked meter the
  lines its font was fitted to) and skips the drawing when a render would draw the same.
  `WM_METER_REFRESH` (display, setting and `TaskbarCreated` changes now request it from
  `main.cpp`; `RequestMeterRefresh` had no callers before) forces a redraw, and nothing goes
  more than 60 s without one. Meter windows expose a paint count in the `WinNetMeter.Paints`
  window property (removed in `WM_NCDESTROY`). Measured with unchanged text (CPU cycles, two
  rounds each): idle 3.0-3.1 -> 1.6 M cycles/s, dragging a window 135-140 -> 61 M cycles/s.
  Process CPU time (15.6 ms ticks) is too coarse to show this; the idle meter text usually
  changes every second on a busy network anyway. New check `IdleRedraws`: 0 redraws in 3.5 s
  idle and during 30 window moves, a text change redraws, embedded too. Negative control:
  4 and 63 redraws.
- **ARM64.** `build.bat [x64|arm64]` (default: this machine's architecture) and
  `run_tests.bat` set MSVC up through `vcenv.bat`, which also rejects a target whose tools
  are missing (vcvarsall "initializes" a target even then; `cl` is asked). CI and releases
  build, unit-test, PE-check and package both architectures natively (`windows-11-arm`),
  and CI runs every behavioral check on both. The harness's `-Arch` makes the PE checks
  assert the machine type (AA64 / 8664); dumpbin is found on Arm hosts too. Release assets
  gain `WinNetMeter-<tag>-windows-arm64.zip` and `WinNetMeter-arm64.exe` (+ `.sha256`),
  published by a final job once both architectures are built; a manual (non-tag) run of the
  release workflow builds and packages without publishing, which is how it was rehearsed.
- Arm runner fixes found by CI (branch `ci-arm64`, deleted after): see Open items. The
  harness also ignored the app's rule for unusable taskbar parts: an empty `TrayNotifyWnd`
  (Arm image) is now treated as absent, as the app does, and `Anchors`/`Embedded` assert the
  far-end fallback instead. A "Prepare and Describe the Runner's Desktop" CI step prints the
  runner's screen, taskbar, tray parts, foreground and topmost windows.
- `.gitattributes`: batch files are checked out with CRLF (cmd.exe can miss labels in LF
  files, and `vcenv.bat` jumps to one).
- Contract change, deliberate: `DuplicateUi` compared the instance's total top-level window
  count before and after a second launch, and failed once on the Arm runner (passing twice
  before): Windows creates helper windows for a thread when it likes (IME ones, for
  instance). It now requires WinNetMeter's own windows (classes `WinNetMeter*`) to be
  unchanged and prints any other change.
- Gotchas: PowerShell's `$pid` is read-only (an automatic variable); hex literals above
  0x7FFFFFFF are negative Int32s (`0x90000004`); a window on a thread that does not pump
  messages is never painted, so it proves nothing in pixel checks.
- Verified: 63 unit tests; 25 integration checks locally (x64); CI on branch `ci-arm64`
  (before the `Embedded` fullscreen assertion was added) green on both architectures (22
  behavioral checks each; ARM64 StartMenu: overlay 0 of 550 pixels with Start open, embedded
  575 of 575).
- CI on `main` (run 37863782459, commit 8585611) green on both architectures, 22 behavioral
  checks each. StartMenu: overlay back 121/142/149 ms after Start closed (x64), 35/66/54 ms
  (ARM64); embedded meter fully visible over Start on both. IdleRedraws: 0 redraws idle and
  during window moves on both. `DuplicateUi` on Arm printed the window that used to break it:
  `MSCTFIME UI` (text-input helper) appeared during the second launch.
- Tagged `v0.3.0`; release run 37864055528 built and packaged both architectures, then
  published `WinNetMeter v0.3.0`. Downloaded and checked every asset: all four `.sha256`
  files match, `WinNetMeter.exe` is x64 (8664) and `WinNetMeter-arm64.exe` ARM64 (AA64), both
  0.3.0; both ZIPs hold `WinNetMeter.exe`, `README.md`, `LICENSE`.
- Upgrade rehearsal on a copy of the live settings (`m15/rehearse030.ps1`; the owner had by
  then switched 0.2.0 to embedded and the left edge): the 0.3.0 meter embedded at exactly the
  running 0.2.0 meter's rectangle, [12,2028,408,2148], no overlay; settings and totals kept;
  the saved copy became `SettingsVersion=3` with `Embed=1`.
- Deployed (`m13/deploy.ps1`, now also reporting embedded meters): release exe downloaded and
  its SHA-256 matched (`a283fc8b...dcb8`), 0.2.0 exited through its Exit command, backups made,
  0.3.0 started through Explorer: embedded at [12,2028,408,2148], Run value unchanged; the live
  file migrated to `SettingsVersion=3` (`Embed=1`) on 0.3.0's first save.

### M16: audit fixes, 0.3.1 (2026-11-15)
Fixes for every item of "Audit findings (2026-11-14)". Written on Linux without a Windows
toolchain: nothing here was built or run locally; CI, dispatched on the session branch, was
the first build and test run (results at the end of this entry).
- **Session end:** `WM_ENDSESSION` (wParam TRUE) saves the settings, totals and any
  debounced edit. Check `SessionEnd`: a typed prefix is on disk when `WM_ENDSESSION` returns
  (fails without the handler: nothing saved); Exit ends the process with code 0 after saving
  a pending edit (the first graceful-exit check).
- **Unreadable settings file:** `LoadSettingsCustom`/`LoadSettings` now return false when
  the file exists but cannot be opened (retries for ~0.5 s: 50/100/150/200 ms). `main.cpp`
  then runs on defaults, never saves (`PersistSettingsNow` refuses), and says so once when the
  window opens (own message). Unit `TestUnreadableSettings` (exclusive holder); check
  `UnreadableSettings` (file locked at launch, then freed; a live change and `WM_ENDSESSION`
  must leave it byte-identical; one dialog on open).
- **Run key:** Apply writes it only when the box differs from the registry, and the command
  compares without case (`IsSameStartupCommand`, `CompareStringOrdinal`). Unit
  `TestStartupCommandComparison`; `Preferences` now also asserts that an Apply leaves another
  copy's entry alone (deleted it before).
- **Mirrored (RTL) taskbars:** `IsTrayAtStart` (horizontal, tray centre left of the taskbar
  centre) mirrors the anchors: beside the tray = right of it, after the apps = left of the
  first button, left edge = the start of the taskbar (its right end). Offsets stay left to
  right. `MirrorTrayArea` reserves at the left end for a mirrored primary and never the whole
  taskbar. Unit tests extended (mirrored cases; the old code reserved all 1920 px). Still not
  run on a real RTL Windows.
- **Click-through background:** the meter background is drawn at alpha 1 (`ApplyOverlayAlpha`
  gained `minimumAlpha`), so the whole box takes clicks. Contract change, deliberate: clicks
  on the meter box no longer reach the taskbar behind it (README says so). Check `MeterClick`
  double-clicks the background with real input (`SendInput`, absolute, cursor restored in the
  same input stream), overlay and embedded.
- **Tray icon:** `UpdateTrayIcon` falls back to `NIM_ADD` when `NIM_MODIFY` fails, every tick
  until it works; it rebuilds the icon only when its picture changes (DPI, compact texts,
  colours) and calls the shell only when the picture or tooltip changes. **No check covers
  the fallback** (the shell cannot be made to refuse an add from a test); `ResourceLeak` still
  covers the icon lifetime.
- **Smaller:** the repository link opens on `STN_CLICKED` only (untested: it would open a
  browser); the font dialog is limited to 4-72 pt (`FONT_SIZE_MIN/MAX`, shared with loading)
  and Cancel no longer saves (untested: modal common dialog); a second launch posts
  `WM_OPEN_FROM_METER` after `AllowSetForegroundWindow` (check `SecondLaunch`: a pending save
  failure is reported, which `ShowWindowAsync` skipped); a failing live or debounced edit is
  reported at once while the window is open, once until a save succeeds (`SaveFailureDialog`
  extended); `FormatBytes` goes to TB (unit `TestByteTotals`); README build requirements.
- **Hardening:** `build.bat` adds `/guard:cf` (compile and link), `/DEPENDENTLOADFLAG:0x800`,
  and `/CETCOMPAT` on x64. `StaticRuntime` asserts Dynamic base, NX, CFG and (x64) CET from
  `dumpbin /headers`; `Imports` reads `DependentLoadFlags` from the PE load config
  (`DependentLoadFlags` in the harness) and asserts 0x800.
- **Release pipeline:** `ci.yml` is also a reusable workflow; `release.yml` runs it first, so
  a tag cannot publish a commit that fails any check. Workflow permissions are read-only, the
  publish job alone gets `contents: write`. `timeout-minutes` on every job. Dependabot
  (`.github/dependabot.yml`) updates the actions weekly.
  Not done: pinning actions to commit SHAs (no way to look the SHAs up from this session
  without reading other repositories); artifact attestations (would only run on a real tag,
  so untestable before the release; GitHub shows asset digests natively). The README now
  says what the `.sha256` files do and do not prove.
- **Version:** `main.cpp` `static_assert`s that `WINNETMETER_VERSION` and
  `WINNETMETER_VERSION_STRING` agree (checked with clang on Linux: matching accepted, five
  kinds of mismatch rejected); `Metadata` also compares the PE's numeric file version.
- **Hooks:** the WinEvent hooks are installed only while an overlay exists (`UpdateHooks`,
  called by `SyncMeters`), so embedded mode no longer wakes the meter thread on every window
  move. Covered by the existing overlay checks (Fullscreen, ForegroundZOrder, StartMenu) that
  depend on the hooks; nothing asserts their absence.
- Harness: `[NullString]::Value` in `prepare_ci_desktop.ps1` and `describe_desktop.ps1`.
- Version 0.3.1 (no settings format change; `SETTINGS_VERSION` stays 3).
- Verified (CI only): run 43762058584 on `34da0a2`: builds with the hardening flags, unit
  tests and PE checks (CFG, CET on x64, DependentLoadFlags 0x800, numeric version) green on
  both architectures; behavioral checks failed in two places, both test bugs: a posted IDOK
  does not close an OK-only MessageBox (the old `SaveFailureDialog` never waited for it to
  close, so this was latent), and `UnreadableSettings` looked for an overlay although a
  session on defaults embeds. Fixed in `f3214ef` (`Close-Dialogs` posts IDCANCEL). Run
  43762596682 on `f3214ef`: everything green on x64 and ARM64, 26 behavioral checks each,
  including `SessionEnd`, `UnreadableSettings`, `SecondLaunch` and `MeterClick` (real
  double-click on the meter background opened the window, overlay and embedded).
- **Negative controls were not run** for the new checks (that needs the old build on Windows).
  By reasoning: `SessionEnd`, `UnreadableSettings`, `SecondLaunch`, the `Preferences` and
  `SaveFailureDialog` additions each assert something the 0.3.0 code does not do. For
  `MeterClick` it depends on hit testing at alpha 0, which is documented but not observed here.
- Not done on real hardware: an actual shutdown, an RTL Windows, a refused tray-icon add.
- That session could not push the `v0.3.1` tag (HTTP 403); it was tagged and released from
  the dev machine on 2026-11-17, after `.\build.bat` (clean) and `.\run_tests.bat` (ALL TESTS
  PASSED) there; PR 5 was fast-forwarded into `main`. `release.yml` now runs the full CI before
  building and publishing. Release run 44020407253: the first attempt failed one ARM64 check,
  `CustomizationTotals` ("Downloaded total was not reset"), which had passed on the same commit
  twice; a re-run of the failed job passed and published. Cause: the check slept a fixed 200 ms
  after confirming the reset, then read the INI once, while the app saves only after
  `MessageBoxW` returns. Fixed after the release: it polls with `Wait-IniInt` / `Wait-IniString`
  (same assertions). The app's reset path did not change.

### M17: fourth audit, usability and size (2026-12-22, released in 0.4.0)
Audit of `beaad4b` on the dev machine: all source read, `cl /analyze` and an AddressSanitizer
build of the unit tests (both clean), every check run, and cost, size and behaviour measured.
Each defect below was reproduced on the old exe before it was fixed.

**Fixed**
- **Text cut off in the meter.** Long prefixes lost their end ("Download:" at 10 pt lost the
  "/s") and fonts from about 14 pt lost the bottom of "/", "p" and the arrows; 30 pt was
  unreadable. Now the box widens for the widest line these settings can give
  (`CalculateMeterBox(..., textWidth)`), growing away from what it is anchored to, and
  `CreateFittingFont` also fits the *height of the letters* (measured per glyph,
  `GetGlyphOutlineW`) into half the box. `PlaceLineInRow` keeps a line where it was unless
  that would cut it, then moves it as little as possible. The box stays 40 logical px high.
  One font cache serves both layouts (`GetMeterFont`); the stacked layout is unchanged.
  Tried first and rejected: limiting the font's em height and letting lines overhang only at
  the top. A probe showed that it still cut 1-5 px at the top in 79 of 972 setups and moved
  text that had never been cut.
- **Right-clicking the meter did nothing**, and with the tray icon off (the owner's setup) the
  only way to Exit was through the window. It now opens the menu the tray icon has
  (`ShowAppMenu`, on the UI thread: the meter thread only posts `WM_MENU_FROM_METER`). "Show
  taskbar meter" is greyed out while there is no tray icon. The entry was called "Show
  Taskbar Widget".
- **Enter and Esc did nothing in the window**, although Apply is drawn as the default button.
  Enter applies, Esc closes (`DM_GETDEFID`, `IDCANCEL`).
- **The window could open out of sight**: where it had been left on a monitor that is gone, or
  with its buttons under the taskbar. `MoveIntoWorkArea` when it opens.
- **Adapter list**: 17 entries on this machine, 14 of them internal ("Local Area Connection*
  3", Teredo, 6to4). `IsHiddenAdapter` leaves out those named with an asterisk or not present,
  unless they have carried traffic; here that is exactly the set `Get-NetAdapter` hides. CI's
  machines have Hyper-V and showed one more kind, the inside of a virtual switch ("vSwitch
  (nat)"; WSL and Docker create one too): recognized by name, same traffic rule. Windows' own
  mark is NCF_HIDDEN (0x8) in `Characteristics` of the adapter's driver entry in the registry.
  It agrees with `Get-NetAdapter` here, but would cost a registry lookup per adapter. A
  chosen adapter that is away was shown as an empty box, now as "Not connected: <name>"; it
  stays chosen. An adapter choice that cannot be saved is reported like any live change.
- **`ResourceLeak` failed 2 of 9 runs** ("User objects changed (overlay): 70 -> 69"). Not
  a leak: any foreground change starts the overlay's 0.8 s re-raise timer, and a timer is a
  USER object (reproduced 3 of 3 with `NotifyWinEvent`). The check now takes its USER counts
  when two readings 0.9 s apart agree; the exact-equality assertion is unchanged.

**Smaller and cheaper**
- **Exe 496 KB -> 372 KB** (496,128 -> 371,712 bytes). `icon.ico` 208,778 -> 99,042 bytes: the
  64-128 px images are stored as PNG and the 256 px one was re-encoded; 16-48 px keep their
  original bytes. Compared through `LoadImage` at 11 sizes, 16 to 256: 0 pixels differ. (The
  file is therefore no longer byte-identical to upstream's; the README credit says so.)
  `build.bat` compiles with `/O1` instead of `/O2` (16 KB).
- `/O1` alone made `ApplyOverlayAlpha`, the only hot loop, twice as slow (233 -> 477 kcycles
  for a 396x120 meter). It now skips background pixels, most of the meter: 143.
- Decoding a PNG icon keeps `windowscodecs.dll` loaded (+2 modules, about +0.9 MB working set,
  only above 150% scaling), so the window class gets its icon when the window first opens, not
  at start. `WindowStyles` asserts both halves.
- **CPU per one-second tick about 25% lower** (embedded, owner's settings, `QueryProcessCycleTime`
  over 10 s, two rounds each): text changing every second 3.7-4.0 -> 2.8-3.0 Mcycles, constant
  2.4-2.6 -> 1.8-1.9. An embedded meter no longer asks Explorer where the taskbar is
  (`SHAppBarMessage(ABM_GETTASKBARPOS)`, 130 us, the costliest call of a refresh); it reads the
  taskbar window, as secondary taskbars always did (`ReadTaskbarWindow`). The primary *overlay*
  still asks: "is it shown" from the monitor's edges is wrong for an auto-hidden primary with
  another monitor below it. Private memory (2.2-2.3 MB) and modules (29) are unchanged.

**Tests**
- Unit: `TestHiddenAdapters`, `TestMeterTextWidth`, `TestMoveRectInside`, `TestTextInk` (measured
  ink against what GDI draws, 300 font, size and row combinations). `CreateFittingFont` returns
  a `FittedFont` now; the assertions in `TestFittingFont` are the same.
- New checks: `MeterMenu` (real right-click, overlay and embedded, then the tray's menu),
  `Keyboard`, `WindowPlacement`, `MeterText`. Extended: `AdapterSelection`, `SaveFailureDialog`,
  `WindowStyles`.
- **Negative controls were run**, against a build of `beaad4b`: all of these fail there, each
  with the message meant for its defect, except `WindowStyles`, whose new assertion only matters
  with a PNG icon: it fails on such a build that loads the icon at start. A check stops at its
  first failure, so for `AdapterSelection` that is the hidden adapters; its "Not connected" part
  was compared with a screenshot of the old window instead (an empty box).
  `ResourceLeak` with a faked foreground change every 2.5 s: old check 3 of 4 failed, new 4 of 4
  passed, same exe.
- Verified on the dev machine (x64, 300% scaling): `.\build.bat` exit 0, no warnings;
  `.\run_tests.bat` ALL TESTS PASSED (73); all 33 integration checks pass (30 behavioral in 46 s,
  3 PE), twice; `ResourceLeak` 8 more times, all passed.
  The meter was captured with a constant text before and after: with the owner's font settings,
  the defaults, 8 pt and 12 pt italic, 0 of 47,520 pixels differ. In 4,320 combinations of font,
  style, size, DPI and taskbar height, a probe found letters cut off in 2,214 before, 0 now.
- CI runs of PR 6 (x64 and ARM64, 100% scaling). Build, unit tests and PE checks passed in all of
  them. What failed was one behavioral check each time:
  1. 51081709657, on `313806d`: `AdapterSelection` on both, the "vSwitch" entry above. A defect,
     fixed in `084533c` and confirmed there on both architectures.
  2. 51083908991: `CustomizationTotals` on x64, "Meter reset changed persistent totals". The app
     adds real traffic to the totals from two seconds after its start, and the check compared
     them after that. It now measures no traffic (`$noTraffic`, an adapter that does not exist).
  3. 51085599011: `IdleRedraws` on ARM64, redrawn 3 times in 3.5 s. It passed in the other 23 of
     24 job logs back to 0.3.0. Most likely another program's tray icon: in run 4 the meter moved
     32 px during a measurement. The check uses `$noTraffic` too, and repeats a measurement that
     had paints, twice at most. The limit is still 0 paints, but a later attempt may reach it.
  4. 51087917961: `AdapterSelection` on x64, "Adapters missing from the list: Ethernet 4". CI's
     machines get that adapter soon after they start. The app and `Get-NetAdapter` read the same
     status, so they differ only if they look at different times. The app fills the list when it
     is opened; the check now does that first, and a difference has to last three attempts.

  Failures 2-4 were in the checks, not in the app: they took the machine to be quiet (see "Dev
  machine and CI notes"). `Anchors` and `AllTaskbars` did too, and now read the tray again while
  they wait. Reproduced here with the old checks (a delay and a ping; settings messages; an entry
  taken out of the list), all three pass with the new ones. Builds broken on purpose still fail
  them: no skip in `PaintSlot`, a rule that hides "Wi-Fi", a rule that hides nothing.
- Not tested for want of a second monitor: a monitor that really goes away (the check moves the
  hidden window instead), and whether the hidden window rescales when its monitor's DPI changes.
- No new settings key; `SETTINGS_VERSION` stays 3. Released with M18 as 0.4.0 rather than 0.3.2,
  because the menu, the keys and the adapter list change what users see.

### M18: an app icon of its own (2026-12-22, released in 0.4.0)
- `src/icon.ico` was NetworkMonitorLite's logo: another project's name, readable from 64 px up,
  and pure white, so invisible on a light title bar. It is now an original picture: a white up
  arrow and a white down arrow on a blue (`#1769D1`) rounded square, no text. The owner chose it
  from three candidates shown at 16-256 px on white and black (the others: an orange and a blue
  arrow without a tile; a dark tile with small arrows and speed bars).
- Geometry, on a 16-unit grid: tile 0-16 with corner radius 3.5; arrows 6 wide (x 2-8 and 8-14),
  y 3-13, head 4 high, shaft 2 wide. Every size was drawn on its own with the arrow edges rounded
  to whole pixels, not scaled down, so the shafts are sharp at 16 px. The script was a throwaway.
- Same sizes and format as M17: 16, 24, 32 and 48 px as 32-bit BMP, 64, 72, 96, 128 and 256 px as
  PNG. Flat colors compress well: 99,042 -> 23,438 bytes, exe 371,712 -> 296,448 bytes.
- No code or test changed; resource ID 1 stays. The README credit no longer mentions the icon.
- Verified on the dev machine (x64, 300% scaling): `.\build.bat` exit 0, no warnings;
  `.\run_tests.bat` ALL TESTS PASSED; `Metadata` and `WindowStyles` pass; a `PrintWindow` capture
  of an isolated test instance shows the icon in the settings window's title bar. The other
  integration checks were not run again. The deployed copy was not touched.
