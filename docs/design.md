# Design Notes

FlitzZip's interface is intentionally dense, calm, and operational. The app is
not a landing page: the first screen is the queue and job surface.

## Current Interface

The current Win32 implementation defines the maintained visual design:
left navigation, queue/work surface, persistent GPU status, Security,
History, System, and Settings pages. It keeps rendering native rather than
using bitmap UI assets, so the app remains crisp at 4K+ and high DPI.

## Brand Source Of Truth

`resources/brand/flitzzip-logo.svg` is the single canonical FlitzZip logo
source. The app icon and in-app stacked mark must be generated from the SVG
geometry instead of being redrawn independently:

- `tools/generate_app_icon.ps1` renders `resources/app/flitzzip.ico` from the
  canonical SVG.
- CMake runs `tools/generate_brand_logo_header.ps1` to generate the Win32
  vector-geometry header used by the app renderer.
- `tools/verify_brand_assets.ps1` checks that the SVG has the canonical mark,
  the icon is current, and the app renderer depends on generated geometry.

Do not add product logo bitmaps or alternate hand-drawn marks. Any visual change
to the mark starts in the canonical SVG and is regenerated through the tooling.

The README uses separate [light](brand/flitzzip-cover-light.svg) and
[dark](brand/flitzzip-cover-dark.svg) documentation covers. They reuse the
canonical three-layer mark, with outlined Segoe UI Bold lettering and no
tagline or underline. These covers are not inputs to app branding or packaging.

Superseded concept boards remain in Git history and local review artifacts.
They are not current product screenshots. Future changes must preserve the compact enterprise
shell, brand-only top bar, icon rail, page-specific forms/tables, Queue-local
Add files/Add folder/Clear actions, bottom GPU status strip, and explicit opt-in
security controls. Visual changes are not complete until `tools/gui_smoke.ps1
-Configuration Release` captures every page and those screenshots are reviewed
against these layout requirements and the prior executable's actual appearance.

## Interaction Rules

- Settings that can change security behavior are explicit toggles.
- Microsoft Defender scanning and SHA-256 hashing remain off until the user opts
  in.
- Overwrite remains off by default. On Extract, **Ask before overwriting** checks
  the selected archives' actual destination folders on the background worker.
  Unrelated files and reusable directories do not prompt. For a known match,
  the dialog gives the number of matching files and shows the first path.
  A format without an inventory reader asks for permission when its output
  folder contains items or cannot be confirmed empty. A blocked root or member stops the checked batch before writing.
  Approval applies to that extraction only.
- Extract's **Preview** reads the selected archives on the owned worker.
  Each archive has a row for its actual batch destination, and its visible
  member rows report the same destination states as the CLI. The view retains
  bounded member/path data across the selection and reports any display limit.
  Close it with Back or Escape. Queue or destination changes during inspection
  discard the stale result. Extraction checks current paths again.
- Windows accessibility clients can open Extract directly from Queue through the
  named navigation buttons. Add files and Add folder open the Queue pickers
  through the same commands as the keyboard and pointer. Each ordinary page exposes the same eight buttons
  and their on-screen bounds. A running operation disables navigation to other
  pages. Preview and confirmations expose their own controls.
- Windows accessibility clients can invoke Preview and Back, read each retained
  archive or member, and select a row. Its full name, kind, size and destination
  status match the painted details. Keyboard and mouse selection emit focus and
  selection events. Closing the preview disconnects its previous children.
  On the Extract form, the Destination control reports the actual folder and Start runs
  the usual destination check. During inspection or extraction the form exposes
  Stop. Requests held across completion or cancellation expire. The confirmation exposes the number of matches and
  the full first path. Cancel initially has focus. Allow applies only to the
  displayed request, including when a client retains a button from an earlier dialog.
  The native UI Automation fragment and MSAA client share this view. Buttons
  expose Invoke and inventory rows expose SelectionItem, including offscreen rows.
- Batch extraction plans all per-archive directories before writing. Names that
  compare equal under Windows ordinal case-insensitive comparison receive
  distinct numeric suffixes, including Unicode case pairs and existing suffixed
  names. Each component fits the Windows 255 UTF-16-unit limit without splitting
  a surrogate pair. Single-archive extraction preserves the selected root.
- File-picker selections are admitted completely before changing the Queue.
  More than 4,096 paths, malformed shell results and excessive path text fail
  visibly without silently dropping selected files.
- Work starts on a background thread and updates progress through coalesced
  repaint requests.
- Text is ellipsized or wrapped instead of overflowing.
- Every visible preference must reach a supported production behavior. Solid
  mode, timestamp policy and source deletion are not configurable features in
  the current adapters; the former no-op controls and deletion-confirmation
  preference have been removed. The former Memory policy selector likewise
  had no production consumer; resource admission remains automatic rather than
  presenting unsupported speed/memory choices. Old saved keys are ignored and
  omitted on the next Apply, never promoted into newly destructive behavior. Compression keeps
  its source files; archive metadata follows each format's existing contract.
- The applied `Show operation summary` preference is captured when an archive
  job starts. After success, failure, or cancellation, it opens History with
  that job's latest primary result selected and visible, clearing filters that
  could hide it. Auxiliary hash/scan rows remain available without replacing
  the primary result. Disabling the preference preserves the current page;
  recording results in History is independent of automatic presentation.
- The applied global destination-opening preference and the Extract page's
  extraction-specific preference are captured before job launch, including
  before overwrite confirmation. Either preference enables opening for Extract;
  compression uses the global preference. Only complete success dispatches one
  folder-opening request on the UI thread. Failed or cancelled jobs never open
  a destination, and a batch extraction opens its common destination once.
  Shell-opening errors are logged without changing the completed archive result.

## Compact Layout Foundation

Compress, Extract, and Settings share pure layout helpers with their hit tests.
Compress reflows its lower controls into two columns below 730 client DIPs;
Extract and Settings balance their columns below 1086 client DIPs. Native font
and control sizes are retained. Geometry tests cover 448 size/DPI combinations
per form, including both sides of the reflow boundaries and 100%-300% DPI.

Dropdowns fit complete rows inside the content viewport. Overflow uses bounded
wheel scrolling and arrow bands; keyboard navigation reveals its selected row.
Every create-format option remains selectable. Metric cards measure wrapped
detail text with the selected native font before reserving graph space; sample
counts, timing, and graph-series positioning logic are unchanged.
Unavailable or nonfinite counter samples leave gaps in the plotted series.
Their original timeline positions remain reserved, so a missing measurement
cannot appear as observed zero utilization or connect unrelated observations.
Disk busy time, reads and writes preserve availability independently: a failed
counter displays `Unavailable` while valid sibling measurements remain visible.
Each I/O sample retains its logical-drive identity. Changing drives cannot
relabel another drive's current values or connect its historical graph samples.
CPU readings also preserve availability. Their counter baselines belong to each
sampler, so a failed read cannot stretch CPU ticks across a shorter clock interval.
Startup, counter restarts and recovery leave gaps until a valid interval exists.
System CPU uses Windows' `Processor Information(_Total)` counter across processor
groups; the process sampler normalizes by the active processor count across all
groups. No measurement silently substitutes the primary group's utilization for
system-wide utilization on machines with more than 64 logical processors.

GUI smoke captures all eight pages at both the normal 1200-by-760-DIP client
size and a programmatically resized 960-by-600-DIP test size at the host's
actual DPI. It verifies popup selection through wheel, arrows, and keyboard,
saves real settings, and restores the pre-test settings snapshot. The fixed-style
window now chooses its size from the monitor work area, within these tested
minimum/preferred dimensions. This does not enable unrestricted user resizing
or establish support for untested monitor configurations; see `docs/portability.md`.

## Persisted Settings

Settings are one UTF-8 JSON object, limited to 64 KiB and 64 container levels.
An optional UTF-8 BOM is accepted. The
[Windows JSON implementation](https://learn.microsoft.com/en-us/uwp/api/windows.data.json.jsonobject)
decodes the
document once; only typed top-level values can affect preferences. Nested keys,
key-looking string values and malformed boolean prefixes cannot enable overwrite
or change GPU policy. Unknown fields are ignored, and absent or incorrectly typed
known fields use their documented defaults. Duplicate keys follow the platform's
documented last-value rule. Whole numbers must fit an `int` before the setting's
own bounds are applied.

Invalid encoding, malformed documents, oversized content and read failures stop
settings loading and are reported through the existing startup status/log path.
Startup does not rewrite a file that failed to load. The parser releases its
local Windows Runtime objects before balancing apartment initialization; parsed
settings retain ordinary C++ values and no COM ownership. Activation requires the
registered OS implementation and does not search for replacement DLLs. Existing schema and
predecessor-file migration remain supported.

Saving uses a unique private staging file and the core publication transaction.
Writes, flushes and close must succeed before replacement. Failed saves preserve
the previous settings file; no shared `.tmp` filename is truncated or removed.

## Queue Metadata

Queue size/type cells and Extract/Verify candidate selection use display-only
metadata snapshots. `QueueMetadataCache` performs filesystem status and size
queries on one lazy background-priority thread, never during painting or
button eligibility checks. Archive jobs still open and validate their sources
independently; a cached file classification is not authority to extract it.

Extract shows **Checking selected archives...** while any checked archive
candidate awaits its first classification. Preview and Start become available
when the complete selection contains a regular archive file. Unchecking a
pending row lets the user proceed with the remaining files. The archive field,
keyboard controls and job capture use the same queue order.

Membership is bounded by the 4,096-row Queue limit. Repeated requests for the
same path share one pending read. Removed rows lose pending work, and an
in-flight result cannot populate a later row with the same path. Existing
snapshots remain visible during refresh; pending rows show `...`, and missing
or inaccessible metadata is explicit. A requested snapshot becomes eligible
for refresh two seconds after completion. This is not a promise of two-second
filesystem latency: a refresh requires another display request, and shutdown
joins any current OS metadata query.

File type changes invalidate the separate bounded folder-size task. Recursive
folder totals retain their existing queue-lifetime caching behavior; changes
deep inside a folder are not a live filesystem-watch feature. Tests cover
blocked reads, deduplication, removal/re-addition, failures and retry, real
file resize/delete/recreation, and candidate ordering/ticks/type filtering.
These are responsiveness and lifecycle checks, not codec speed benchmarks.

Folder totals include ordinary files and exclude reparse targets. An inaccessible
child invalidates the total instead of silently displaying a smaller partial size.
Cancellation, entry/depth/time limits and metadata-query failures also display `--`.
The traversal is shared with direct tests using real access-denied directories and
junctions; the owning background worker contains exceptions from optional metadata work.
Cache lookup, completed-result publication and invalidation borrow existing native
path strings and do not allocate. This preserves the nonthrowing worker callback
boundary under allocation failure. New entries still acquire their owned storage
before admission, with rollback when insertion fails.

## Performance Monitor Contract

References checked on 2026-06-18:

- Windows Task Manager overview:
  <https://learn.microsoft.com/en-us/shows/inside/task-manager>
- Windows Performance Counters:
  <https://learn.microsoft.com/en-us/windows/win32/perfctrs/performance-counters-portal>
- PDH sampling guidance:
  <https://learn.microsoft.com/en-us/windows/win32/perfctrs/collecting-performance-data>
- DWM drawing best practices:
  <https://learn.microsoft.com/en-us/windows/win32/dwm/bestpractices-ovw>
- Double-buffering rationale:
  <https://learn.microsoft.com/en-us/dotnet/desktop/winforms/advanced/how-to-reduce-graphics-flicker-with-double-buffering-for-forms-and-controls>

The System page uses Task Manager-style history cards: a current value, short
explanatory detail, a subtle grid, scale/time labels, and a bounded
ring-buffer graph with a filled trend plus a crisp line. The visible cards are
total system CPU usage, total used system RAM, selected fixed-drive total I/O
activity, and total system GPU engine utilization. Current values must remain
visible alongside graphs; a graph without the live number is a regression. The
I/O card includes a compact fixed-drive selector and excludes optical,
removable, network, unknown, and other non-fixed volumes.

The runtime, acceleration policy, and device architecture occupy a compact,
unframed status band. The monitor follows immediately below, with individual
metric cards but no enclosing decorative panel. Rendering and dropdown anchors
share `src/app/system_layout.hpp`; geometry tests cover 100%-250% DPI and
multiple content bounds. Those rectangle tests are not proof of full-app
small-screen support: the fixed-window limitation in `docs/portability.md`
still applies, and screenshots must be inspected at the actual tested DPI.

Sampling is deliberately bounded. The refresh-interval dropdown offers exactly
1, 3, 5, and 10 seconds, maps directly to the Win32 timer interval, and re-arms
the timer when changed. CPU values use total-system and process-dedicated
counters. I/O uses Windows PDH `LogicalDisk` counters for the selected fixed
drive: the graph and headline value show `% Disk Time`, while the detail rows
show total read and write byte rates. GPU engine utilization uses Windows PDH
when available; VRAM uses throttled HIP device queries so the monitor does not
create device chatter or interfere with compression.

Rendering must stay native, crisp, and low-overhead: no blurred backgrounds, no
bitmap graph assets, no unbounded animations, no full-window transparency, and
no polling faster than the selected interval. `tools\gui_smoke.ps1` must keep
opening the refresh-interval dropdown, capture the expanded menu, and assert that
the performance monitor region contains the expected graph color families.
Smoke also selects every refresh interval, requires a newly appended command
result, and saves the non-default interval through Settings to verify the
persisted value. The fixed-drive selection must report the drive actually
chosen. Screenshot color variation alone does not prove a dropdown was opened
or its selection reached the application.
