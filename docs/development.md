# Development

How to build, run and test Keek. The Dolphin side is in [dolphin-shortcut.md](dolphin-shortcut.md).

## Requirements

Keek is a previewer for Dolphin, not for one distribution. It needs:

- **KDE Plasma 6 with Dolphin.**
- **Qt 6.8 or newer** and **KDE Frameworks 6.23 or newer**, the minimums `CMakeLists.txt` asks for. KDE Frameworks 6.23 brings KConfig's constructor that reads from a `QIODevice`. The oldest versions CI builds with are Qt 6.10 and KDE Frameworks 6.24, on Ubuntu 26.04, so Qt 6.8 and 6.9 and KDE Frameworks 6.23 are untested.
- **Wayland** is the main target. The code has an X11 path, where it skips the Wayland activation token, but X11 has not been tested.

**Tested on** Fedora 45 with Plasma 6.8, Dolphin 26.12, KDE Frameworks 6.33 and Qt 6.12. CI builds and tests in `fedora:45` and `ubuntu:26.04` containers. Any distribution with the versions above should work; the Dolphin and KDE Frameworks versions matter more than the distribution, because they decide the shortcut file, the service-menu folder and KIO's behaviour.

Fedora:

```bash
sudo dnf install cmake ninja-build extra-cmake-modules \
  qt6-qtbase-devel qt6-qtdeclarative-devel qt6-qtpdf-devel qt6-qtmultimedia-devel \
  kf6-kwindowsystem-devel kf6-kio-devel kf6-syntax-highlighting-devel \
  kf6-kcoreaddons-devel kf6-kdbusaddons-devel kf6-karchive-devel kf6-kirigami md4c-devel
```

Ubuntu 26.04, with Qt 6.10 and KDE Frameworks 6.24. CI builds and tests with these packages, but nobody has tried Keek in Dolphin on a Kubuntu desktop yet.

```bash
sudo apt install cmake ninja-build extra-cmake-modules \
  qt6-base-dev qt6-base-dev-tools qt6-declarative-dev qt6-declarative-dev-tools \
  qt6-pdf-dev qt6-multimedia-dev qt6-image-formats-plugins \
  libkf6windowsystem-dev libkf6kio-dev libkf6syntaxhighlighting-dev \
  libkf6coreaddons-dev libkf6dbusaddons-dev libkf6archive-dev libkf6config-dev \
  libmd4c-dev libmd4c-html0-dev \
  qml6-module-org-kde-kirigami qml6-module-org-kde-breeze \
  qml6-module-qtquick-controls qml6-module-qtquick-layouts qml6-module-qtquick-shapes \
  qml6-module-qtquick-window qml6-module-qtquick-templates qml6-module-qtqml-workerscript \
  qml6-module-qtquick-pdf qml6-module-qtmultimedia qt6-svg-plugins \
  clang-format qdbus-qt6
```

Other distributions are untested. Add a package list here once Keek has been built there.

At run time Keek also uses `kf6-kirigami` for the Keek window and `qqc2-breeze-style` for the Breeze look of Qt Quick Controls (`keekd` falls back to `org.kde.breeze` when no `QT_QUICK_CONTROLS_STYLE` is set and the module is installed). Both ship with a Plasma desktop.

The tests also need `dbus-run-session`, `kwin_wayland`, `dolphin` and `qdbus-qt6`. They ship with a Plasma desktop.

## Build and test

Run both from the repository root:

```bash
cmake --workflow --preset build
cmake --workflow --preset test
```

- **`build`** configures and compiles into `build/`. The programs land in `build/bin/`.
- **`test`** does the same and then runs every automated test.
- **Configure prints `fatal: no upstream configured for branch`** on a branch that has not been pushed. It comes from a KDE build module looking for translations and is harmless.

To run one group of tests, or the QML linter:

```bash
ctest --preset dev -L unit
ctest --preset dev -L offscreen
ctest --preset dev -L session
ctest --preset dev -L dolphin
cmake --build --preset dev --target all_qmllint
```

To format the C++ code, which needs `clang-format` from the `clang-tools-extra` package:

```bash
cmake --build --preset dev --target clang-format
```

## Make shortcuts

The `Makefile` gives short names to the commands on this page. `make` lists them.

| Command | What it does |
|---|---|
| `make build` | Builds Keek. |
| `make dev` | Builds Keek, stops the running daemon and runs the new one until Ctrl+C. See "Trying a build in Dolphin". |
| `make test` | Builds and runs every test. |
| `make test-one T=zoom` | Builds and runs one test. |
| `make check` | Formats the C++, lints the QML and runs the `unit` tests. Quick enough for before a commit. |
| `make format`, `make lint` | Formats the C++, or lints the QML. |
| `make screenshots` | Renders every sample file to one page. |
| `make clean` | Deletes the build folder. |

There is no `make install`, because a copy under `~/.local` hides the Fedora package, and no `make release`, because a release has more steps than one command.

## Trying a build in Dolphin

`make dev` does this. Keep the packaged Keek installed and run the new daemon by hand. Dolphin's Space runs `/usr/bin/keek`, which talks over D-Bus to whichever `keekd` is running:

```bash
cmake --workflow --preset build
keek quit
build/bin/keekd
```

`keek quit` says so when Keek is not running, which is fine here. The log appears in the terminal. Ctrl+C or `keek quit` ends it, and D-Bus starts the packaged daemon again on the next Space press.

- **`keek` is still the packaged client.** Run `build/bin/keek` to test a new command.
- **Settings are shared.** Both daemons use `~/.config/keekrc`.
- **To test the "Space key" setting**, start it with `KEEK_SHORTCUT_SCRIPT=$PWD/scripts/dolphin-shortcut.sh build/bin/keekd`. Without it, the daemon looks for the script under the install prefix, `~/.local`. This changes the real Dolphin shortcut.
- **With "Stop Keek after" on**, the new daemon stops too, and the next press starts the packaged one.
- **Do not run `cmake --install build`** while the package is installed. A copy under `~/.local` hides it, even after updates.

## Install and uninstall

This is for a machine without the Fedora package.

Everything installs under `~/.local`, with no `sudo`. `keekd` also writes `~/.config/keekrc` the first time a setting changes, from the Keek window or a mute button.

Build first, close every Dolphin window, then run:

```bash
scripts/install.sh               # install and bind Space in Dolphin
scripts/install.sh --autostart   # also start keekd at login
scripts/install.sh --no-shortcut # leave Dolphin's shortcuts alone
scripts/uninstall.sh             # remove everything and give Space back
```

`install.sh` does these steps in order:

1. **Refuses to go on while a Dolphin window is open**, unless `--no-shortcut` is given. A running Dolphin can overwrite the shortcut change.
2. **Runs `cmake --install build`**, which writes the eight files below.
3. **Asks D-Bus to reread its service files**, so the first `keek` call can start the new `keekd`, and stops a running daemon with `keek quit`. It also sends KDE's `iconChanged` signal, so a Plasma that was already running finds the Keek icon. Without it, the application menu shows a blank icon until the next login.
4. **Binds Space** with `scripts/dolphin-shortcut.sh bind`. The details are in [dolphin-shortcut.md](dolphin-shortcut.md).
5. **With `--autostart`, copies the autostart entry** to `~/.config/autostart/keekd.desktop`.

| File | Purpose |
|---|---|
| `~/.local/bin/keek` | The command Dolphin runs. |
| `~/.local/bin/keekd` | The daemon. |
| `~/.local/share/kio/servicemenus/keek.desktop` | The "Preview with Keek" action for Dolphin. |
| `~/.local/share/applications/io.github._0xKa.keek.desktop` | The "Keek" entry in the application menu. It runs `keek`, which opens the Keek window. Its name matches the application ID, so Plasma shows the right name and icon for Keek's windows. |
| `~/.local/share/icons/hicolor/scalable/apps/io.github._0xKa.keek.svg` | The Keek logo from `data/icons/keek.svg`, used by the application-menu entry and Keek's windows. |
| `~/.local/share/dbus-1/services/io.github._0xKa.keek.service` | Lets D-Bus start `keekd` on the first call. |
| `~/.local/lib64/libexec/keek-dolphin-shortcut` | `scripts/dolphin-shortcut.sh`, which the Keek window runs to give Space to Keek or back to Dolphin. The folder depends on the distribution. |
| `~/.local/share/keek/keekd.desktop` | The autostart entry. Plasma reads only `~/.config/autostart/`, which is outside the install prefix, so `install.sh --autostart` copies it there. |

- **Starting at login is optional.** Without it, D-Bus starts `keekd` on the first Space press, which makes that one press slower. If D-Bus has already started a daemon, the one from autostart logs "keekd is already running" and exits.
- **`uninstall.sh` reverses all of it:** it stops the daemon, unbinds Space, removes the autostart copy and `~/.config/keekrc`, and runs the `uninstall` target, which reads `build/install_manifest.txt`. It too refuses while a Dolphin window is open, if Space is still bound.
- **Both scripts read the prefix from `build/`.** Set `KEEK_BUILD_DIR` to use another build folder.
- **During development**, run the build from its folder instead of installing it. See "Trying a build in Dolphin".

## Layout

| Path | What it holds |
|---|---|
| `src/core/` | The `keekcore` library: the controller, the popup window module, the renderers and the QML interface. |
| `src/daemon/` | `keekd`: start-up, the D-Bus service and the JSON log. |
| `src/cli/` | `keek`: the command-line client. It links only Qt Core and Qt D-Bus. |
| `src/keek_config.h.in` | The application ID and D-Bus names, filled in by CMake. |
| `src/version.cmake` | Writes `keek_version.h` with the version on every build. See "Releasing". |
| `data/` | The service-menu file, the D-Bus service file and the autostart entry, filled in by CMake. |
| `scripts/` | The install and uninstall scripts, the Dolphin shortcut script, the screenshot page and the release script. |
| `packaging/` | The spec file for the Fedora package. See "The Fedora package". |
| `CHANGELOG.md` | What changed in each release, for people using Keek. |
| `tests/` | The automated tests, the sample files in `fixtures/` and the reference screenshots in `reference/`. |

The application ID is set once, as `KEEK_APP_ID` in the top-level `CMakeLists.txt`. The D-Bus service name and interface name are derived from it.

- **`Controller`** holds the state: the list of files to move through, the current one, its renderer, the last error, and whether the last request carried an activation token. It is the object the QML binds to.
- **`folderlisting`** builds the list the arrow keys move through, and **`dolphinviewsettings`** reads the order Dolphin shows a folder in.
- **`PopupWindow`** is the one place that creates and shows the popup. A later move to a layer-shell overlay changes this class and nothing else.
- **`MainWindow`** creates and shows the Keek window. `Controller` creates it when it is opened and destroys it when it is closed.
- **`GeneralSettings`**, **`MediaSettings`** and **`TextSettings`** read and write `~/.config/keekrc`. Each is one object for the whole process, shared by the controller and both windows, so a change made in the Keek window reaches the popup at once.
- **`SettingsDraft`** holds the Keek window's unapplied edits, tracks `unapplied` and `atDefaults`, applies changes to the settings singletons, and stages default values for the Defaults button. Its `group` is the settings page that is open, and `atDefaults` and `restoreDefaults()` cover only that group.
- **`RendererRegistry`** picks a renderer for a file from its MIME type.
- **`DBusService`** exposes the controller on the session bus. It contains no logic of its own.

`PopupWindow` loads the QML in `load()`, not in its constructor. The QML reads controller properties as soon as it loads, so the controller must be fully constructed first.

## Renderers

A renderer is a `Renderer` value: an ID, the name of a QML view, and a function that says whether it accepts a MIME type. The registry asks them in order and takes the first that accepts.

| ID | View | Accepts | Notes |
|---|---|---|---|
| `image` | `ImageView.qml` | Every type Qt's image reader can decode on this system, except PDF. | Shown at natural size, and shrunk only when larger than the popup. Vector images are scaled to fit. Animated images play; see "Animated images" below. |
| `pdf` | `PdfView.qml` | PDF documents. | Every page in one scrolling list, as wide as the popup allows but never above 100% (72 points to 96 pixels) unless zoomed. Pages are drawn on white paper in both themes. Text can be selected and copied; see "Selecting in a PDF" below. |
| `markdown` | `MarkdownView.qml` | Markdown files (`text/markdown`). | Shown formatted through `md4c` and Qt's text document, with headings, lists, task lists, tables, block quotes, local images, right-to-left text, theme colours and syntax-highlighted code blocks. Front matter, `<style>` and `<script>` tags are stripped, and remote images show their alt text without touching the network. Files larger than 256 KiB open in `text` instead. Text can be selected, searched and zoomed; the copy button copies the Markdown source when nothing is selected. Web and `mailto:` links open in the default application, `#heading` links scroll in place, and links to other Markdown files open in the popup with Alt + ← / Alt + → (or mouse back/forward) history. |
| `table` | `TableFileView.qml` | CSV and TSV files (`text/csv` and `text/tab-separated-values`). | Shown as a table with a fixed header row and numbers aligned to the right. Only the first 4 MiB is loaded, and only the cells in view are drawn. Cells can be selected, searched and zoomed. See "Tables" below. |
| `text` | `TextView.qml` | Every type that inherits `text/plain`. | Text can be selected and copied; see "Selecting text" below. Shows line numbers on the left and wraps long lines by default; see "Line numbers" and "Word wrap" below. Highlighted by file name through `TextHighlighter`, which sets the text and the highlighting together. Each line is laid out right to left or left to right by its first letter that has a direction, so Arabic and Hebrew lines sit on the right. Only the first 512 KiB is loaded, and only the lines in view are drawn. A file with NUL bytes is reported as not text. |
| `audio` | `AudioView.qml` | Every `audio/*` type that is not text. | Qt Multimedia. Shows the cover from Dolphin's thumbnailer or the icon, with the title, artist and album when Qt can read them. Starts playing with sound. |
| `video` | `VideoView.qml` | Every `video/*` type. | Qt Multimedia. Starts playing without sound. Clicking the picture plays or pauses. |
| `folder` | `FolderView.qml` | Folders. | Shows how many files and folders it holds, its total size, its modification date and its first eight entries. Hidden entries are left out of the counts and the list, but not the size. |
| `archive` | `ArchiveView.qml` | Zip, 7-Zip and tar archives, plain or compressed with gzip, bzip2, xz, lzma or zstd. | Shows how many files and folders it holds, its size and unpacked size, its modification date and its first eight entries. See "Archives" below. |
| `fallback` | `FallbackView.qml` | Everything else, a missing file and a file Keek may not read. | Shows the thumbnail Dolphin would show, or the file's icon when there is none, with the type, size and modification date. When another renderer gave up on the file, it also shows why. |

To add a renderer:

1. Add a `<name>renderer.cpp` that returns the `Renderer`, and declare it in `renderer.h`.
2. Add a `<Name>View.qml` whose root is `PreviewView`. It reads the file from its `source`, which `Popup.qml` sets, sets `ready` and `error`, and sets `preferredWidth` and `preferredHeight` once it knows them. See "Popup size and placement" below.
3. Register it in `RendererRegistry`'s constructor, before the fallback, and list the files in `src/core/CMakeLists.txt`.
4. Add sample files to `tests/fixtures/`, rows to the tables in `tst_renderers.cpp` and `tst_previews.cpp`, and generate the reference screenshots.

### Popup size and placement

The popup sizes itself to the file. Each view sets `preferredWidth` and `preferredHeight`, the space its content wants below the title, and `Popup.qml` turns that into the window size. `PopupWindow` applies it.

| View | Size it asks for |
|---|---|
| Image | The image at its natural size, shrunk to fit the space available. A vector image is drawn with its longer side at 512 pixels. |
| PDF | The first page whole, at up to 100% zoom. |
| Markdown | 95 columns wide plus margins, and as tall as the formatted document. |
| Text | As wide as the longest line, up to 100 columns, plus the line number column when shown, and as tall as the text (one row per line when wrapping is off). |
| Table | As wide as its columns and as tall as its rows, plus the header. |
| Video | The video's resolution, shrunk to fit, plus the control bar. |
| Audio, folder, fallback | Their summary block plus the margins. |

- **Every file gets its own size.** Moving with the arrows resizes the popup to fit the new file, smaller as well as larger. An earlier version only let it grow while moving, so the window did not jump, but a small file then sat in a large, mostly empty popup. Switching a Markdown, CSV or TSV file between its formatted view and its source keeps the popup's current size so the window and title buttons stay still, and moving to another file fits the new file again. A size set by hand still stays while moving; see below.
- **Limits:** the popup is at least 480 × 320 and at most 85% of the screen's available area. On a screen too small for both, the minimum wins. The view is told the space it can use through its `available` property.
- **Before the size is known:** the popup uses 960 × 640. An error is sized to its message.
- **Showing waits for the size.** `PopupWindow` keeps a hidden popup hidden until the root's `sized` is true, for at most 150 ms, so it opens at its final size. `keek state` already reports `visible` as true during the wait. Just before showing it polishes the whole item tree: positioners such as `Column` measure their children only when polished, which a hidden window never does, so without it the popup opened at a stale size and jumped to the right one a frame later.
- **KWin places the popup.** It centres a new window and keeps it centred when it resizes. A resize sent before the first frame is drawn can lose the centre, so `PopupWindow` holds resizes until then. When KWin answers with the old size, `PopupWindow` asks again, up to 3 times.
- **You can move and resize it.** Dragging the title row emits `moveRequested` from `Popup.qml`, and dragging an edge or a corner, 6 or 16 pixels deep, emits `resizeRequested(edges)`. `PopupWindow` hands both to KWin with `startSystemMove()` and `startSystemResize()`; Keek cannot place a window itself on Wayland. KWin will not shrink the popup below 480 × 320.
- **A size set by hand stays until the popup closes.** Once a resize starts, `PopupWindow` stops applying the size the view asks for, so moving to another file keeps the size you chose. The same happens when KWin resizes the popup by itself, for example with Meta and a right-button drag or when it is tiled: a size that is neither the one the file wants nor one of the last 64 sizes Keek asked for or had just before asking counts as set by hand. The list is that long because an animated resize asks for a size on every frame. The list starts again each time the popup opens or closes, so a late answer from KWin to an earlier request, or a size clamped to the 480 × 320 minimum, is never taken for one. `keek state` reports it as `resized`. The next time the popup opens, it fits the file again. Moving the popup does not stop the automatic size.
- **A shadow and an outline set it apart.** The popup has no window decoration, and KWin draws a decoration's shadow, so `PopupWindow` gives KWin its own through `KWindowShadow`: 28 pixels that fade from 45% black, drawn at scale 1 and scaled by KWin. Qt drops the window's native surface when it hides, so the shadow is destroyed on `hide()` and created again each time a hidden popup is shown. `Popup.qml` draws a 1-pixel outline in the text colour at 12% opacity above everything else. The outline shows in the reference screenshots; the shadow is not part of the window, so they do not show it. Checked in a headless KWin session, over Dolphin and after closing and reopening.
- **The edges stay free.** The pin and close buttons keep 6 pixels from the window's right edge, so the edge and the outer strip of the top-right corner still resize the popup. The media control bar keeps 16 pixels from the edge, so it never covers a resize corner.
- **The offscreen screen is 1920 × 1080.** The tests and the screenshot page use `tests/offscreen.json`, so the sizes do not depend on Qt's default offscreen screen.

### Animation

- **Opening and closing are KWin's.** Plasma's Scale effect, on by default, already animates the popup as it appears and disappears. Keek adds nothing of its own there, so a close is never delayed.
- **The preview fades in when the popup opens,** over 120 ms, once its size is known.
- **Moving to another file keeps the old preview on screen.** `Popup.qml` holds two `PreviewSlot`s, each with its own `Loader`. The new file loads into the hidden slot while the shown one stays. Once the new view is `presentable`, the slots swap: the new preview fades in while the old one fades out, and the old one is then unloaded. Each slot paints the window colour behind its view, so the new preview covers the old one as it appears. The views themselves are transparent, and without that background the old file stayed at full strength under the new one for the whole fade. A renderer giving up and the fallback taking over works the same way.
- **`presentable`** means the view has something to draw. It equals `ready` in every view except the folder view, whose list is drawn long before the size count finishes. An image is presentable once decoded, not when its size is known, so the swap never shows an empty area.
- **A spinner appears** over the old preview when the new one takes more than 150 ms.
- **Errors replace the preview at once,** without a fade, and the old preview is unloaded immediately. The title is never faded.
- **Only the shown slot plays.** `PreviewView.current` is false in the hidden slot, so audio and video load paused there and start when they swap in. A view that gives up calls `Controller::useFallback` only while its `source` is still the controller's `previewUrl`, so an old preview that fails late cannot replace the new one.
- **Plasma's animation speed applies.** `DesktopSettings` reads `AnimationDurationFactor` from the `[KDE]` group of `kdeglobals` and follows changes to it. The fade and the resize last 120 ms times that factor, and 0 turns both off.
- **Resizing is animated when moving.** `PopupWindow` grows or shrinks the window to the new file's size with a `QVariantAnimation` that lasts as long as the fade and eases out the same way, asking KWin for a new size on every step. KWin keeps the popup centred at each step; checked in a headless KWin session, where the centre stayed on the same pixel through a resize from 1600 × 340. Opening the popup is not animated: it waits for its size and opens at it.
- **Neither preview re-lays out during a resize.** While the window animates, `Popup.qml` sets `resizing` and lays the new preview out once at the target size, `resizeTarget`, centred in the content area, which clips it. The window opens or closes around it, so an image or PDF is not rendered again on every step. The old preview is frozen: `PreviewSlot.freeze()` keeps the size it had when the slots swapped, so it fades out as it was instead of being squeezed into the new size. A size set by hand stops the animation and the views follow the window again.
- **No corrections during a resize.** `PopupWindow` skips its checks for a size set by hand and its corrections while the animation runs, and checks once when it ends.
- **`ready` waits for the fade and the resize.** `keek state` reports `loading` until the new preview has swapped in, is fully shown and the window has reached its size, so a screenshot taken at `ready` never catches it half faded, mid-resize, or showing the old file.

### Zoom

Images, PDFs, text files and tables zoom. `PreviewView` holds the zoom and its rules, `Popup.qml` takes the input, and each view applies the zoom in its own way.

- **100%** is one image pixel per screen pixel for a photo, 512 pixels on the longer side for a vector image, 96 pixels per inch for a PDF and the system's fixed font size for text and tables.
- **`chosenZoom` is 0 until someone zooms.** The view then follows `automaticZoom`, the size that fits the popup. `zoomTo()` clamps the level to `minimumZoom` and `maximumZoom` and goes back to 0 when it lands on the automatic size, so the view fits the popup again. `zoomBy()` stops at 100% and at the automatic size instead of jumping over them.
- **`applyZoom(level, x, y)` keeps the content at that point still.** Each view overrides it: it notes what is under the point, sets `chosenZoom` and scrolls it back there. A `ListView` moves and drops delegates when their heights change, so the PDF and chunked text views call `positionViewAtIndex()` for the anchored item before they scroll. The keys use `zoomOrigin`: the centre of an image, and the top of a PDF, a text file or a table so the first line stays in view.
- **The popup never resizes while zooming.** Image and PDF sizes do not depend on the zoom. The text size does, so `TextView` and `TableFileView` keep the size they asked for in `heldSize` from the first zoom on.
- **The zoom resets with each file, except for text and tables.** A new view starts at its automatic size. A view with `keepsZoom` hands its zoom to `Popup.qml`, which passes it to the next text file or table as `keptZoom` and forgets it when the popup closes. The next file's popup is sized for the larger text.
- **Pictures are drawn again once the zoom settles.** `settledZoom` follows `chosenZoom` after 120 ms. Until then the old picture is stretched, and `retainWhileLoading` keeps it up while the new one loads. `keek state` reports `loading` until it is drawn.
- **Limits on memory.** A photo is never decoded above its own size, and from 400% its pixels are drawn as squares. A vector image is drawn at up to 4096 pixels on its longer side, and a PDF page at up to 32 million pixels. When Qt refuses to decode a photo in full, because it needs more than `QImageReader::allocationLimit()`, `ImageView` goes back to the size that worked instead of reporting an error.
- **Text zooms by font size.** `TextFile::fontScale` scales the font for the text, the line numbers and the widest line. The level is rounded to 5%, so a pinch does not lay the text out again on every event.
- **The wheel and the pinch are taken above the views.** A `MouseArea` without buttons, over both preview slots in `Popup.qml`, takes Ctrl + wheel before the `Flickable`s scroll, and a `PinchHandler` on the content area takes the touchpad's gesture. Both let the middle click through.

### Errors

A view sets `error` to one sentence that says what went wrong. `Popup.qml` then hides the view and draws the file's icon, type, size and date with the message and a warning icon below, sized to fit. `FileOverview.qml` draws this block, and the fallback view uses it too.

| Case | Who reports it | Message |
|---|---|---|
| The file does not exist | `Controller` | This file does not exist. It may have been moved or deleted. |
| No read permission | `Controller` | You do not have permission to read this file. (For a folder: to open this folder.) |
| An image that cannot be decoded | `ImageView` | This image could not be decoded. It may be damaged or in a format that is not supported. |
| A damaged PDF | `PdfView` | This PDF could not be opened. It may be damaged. |
| A PDF with a password | `PdfView` | This PDF is protected by a password. Or, after a wrong one: That password did not work. Try again. The popup asks for the password below it; see "Locked PDFs". |
| A text file that cannot be read | `TextView` | This file could not be read: the system's reason. |
| A text file with NUL bytes | `TextView` | This file holds binary data, not text. |

A status of `error` in `keek state` means one of these is showing.

Audio and video that cannot be played are not errors. The view calls `Controller::useFallback(reason)`, the fallback view shows the file with the reason and an information icon, and `keek state` reports the reason as `notice`.

### Thumbnails and icons

- **`Thumbnail`** asks `KIO::PreviewJob` for the same thumbnail Dolphin shows. It uses the plugins enabled in Dolphin's settings (`dolphinrc`, `[PreviewSettings] Plugins`), or KIO's defaults when Dolphin has none.
- **`FileIcon`** draws an icon from the icon theme. It turns the icon into an image on the GUI thread whenever the name, size or pixel ratio changes, and `paint()`, which runs on the render thread, only draws that image. When no platform theme sets one, as in the offscreen tests, `PopupWindow` falls back to Breeze from the system icon folders.
- **`FileDetails`** gives a file's icon name, type, size and modification date, read through `KFileItem`.
- **`FileSummary.qml`** puts the thumbnail or icon above a few lines of details.

### Audio and video

`MediaView.qml` holds the player and the control bar that `AudioView.qml` and `VideoView.qml` share.

- **Mute is remembered** separately for audio and video, in `~/.config/keekrc`:

  ```ini
  [Media]
  AudioMuted=false
  VideoMuted=true
  ```

  These are the defaults when the file does not exist. `MediaSettings` reads and writes them.
- **`KEEK_AUTOPLAY=0`** in `keekd`'s environment stops playback from starting on its own. The player pauses on the first frame instead. The tests and the screenshot page set it, so they never make a sound.
- **Files that cannot be played fall back.** When the player reports an error, finds no picture in a video or no sound in an audio file, or no video frame arrives within 3 seconds, the view calls `Controller::useFallback()` and the popup shows the fallback view with the reason. This covers H.265 video on a Fedora install without RPM Fusion's codecs.
- **A video is `ready`** once its first frame has arrived, so a screenshot taken then shows a picture.
- **Qt reads tags only from the container.** FLAC and MP3 titles show; Ogg Vorbis and Opus titles do not, because they sit on the stream.

### Locked PDFs

A view that needs a password sets `locked` beside `error`, and `Popup.qml` then shows `PasswordPrompt.qml` instead of the plain error. Enter calls the view's `unlock()`, which sets its `password`. Only `PdfView` does this.

- **Four objects open the file.** `PdfDocument` draws the pages, and `PdfText`, `PdfSearch` and `PdfPageMatches` open their own copies for selecting, searching and highlighting. Each needs the password.
- **The password stays in memory.** `Controller` keeps it by file once it has worked, so moving away and back does not ask again, and drops them all when the popup closes. It is never written to disk, logged or printed by `keek state`, and there is no command that takes it.
- **The field has the focus,** like the search field. While it is empty, Space closes the popup, Enter opens the file in its default application and ← and → change files. Once it holds text, they belong to the field. ↑, ↓ and Esc always work on the popup.
- **The sample file** `pdf-password.pdf` opens with `keek`.

### Animated images

`ImageInfo` marks an image `animated` when its format supports animation and it holds more than one frame. This covers GIF and WebP, and with KDE's image plugins also AVIF, JPEG XL and ANI. APNG files stay still, because Qt's PNG reader does not read their frames.

- **Two items, one size.** `ImageView` always lays out its `Image`, which decodes still images. For an animated file that `Image` gets no source, and a `Loader` puts an `AnimatedImage` over it. Zooming and panning work on the `Image`'s size, so both behave the same.
- **Frames are decoded at the image's own size** on the GUI thread, one at a time, and scaled when drawn. They are not decoded again after a zoom. On the development machine a 720p GIF took about 8 ms per frame and a 4K one about 24 ms, so a very large animation can make the popup feel slow while it plays.
- **It plays as many times as the file asks**, then stops on its last frame. Qt 6.12's `AnimatedImage` ignores the file's count and starts over every time, so `ImageView` counts the passes against `ImageInfo`'s `repeats` (-1 means forever) and pauses on the last frame. Qt 6.10 stops for good after the last pass instead, so `ImageView` starts it again when its `playing` turns false; without that, K could not replay it. K pauses and resumes it, or plays it again once it has stopped.
- **It starts paused** with `KEEK_AUTOPLAY=0`, and when Plasma's animation speed is instant. A preview that is fading out, or not shown yet, is paused too.

### Folder size

`FolderInfo` adds up the size of every file under the folder on a Qt Concurrent worker thread, without following symbolic links. The popup shows the running total every 200 ms and the status stays `loading` until the count is done. Showing another file cancels the count.

### Archives

`ArchiveInfo` reads the archive with KArchive on a Qt Concurrent worker thread, and the status stays `loading` until it is done. Showing another file drops the result.

- **Only listed types are accepted.** The renderer matches MIME type names exactly, because `.docx`, `.epub`, `.jar`, `.apk` and `.cbz` inherit `application/zip` and should keep their own previews. Rar, ISO and `ar` archives are not read; they get the fallback view, and so does a single compressed file such as `notes.txt.gz`.
- **Counts cover the whole archive**, not just its top level. Hidden entries, whose names start with a dot, and everything inside a hidden folder are left out of the counts and the list, but not the unpacked size.
- **A wrapper folder is opened.** When the top level holds a single folder and nothing else that is visible, the list shows that folder as an expanded row with its entries indented beneath it, as Dolphin's tree view does.
- **Entry icons come from the file name**, since nothing is unpacked.
- **A compressed tar is read to the end.** Tar has no table of contents, so KArchive decompresses the whole stream to list it. It streams, without temporary files, so memory stays small, but a very large `.tar.xz` takes a while to show.
- **Errors.** An archive KArchive cannot open, including a 7-Zip archive with a password, shows the fallback details with a message that it may be damaged or protected by a password. A password-protected zip still lists, because its names are not encrypted.

### Tables

`TableFile` reads a CSV or TSV file, `parseTable()` in `tableparser` splits it, and `TableFileView` draws it.

- **Reading.** `readText()` in `textreader`, which `TextFile` uses too, reads the first 4 MiB and works out the encoding. A table stops at 500,000 cells and 1,000 columns. When anything is left out, a notice at the bottom says how many rows are shown.
- **The separator** is guessed from the first 50 rows: of tab, `;`, `|` and `,`, the one that gives the most rows the same number of cells. On a tie the earlier one wins, so a semicolon file with decimal commas is not split at the commas. A first line such as `sep=;` sets it and is not shown.
- **Quotes** follow RFC 4180: a quoted cell can hold separators, line ends and doubled quotes. When a quote is never closed, it is treated as an ordinary character from there on, so it does not swallow the rest of the file. A line end inside a cell is drawn as a space and copied as it is.
- **The first row is the header** unless one of its cells is a number. A year from 1800 to 2200 does not count as one, because years are common column names. Without a header the columns are named A, B, C.
- **Numbers.** A column is aligned to the right when at least 80% of its filled cells in the first 200 rows are numbers.
- **Column widths** come from the header and up to the first 500 rows, fewer in a table with many columns. A cell takes at most `Metrics.tableCellWidth` (400 px at 100% zoom), and longer text ends in "…". The columns cannot be resized, sorted or filtered.
- **The grid is Keek's own, not Qt's `TableView`.** `TableView` estimates where a column is after a long jump or a zoom, so the header, the search and the cell under the pointer no longer matched the cells. `TableFile` knows where every column starts, and a plain `Flickable` holds the scroll position. `TableFileView` draws only the rows and columns in view and gives an item that scrolls out to the row or column that comes in. It keeps the most items it has needed, so zooming back and forth does not build them again.
- **Selecting.** `SelectionArea` works as in a text file, but the selection is a rectangle of cells. A double click selects a cell and a triple click its row. Several cells are copied with tabs between them, so they paste into a spreadsheet. The copy button copies the file's text when nothing is selected.
- **Searching.** `TableSearch` is a `SearchResults` whose piece is a row and whose start is a column, so a match is a whole cell.
- **Source.** Ctrl + U shows the file in `TextView`. The choice holds for every CSV and TSV file until the popup closes, and apart from the one for Markdown.

### Line numbers

`LineNumberGutter` draws the line number column to the left of the text in `TextView.qml`.

- **Viewport-sized `QQuickPaintedItem`.** Instead of creating one QML item per line or sizing an image to the whole document, `LineNumberGutter` is as tall as the visible text area and only inspects blocks and visual rows inside it. On the GUI thread in `updatePolish()`, it walks visible `QTextBlock`s of each active `TextEdit`'s `QTextDocument`, binary searches wrapped `QTextLine`s within a block, paints the visible rows into a `QImage`, and `paint()` only blits that image on the render thread. A single 512 KiB line that wraps into thousands of rows stays linear and never allocates a tall texture.
- **Real layout positions.** Each number and wrap arrow (`↪`, drawn as a vector path so it does not depend on symbol font coverage, and wider than a digit, so the item reaches into the left padding) uses the row's `blockBoundingRect` and `QTextLine::ascent()` so numbers stay level with rows made taller by Arabic, Hebrew or Japanese fallback fonts, and follow immediately when the popup is resized. Numbers stay on the left for right-to-left lines too, and numbering stops at `TextFile::lineCount`, so the empty row after a final newline gets no number while blank lines in the middle do.
- **Chunks and selection.** Short files register their single `TextEdit` at line 1, and chunked files register each loaded `TextChunk` at `index * 100 + 1` and unregister it when it scrolls out of view. A line's number and wrap arrows light up in the palette's highlight colour when the selection covers at least one position in that block, counting its line end, including across chunk boundaries. Numbers and arrows are drawn outside the `TextEdit`s, so they are never selectable or copied.
- **Code files only.** `TextFile::isCodeFile()` shares `TextHighlighter`'s `KSyntaxHighlighting::Repository::definitionForFileName()` lookup, so "Code files only" matches the exact files that receive syntax highlighting.

### Word wrap

By default long lines wrap to fit the popup. Turning `WrapLines` off in `[Text]` switches `TextEdit` to `TextEdit.NoWrap` so each line takes one visual row and no wrap arrows are drawn.

- **Sideways scrolling.** `TextView` sets `contentWidth` on the active `Flickable` or `ListView` from `TextFile::maxLineWidth`, which measures the widest loaded line in pixels (expanding tabs to `tabStopDistance` and caching glyph advances for non-ASCII and double-width characters such as Japanese) so the horizontal range covers the whole file even before chunks are loaded and never jumps while scrolling down. The `Flickable` handles the plain wheel and touchpad swipes in both directions itself. It does not know Shift + wheel, so `SelectionArea`'s `onWheel` passes it to `KeyScroller.handleWheel()`, which changes `contentX`.
- **Stationary number column.** An opaque rectangle in `palette.base` behind `LineNumberGutter` keeps horizontally scrolled text from showing through or under the numbers without adding a visible background strip.
- **Horizontal scroll bar.** `ScrollMarker.qml` supports both vertical and horizontal orientations, so a matching bar appears along the bottom of the text area whenever `contentWidth` exceeds the view width.
- **Right-to-left files keep wrapping.** `TextFile::hasRightToLeft()` shares `TextHighlighter::hasRightToLeftScript()`, and `TextView` forces wrapping on when it is true so Arabic and Hebrew lines do not open off-screen to the right.

### Selecting text

A text file's or a PDF's preview can be selected with the mouse, and Ctrl + C copies the selection. The `TextEdit`s stay read only and never take focus, so the popup keeps every key.

- **`TextView` owns the selection, not the `TextEdit`s.** `SelectionArea.qml`, a `MouseArea` above the text and the line number column, reports presses, drags, double and triple clicks and the edge scrolling as signals. Pressing or dragging in the number column selects the text beside it, and numbers and wrap arrows never enter copied text. `TextView` turns the pointer into a piece and a position with `positionAt`, and keeps an anchor and a cursor as two (piece, position) pairs. Each `TextEdit` works out its share with `selectionIn()` and draws it with `select()`, with `persistentSelection` set so it shows without focus. The `MouseArea` takes only the left button and passes the wheel on, so it still scrolls the text underneath. The one exception is Shift + wheel when the content is wider than the view, which `KeyScroller.handleWheel()` turns into sideways scrolling.
- **A piece is one `TextEdit`.** A short file is one piece, and a file split into 100-line chunks has one piece per chunk, drawn by `TextChunk.qml`. A chunk that scrolls out of view is destroyed, but the selection lives in `TextView`, so it survives, and each piece draws its share again when it comes back. A piece also redraws its share when `TextHighlighter` emits `applied`, because setting the text clears the selection.
- **Positions count the way `QTextDocument` does.** `QTextDocument` counts a Windows line end, `\r\n`, as one position. `TextFile::textBetween()` maps the positions back to the text as loaded and returns it unchanged, including its line ends. `TextFile::pieceLength()` uses the same count.
- **Dragging past the edges scrolls.** A timer scrolls vertically when the pointer passes the top or bottom, and horizontally when line wrapping is off and the pointer passes the left or right edge of the text (or both at once in a corner), by at most `Metrics.selectionScrollMaximumStep` pixels a tick, moving the cursor to the character now under the edge.
- **Mouse and keys.** Dragging selects, a double click selects a word, a triple click selects the line with its line end, Shift + click extends the selection, and Ctrl + A selects the whole file. A plain click clears the selection. Moving the pointer less than the drag distance after a double or triple click keeps the word or line.
- **A triple click is a press soon after a double click.** `MouseArea` has no triple-click signal, so `SelectionArea` starts a timer on a double click and treats the next press close to it as the third click. The timer and the distance come from `DesktopSettings.doubleClickInterval` and `DesktopSettings.dragDistance`, Qt's style hints, so they follow Plasma's mouse settings. `TextFile::lineAt()` finds the line, and when its line end is the newline between two chunks, the selection runs to the start of the next chunk to include it. `SelectableLine` takes the third tap with a `TapHandler` and selects its whole line, since a `TextEdit` has no triple click of its own.
- **Details, errors and listed names can be selected too.** `FileSummary` draws a file's details and its message, including the error `Popup.qml` shows, and `EntryList` draws the names in a folder or an archive, all with `SelectableLine.qml`, a read-only `TextEdit` that selects by mouse but never takes focus. The lines of one preview share a `LineSelection`, which keeps one selection at a time: selecting in one line clears the others. `FileSummary` owns it, and the folder and archive views pass it to `EntryList`. The views built on `FileSummary` (fallback, audio, folder and archive) and `FileOverview` pass its `selectedText()` on, and `Popup.qml` asks the error overview instead of the view while an error shows.
- **A shortened name copies in full.** A `TextEdit` cannot elide, so `SelectableLine` shows `TextMetrics.elidedText` when `elided` is set and keeps the whole name in `content`. `selectedContent()` maps the selection back to `content`, so a selection that includes the "…" copies the characters it stands for.
- **The copy button.** A text preview sets `copiesText` on `PreviewView`, and `Popup.qml` then shows a copy button in the title bar next to pin, drawn like pin and close. A click calls the view's `copyText()`, which copies the selection, or the whole file when nothing is selected. `TextFile::wholeText()` reads the whole file from disk when the preview holds only its first 512 KiB, up to `TextFile::maxCopyBytes` (10 MiB); a larger file is cut at the last line end before that, and the message says "Only the first 10 MiB". The view emits `copyRequested(text, detail)`, and `Popup.qml` copies the text, shows "Text copied" and turns the icon into a check for as long as the message shows. The button never takes focus, so the keys keep working.

### Searching

Ctrl + F, or the search button in the title bar, opens `SearchBar.qml` below the preview. The popup keeps its size and the preview gets shorter, so the text does not move.

- **`Popup.qml` owns the bar, the view owns the matches.** The popup keeps whether the search is open, its text and whether it matches case, and `PreviewSlot` hands them to the view as `searching`, `searchText` and `searchMatchCase`. A view that can be searched sets `searchable`, reports `matchCount`, `matchIndex` and `searchRunning`, and overrides `nextMatch()` and `previousMatch()`. `searchText` is empty while the bar is closed.
- **`SearchResults` holds the matches and the current one.** `TextSearch`, `PdfSearch` and `TableSearch` are the subclasses that fill it. A match is a piece, a start and an end, in the same positions the selection uses. A search picks the first match at or after its starting place, which is the selection, or the top of the view when nothing is selected. Typing more searches from the same place again, and a click or a drag moves it.
- **The current match is the selection**, so Ctrl + C copies it and it stays selected when the bar closes.
- **Every other match is drawn behind the text** by `MatchHighlights`, in the colour scheme's neutral colour, orange in Breeze (`DesktopSettings.matchColor`). It shares `TextOverlay` with `LineNumberGutter`: an item as big as the view that walks only the rows in view, so highlighting never lays the text out again.
- **The field takes the focus, the one control in the popup that does.** It is a plain `TextInput`, because a style's `TextField` brings a context menu that can open as its own window, which would close the popup. It hands each key to `Popup.qml` first, so Esc, Enter, F3 and Alt + C work, and Ctrl + C copies from the preview when nothing in the field is selected. Keys the field does not use, such as ↑, ↓ and Page Down, reach the popup and the view as usual. `Popup.qml` drops ← and → at the ends of the text, so they never change the file.
- **Moving to another file searches it for the same text.** On a preview that cannot be searched the bar hides and the popup's own keys come back, until the next one that can. Closing the popup forgets the search.
- **Only the loaded part is searched.** For a text file over 512 KiB the notice at the bottom says so.

### Selecting in a PDF

`PdfView` keeps its selection the same way, as an anchor and a cursor that are each a page and a character index, and uses the same `SelectionArea`. Each page is drawn by `PdfPage.qml`, which draws the selected text's boxes over the page image in the highlight colour at `Metrics.pdfSelectionOpacity`.

- **`PdfText` finds the text, not Qt's `PdfSelection`.** `PdfSelection` asks `QPdfDocument::getSelection()` for the text between two points, and that returns nothing unless both points lie on a character, so a drag from the margin, between lines or to a page's corner selected nothing. `PdfText` opens its own `QPdfDocument` the first time it is asked, and works with character indices from `getSelectionAtIndex()`, which always work.
- **Finding the character under the pointer.** The first time a page is used, `PdfText` reads its text and splits it at PDFium's line ends into lines, with one box each: up to about 100 ms for a dense page. The pointer goes to the nearest line, by vertical distance and then horizontal, and a binary search over that line's character boxes finds the position, with each box cached. Asking QtPdf for one character's box costs about a millisecond, because it reads the page again each time, so measuring whole lines was too slow. Lines whose last letter is left of their first are searched right to left.
- **Words and lines.** A double click selects the letters, digits and underscores around the pointer, and a triple click selects the line with the `\r\n` PDFium puts after it.
- **Across pages.** The first page is selected from the anchor to its end, the pages between in full, and the last page from its start to the cursor. Ctrl + C joins the pages with a newline. A pointer in the gap between pages counts as on the page next to it.
- **Lines are measured only for the mouse.** `PdfText` reads a page's text when it is first needed and measures its line boxes only when a pointer position or a line is asked for, so stepping through search matches does not pay for them.
- **Limits.** A scanned PDF has no text to select. The order of copied text is PDFium's, so text in columns or tables can come out in an unexpected order.

### Searching in a PDF

`PdfSearch` reads the text of every page on a Qt Concurrent worker thread, with its own `QPdfDocument`, starting with the first search, and searches each page as it arrives. The first match shows while later pages are still being read, and the count ends in "…" until they are done. Later searches use the text already read.

- **Not Qt's `QPdfSearchModel`.** On a 100-page file it took about 10 s to find what `PdfSearch` finds in 0.8 s, it always ignores case, and it says whether it is still searching only from Qt 6.12.
- **A space matches any white space**, so a phrase that runs over a line end is found.
- **Pages with every letter on its own line.** PDFium reads some pages with a narrow column of text as vertical, and puts a line end after each letter. `PdfSearch` allows line ends between the letters on those pages.
- **Highlights are measured only for pages in the list.** Asking QtPdf for one match's box takes about 6 ms, so each `PdfPage` has a `PdfPageMatches` that measures them on a worker thread and stops when the search changes. The current match is left out, because the selection draws it.
- **Scrolling waits for the first page.** The popup shows a PDF once its first page is drawn, so `PdfView` scrolls to a match only after `firstPageShown`.
- **Limits.** Arabic text is matched as PDFium returns it, which for some files is not in the letters you type.

## The Keek window

Running `keek` with no command, or choosing Keek in the application menu, opens the Keek window. `keekd` shows it, so `keek` stays a small D-Bus client. Running `keek` again while it is open brings it to the front.

- **A sidebar on the left lists the pages.** `MainWindow.qml` holds it, the pages, and the Defaults and Apply buttons, which show only on a settings page. ↑ and ↓ switch pages while the sidebar has the focus.

| Page | File | What it holds |
|---|---|---|
| General | `GeneralSettingsPage.qml` | The Space key in Dolphin, selecting the last file in Dolphin, and stopping Keek after the popup closes. |
| Title bar | `TitleBarSettingsPage.qml` | The file's position, and the buttons and their order. "Configure buttons…" in the popup's title bar menu opens this page. |
| Text files | `TextSettingsPage.qml` | Line numbers, long lines and how Markdown files open. |
| Audio and video | `MediaSettingsPage.qml` | The two mute settings. |
| Keys | `KeysPage.qml` | Every key from the "Keys" section below. |
| About | `AboutPage.qml` | The version, the author, the licence and links to the source, the releases and the issues. |

- **To add a page,** write a `WindowPage` with a `title` and an `iconName`, and add it to both the `StackLayout` and the `pages` list in `MainWindow.qml`, in the same order. A settings page also sets `settingsGroup`, a value of `SettingsDraft::Group`, which its entries in `SettingsDraft` use too.
- **Each setting sits in a `PageSection`** with a bold label. Keep its `SettingDescription` to a line or two and move longer details to a `Kirigami.ContextualHelpButton`.
- **The window is destroyed when it closes,** so it costs nothing while closed.
- **Ctrl + W closes it.**

### The Space key

A package cannot bind Space, because the shortcut is in each user's own files. So the General page offers it: a notice at the top asks once, and the "Space key" section below it changes it at any time.

- **`DolphinShortcut`** runs the installed `keek-dolphin-shortcut` script for `status`, `bind` and `unbind`, and turns its exit code into a `notice`. `SpaceNotice.qml` draws the notice on top of the general-purpose `Notice.qml`. What the script does is in [dolphin-shortcut.md](dolphin-shortcut.md).
- **The section always shows the state:** `SpaceStatus.qml` says "On" or "Off" under the button, and "On" also says how to use it. The Keys page reads the same `DolphinShortcut`, which `MainWindow.qml` owns: while Space is off, its Space row says "Not set up yet" and links to the General page instead of listing a key that does nothing. It has no button of its own, because a refused change needs the notice on the General page.
- **The notice and the section act at once,** without Apply, because they change Dolphin's file and not Keek's.

| Notice | When |
|---|---|
| `Offer` | Space is not bound to Keek and the notice was never dismissed. The section below hides its button meanwhile. |
| `DolphinOpen` | The script refused because a Dolphin window is open. "Try again" repeats the last change. |
| `Failed` | The script failed in another way. Its message is in the log. |

- **There is no notice for success.** The notice goes away and the state turns to "On".
- **"Not now" and giving Space back are remembered** as `SpaceNoticeDismissed=true` under `[Dolphin]` in `keekrc`. It is not a setting, so it is not in `SettingsDraft` and Defaults does not reset it.
- **The state is read again whenever the window gains or loses focus,** so a change made in Dolphin or by `install.sh` shows up.
- **`KEEK_SHORTCUT_SCRIPT` names another script.** The tests and the screenshot page use it to run the one in the repository. When there is no script, as with a build that was never installed, the window leaves the notice and the section out.

### Settings

Changes on the settings pages are staged in `SettingsDraft` and saved only when Apply is pressed. Apply saves every page and is enabled while any control on any page differs from the saved value. Defaults stages the default values of the open page without saving and is enabled while any control on that page differs from its default. Switching pages keeps the unapplied changes, and closing the window drops what was not applied. A setting changed elsewhere while the window is open, such as M in the popup, shows at once and leaves the other unapplied changes as they are.

```ini
[General]
WhenClosed=keep
StopAfter=10
StopAfterUnit=minutes
SelectInDolphin=true
```

`WhenClosed` decides what `keekd` does once the popup has closed and the Keek window is not open. The window shows it as one checkbox, "Stop Keek after", with the number and its unit beside it:

| Value | Checkbox | What happens |
|---|---|---|
| `keep` | Off | `keekd` stays running and the next preview opens instantly. This is the default and the value used for anything unknown, such as the `free` of earlier versions. |
| `stop` | On | After `StopAfter` units of `StopAfterUnit` (`seconds` or `minutes`), `Controller` emits `stopRequested` and `keekd` exits. `StopAfter` runs from 0 to 999, and 0 stops it as soon as the popup closes. D-Bus starts it again on the next `keek` call. |

- **The timer starts when both are closed** and stops when either opens, so `keekd` never stops under an open window.
- **The first timer after start-up lasts at least 5 seconds.** D-Bus starts `keekd` to deliver a call such as `Show`, and with no delay it could otherwise stop before that call arrives.
- **A file being opened with Enter holds the timer** until `KIO::OpenUrlJob` finishes, so stopping at once does not cut the launch short.
- **There is no setting that only frees memory.** An earlier one unloaded the popup's QML 10 seconds after a close. Releasing memory after every close, below, gets lower than that did, so it was removed.
- **Measured in a headless KWin session:** a running `keekd` holds about 35 to 55 MB of its own memory between previews, and a preview is ready about 130 ms after `keek show`. A stopped one holds nothing, and its next preview is ready after about 450 ms.
- **Tests shorten the timers** with `Controller::setIdleInterval`.
- **Every close hands memory back,** whatever the setting. The popup's window does not keep its scene graph or graphics context while hidden, and 2 seconds after it hides `Controller` calls `malloc_trim`, because glibc otherwise keeps what a preview freed. After a 1080p video this leaves about 35 MB of the daemon's own memory instead of 127 MB, and reopening takes about 15 ms longer.

The Dolphin checkbox on the General page, "Select the last file shown", is `SelectInDolphin`. See "Selecting the last file in Dolphin" below.

`TitleBarSettings` stores what the popup's title bar shows in `[TitleBar]`:

```ini
[TitleBar]
Order=search,source,copy,pin,close
Hidden=pin
ShowPosition=true
```

`Order` lists the buttons from left to right and `Hidden` the ones left out. They are kept apart so a button added in a later version shows up for everyone: `completeOrder()` drops names it does not know and puts a missing one after its neighbour in the default order. `ShowPosition` is the file's position on the left, such as 21 / 32. Hiding a button only hides it; its shortcut keeps working, and Search and Copy still depend on the file. Right-clicking the title bar opens `TitleMenu.qml`, which changes the same values at once, without Apply. It sets `popupType: Popup.Item` so it is drawn inside the popup: a menu with its own window would take the focus, and the popup closes when it loses it. Its rows are `TitleMenuRow`, a `CheckBox`, because a `MenuItem` closes the menu when clicked and these should stay open for the next tick. A button the current file cannot use, such as Search on an image, can still be ticked, and its row says "Not for this file" in place of the shortcut. The menu is loaded on the first right click and unloaded when the popup hides. "Configure buttons…" calls `Controller::openTitleBarSettings()`.

To add a button, add its name to `TitleBarSettings::defaultButtonOrder()`, its label, icon and shortcut to `TitleButtons.qml`, and a `TitleButton` to `Popup.qml`.

`TextSettings` stores the line number, word wrap and Markdown view settings in `[Text]`:

```ini
[Text]
LineNumbers=all
WrapLines=true
MarkdownView=formatted
```

`LineNumbers` accepts `all` (the default, "All text files"), `code` ("Code files only") and `never` ("Never"). An unknown value falls back to `all`. `WrapLines` controls whether long lines wrap to fit the popup (`true` by default) or scroll sideways (`false`). `MarkdownView` accepts `formatted` (the default) or `source`, and an unknown value falls back to `formatted`.

The Audio and video page shows the two mute settings from `[Media]`. Pressing M in the popup changes the same values.

## Keys

| Key | What it does |
|---|---|
| ↑ or ← | Show the previous file. |
| ↓ or → | Show the next file. |
| Ctrl + ↑ or ↓ | Scroll one line. |
| Ctrl + ← or → | Scroll sideways in a zoomed image or PDF, in a wide table, or in a text file when line wrapping is off. |
| Ctrl + wheel, pinch | Zoom an image, a PDF, a text file or a table around the pointer. |
| Ctrl + + or - | Zoom in or out. |
| Ctrl + 0 | Go back to the size the file opened at. |
| Ctrl + 1 | Zoom to 100%. |
| Page Up, Page Down | Scroll one page. |
| Home, End | Go to the top or the bottom. |
| Shift + wheel | Scroll sideways in a zoomed image or PDF, in a wide table, or in a text file when line wrapping is off. |
| Double click on an image | Zoom to 100%, or to 200% when the image already opened at 100%, and back. |
| Drag on an image | Move around it when it is larger than the popup. |
| Drag the scroll bar | Scroll a text file, a PDF, a table or a zoomed image. Clicking the bar's track jumps there. |
| Ctrl + A | Select all the text in a text file or a PDF, every cell in a table, or the text in the search field while it is open. |
| Ctrl + U | Switch a Markdown file between formatted and source, or a CSV or TSV file between a table and text. |
| Alt + ← or → | Go back or forward after following a link to another Markdown file. Mouse back and forward buttons do the same. |
| Ctrl + click | Open an `http://`, `https://` or `mailto:` link in a text file, or a web, `mailto:` or internal page link in a PDF. Holding Ctrl over a link underlines it and shows a hand pointer. |
| Ctrl + F | Search in a text file, a PDF or a table, starting with the selected text if it is on one line. |
| Enter or F3, Shift + Enter or Shift + F3 | While searching, go to the next or the previous match. |
| Alt + C | While searching, match upper and lower case, or stop matching it. |
| Esc | While searching, close the search bar. |
| Enter in the password field | Unlock the PDF. With an empty field, Enter and Space do what they do elsewhere. |
| K | Play or pause audio, video or an animated image. |
| M | Mute or unmute audio or video. |
| Shift + ← or → | Go back or forward 5 seconds in audio or video. |
| Enter | Close the popup and open the file in its default application. |
| P | Pin the popup, or unpin it. |
| Ctrl + C | Copy the selected text, or the file's full path when nothing is selected. |
| Ctrl + Shift + C | Copy the file's name. |
| Space or Esc | Close the popup. |
| Drag, double click, triple click | Select text, a word or a line in a text file, a PDF, a file's details or an error message. In a table, select cells, a cell or a row. Shift + click extends the selection. |
| Middle click | Close the popup, as Esc does. A `TapHandler` on the root of `Popup.qml` takes it anywhere in the popup. |
| Right click on the title bar | Open the menu that chooses its buttons. Esc closes the menu first, then the popup. |

**Holding an arrow** moves through the list at the keyboard's repeat rate. The title and position change at every step, but `Controller::move(step, held)` waits to load the preview until 150 ms pass without another step, or the key is released (`Controller::settle()`). Until then `keek state` reports `loading`, and `file` is already the new file while `renderer` and `mimeType` still describe the last preview. `keek next` and `keek previous` load at once.

`Popup.qml` handles the arrows without modifiers, Enter, P, Space, Esc, the copy keys and the zoom keys. Every other key goes to the view first. For Ctrl + C it asks the view for `selectedText()`, which `PreviewView` declares and returns empty; a view that lets you select text overrides it. `Controller::copy` puts the text on the clipboard, logs how many characters it copied and returns whether it copied anything. When it did, `CopyNotice.qml` shows "Text copied", "Path copied" or "Name copied" near the bottom of the popup for 1.5 seconds, with the path or name on a second line. The path starts with `~` inside the home folder (`Controller::currentFileDisplayPath`). The notice fades at Plasma's animation speed and takes no clicks. When a key changes, update the Keys page in `KeysPage.qml` too. The text, Markdown, table, PDF and image views scroll with `KeyScroller.qml` and draw their scroll bars with `ScrollMarker.qml`. `KeyScroller.qml` handles mouse-wheel notches smoothly at `Metrics.wheelLinePixels * DesktopSettings.wheelScrollLines` (40 px × system wheel lines, 120 px by default, accelerating up to 2.8× on rapid spins) and scales touchpad `pixelDelta` events by `Metrics.touchpadScrollFactor` (2.2×) with kinetic flick momentum on release. It tells the two apart by the scroll phase only: a wheel notch has `Qt.NoScrollPhase`, and touchpad scrolling begins, updates and ends. On Wayland a notch also carries a `pixelDelta` of about 15 px, and Qt reports every wheel event as coming from a device of type `TouchPad`, so neither says which one it is.

**The scroll bar** is a `MouseArea` above the view's own mouse handling, so a drag on it never selects text or pans an image. It takes only the left button and passes the wheel on. It reaches `Metrics.scrollBarAreaSize` into the view, but leaves the outer `Metrics.resizeEdgeSize` pixels and the corners to the popup's resize handles. A drag sets the position as a fraction of the whole range with `KeyScroller.scrollTo()` or `scrollToX()`. While it is held, the thumb follows the pointer instead of the `Flickable`, because a `ListView` corrects its estimated height as it loads pages or chunks and the thumb would jump. At either end `scrollTo()` uses the list's `positionViewAtBeginning()` or `positionViewAtEnd()`, for the same reason.

### Which files the arrows move through

- **One file shown:** every file and folder next to it, in the order Dolphin shows that folder. Hidden files are included when Dolphin shows them, or when the shown file is hidden.
- **Several files shown:** only those files, in the order they were given.
- **At either end** the arrow does nothing. The list does not wrap.
- **The list is built once per `show`.** Files added to the folder while the popup is open are not in it.
- **The title shows the position** in this list, such as `3 / 12`, dimmed at its right edge, when the list holds more than one file. The name stays centred, with room kept for the widest position.

The folder view's list of entries uses the same order, without hidden files.

#### Following Dolphin's order

Dolphin has no API for its sort order, so `dolphinListingOrder()` in `dolphinviewsettings.cpp` reads Dolphin's own settings the way Dolphin's `ViewProperties` does, and `sortedEntries()` in `folderlisting.cpp` sorts the way its `KFileItemModel::lessThan` does.

- **Where the settings are.** `GlobalViewProps` in `dolphinrc` (default true) means one set for every folder, stored on `~/.local/share/dolphin/view_properties/global`. Otherwise each folder has its own: on the folder itself when it is in the home folder and writable, or under `view_properties/local/<SHA-1 of the folder's URL, in Base64>`. A folder with nothing stored uses the shared set.
- **How they are stored.** A `.directory` file in that folder with a `[Dolphin]` or `[Settings]` group wins. Otherwise the extended attribute `user.kde.fm.viewproperties#1` holds the same text.
- **What is read.** `SortRole`, `SortOrder`, `SortFoldersFirst`, `SortHiddenLast` and `HiddenFilesShown`, plus `SortingChoice` (natural, case-insensitive or case-sensitive names) from `dolphinrc`'s `[General]` and `DirectorySizeMode` from its `[ContentDisplay]`.
- **The Downloads folder** sorts newest first with folders mixed in, unless it has its own settings newer than `ViewPropsTimestamp`, as in Dolphin.
- **The comparison,** in order: hidden files last if `SortHiddenLast`; folders first if `SortFoldersFirst`, or always when sorting by size with folders counted; the sort role, reversed for a descending order; then the name, then the name compared case-sensitively.
- **Roles.** Name, size, modified, created, accessed and type. A folder's size is its number of entries, or 0 when Dolphin is set to show the content size. Type compares the translated type name, such as "PDF document". Times compare in whole seconds. Every other role, such as rating or duration, falls back to the name.
- **Names** compare the part before the extension first, then the extension, so `a.txt` comes before `a_b.txt`. Natural order compares numbers by value (`file2` before `file10`) and ignores case.
- **Not covered:** Dolphin's filter bar, search results, folders expanded in the tree view, and grouping by a different role than the sort. A `.hidden` file listing names to hide is ignored.

### Selecting the last file in Dolphin

Dolphin's selection does not follow the arrows while the popup is open: Dolphin offers no way to read its selection from outside. When the popup closes, though, Keek can hand the last file back:

- **When:** the popup was opened with one file, the arrows moved to a different file, `SelectInDolphin` is on (the default), and it closes with Space, Esc, a middle click, the close button in the title row or `keek hide`. Enter, which opens the file, does not select it.
- **How:** `DolphinSelection` lists the `org.kde.dolphin-<pid>` names on the session bus, in order, and asks each one's `/dolphin/Dolphin_1` (`org.kde.dolphin.MainWindow`) `isItemVisibleInAnyView(url)`. The first that answers true gets `openFiles([url], false)`, which in a window that already shows the folder clears that view's selection, switches to that tab or pane and selects the file. Every call is asynchronous, so a slow Dolphin never holds up `keekd`.
- **Never a new window.** `openFiles` would open a tab for a folder no window shows, so it is only called after `isItemVisibleInAnyView` says yes. When no window shows the folder, the log says `no Dolphin window shows <file>` and nothing else happens.
- **Only `Dolphin_1`.** Like Dolphin's own `ShowItems`, Keek asks each process's first window, which is the only one in a Dolphin started from the application menu.
- **The window is not raised.** Focus returns to whatever KWin picks when the popup closes, normally the Dolphin it was opened from.
- **Tests replace it** with `Controller::setDolphinSelector`. The `controller` and `previews` tests also run on a private bus, so they can never reach a real Dolphin.

### Clicking elsewhere

The popup closes when it loses keyboard focus, such as when you click Dolphin or another window. `PopupWindow` emits `focusLost` only after the popup has had focus while visible, so a popup KWin never focused, for example because of focus stealing prevention, does not close by itself. The controller closes it on the next turn of the event loop, and only if it has not got focus back and the popup has not been shown or closed since.

Closing this way never selects a file in Dolphin: the click that took focus away may have selected another file there already.

### Pinning

The pin button in the title row, P, or `keek pin` pins the popup. A pinned popup:

- **Stays open when it loses focus.** Esc, the close button in the title row, or Space in Dolphin on the file it shows still closes it.
- **Follows Space in Dolphin.** Dolphin's action runs `keek toggle`. On another file, `Controller::show` reuses the popup and asks `PopupWindow` not to take focus (`Focus::Keep`), so Dolphin keeps it and you can go on moving and pressing Space there. The log says `follow` instead of `show`. Dolphin only calls Keek on Space; moving the selection without Space does not change the preview.
- **Is not kept above other windows.** Wayland gives a window no way to ask for that, and KWin ignores `Qt::WindowStaysOnTopHint`: checked in a headless KWin session, where its `keepAbove` stayed false. Clicking another window that overlaps the popup still covers it.
- **Is unpinned when it closes.** The next popup starts unpinned. Pinning a hidden popup does nothing.

### Opening a file

Enter asks KWin for an activation token, so the application that opens gets focus, and then opens the file with `KIO::OpenUrlJob`. Executables are not run. Tests replace the opener with `Controller::setFileOpener`, so they never start an application.

## Commands

`keek` forwards each command to `keekd` over D-Bus.

| Command | What it does |
|---|---|
| `keek` | Open the Keek window, or bring it to the front. |
| `keek show <paths>` | Show the popup for these files. |
| `keek toggle <paths>` | Show the popup, or hide it if it is already showing the first of these files. |
| `keek hide` | Hide the popup. |
| `keek next` | Show the next file, as ↓ does. It fails if the popup is hidden. |
| `keek previous` | Show the previous file, as ↑ does. It fails if the popup is hidden. |
| `keek pin [on\|off\|toggle]` | Pin the popup, unpin it, or switch, as P does. With no argument it pins. It fails if the popup is hidden. |
| `keek source [on\|off\|toggle]` | Show a Markdown, CSV or TSV file as source or formatted, or switch, as Ctrl + U does. With no argument it shows source. It fails if the popup is hidden or the file has no source view. |
| `keek zoom in\|out\|reset\|<percent>` | Zoom the image, PDF, text file or table, as Ctrl + +, - and 0 do, or to a percentage such as `150`. It fails if the popup is hidden or the preview does not zoom. |
| `keek search [--match-case] <text>` | Search the text file, PDF or table, opening the search bar. Put `--` before a text that starts with `--`. It fails if the popup is hidden or the preview cannot be searched. |
| `keek search --next\|--previous\|--close` | Go to the next or previous match, or close the search bar. It fails if no search is open. |
| `keek state` | Print the current state as one line of JSON. |
| `keek screenshot <file>` | Save what the popup is drawing to an image file. It fails if the popup is hidden. |
| `keek screenshot --window <file>` | Save what the Keek window is drawing to an image file. It fails if the window is not open. |
| `keek quit` | Stop the daemon, and return once its bus name is free. |

Relative paths are resolved against the directory `keek` was run from. If `XDG_ACTIVATION_TOKEN` is set, `show`, `toggle` and opening the window pass it to the daemon.

Once Keek is installed, every command except `quit` starts the installed `keekd` if no daemon is running.

Exit codes:

| Code | Meaning |
|---|---|
| 0 | Success. |
| 1 | Usage error. |
| 2 | `keekd` is not running, cannot start, or did not answer. |
| 3 | `keekd` answered with an error. The message is on standard error. |

When D-Bus cannot reach `keekd`, `keek` runs `keekd --version` from its own folder to find out why:

- **`keekd` fails to load its libraries**, as after a Qt or KDE Frameworks update it was not built for: `keek` says to rebuild Keek and install it again, and prints the loader's message.
- **`keekd` runs but D-Bus could not start it**: `keek` prints D-Bus's error and points to `journalctl --user -t keekd`.
- **Otherwise** it prints "keekd is not running".

Dolphin shows nothing a command prints, so `keek show`, `keek toggle` and plain `keek` also send a desktop notification in the first two cases. The other commands only print, so scripts polling `keek state` do not flood the desktop.

### State

`keek state` prints these fields:

| Field | Meaning |
|---|---|
| `visible` | Whether the popup is showing. |
| `active` | Whether the popup has keyboard focus. |
| `pinned` | Whether the popup is pinned. |
| `resized` | Whether the popup's size was set by hand or by KWin, so it no longer follows the file. |
| `status` | `hidden`, `loading`, `ready` or `error`. Wait for `ready` or `error` before taking a screenshot. |
| `locked` | Whether the popup is asking for the file's password. The `status` is then `error`. |
| `file` | The file the popup is on, or `null`. Its preview may still be loading while an arrow is held. It keeps its value after the popup is hidden. |
| `files` | Every file passed to the last `show`. |
| `index` | The position of `file` in the list the arrows move through, from 0, or `null`. |
| `count` | How many files that list holds. |
| `renderer` | The renderer for `file`: `image`, `pdf`, `markdown`, `table`, `text`, `audio`, `video`, `folder`, `archive` or `fallback`, or `null`. |
| `mimeType` | The MIME type of `file`, or `null`. |
| `notice` | Why the fallback view is showing a file another renderer gave up on, such as a video that cannot be played, or `null`. |
| `source` | Whether a Markdown, CSV or TSV file is shown as source (`true`) or formatted (`false`), or `null` when hidden or not a file that can switch. |
| `zoom` | The zoom in percent, or `null` when the popup is hidden or the preview does not zoom. |
| `animation` | An animated image's playback, or `null`: whether it is `playing`, and the `frame` it shows, from 0. |
| `search` | The open search, or `null`: its `text`, `matchCase`, the `count` of matches, the `current` one from 0 or `null`, and `running` while a PDF is still being read. |
| `width`, `height` | The popup's size. |
| `activationToken` | Whether the last `show` carried an activation token. |
| `window` | Whether the Keek window is open. |
| `lastError` | The last error, or `null`. A successful `show` clears it. |

### D-Bus

- **Service:** `io.github._0xKa.keek`
- **Object:** `/Keek`
- **Interface:** `io.github._0xKa.keek.Keek`
- **Methods:** `Show(as paths, s activationToken)`, `Toggle(as paths, s activationToken)`, `Hide()`, `Next()`, `Previous()`, `SetPinned(b pinned)`, `TogglePinned()`, `SetSource(b source)`, `ToggleSource()`, `ZoomIn()`, `ZoomOut()`, `SetZoom(i percent)` (0 resets it), `Search(s text, b matchCase)`, `NextMatch()`, `PreviousMatch()`, `CloseSearch()`, `State() → s`, `Screenshot(s file)`, `OpenWindow(s activationToken)`, `ScreenshotWindow(s file)`, `Quit()`

Only one `keekd` can own the service name. A second one logs "keekd is already running" and exits with code 1.

### Logs

`keekd` writes one JSON object per line to standard error, with the fields `time`, `level`, `category` and `message`. Messages from Qt and KDE libraries go through the same format. A daemon started by D-Bus logs to the user journal: `journalctl --user -e | grep keek`.

## Trying a change

Run the daemon in one terminal and send it commands from another:

```bash
./build/bin/keek quit
./build/bin/keekd
```

```bash
./build/bin/keek show README.md
./build/bin/keek state
```

The real popup opens on the desktop. Space or Esc closes it. The first `keek quit` stops an installed daemon so that the one from `build/` can take the name.

To try the change from Dolphin, see "Trying a build in Dolphin" above.

## The screenshot page

```bash
cmake --build --preset dev --target screenshot-page
```

This shows every file in `tests/fixtures/` in an offscreen daemon and writes `build/screenshots/index.html`, with one screenshot per file. Open it after an interface change to see every case at once. It uses Qt's plain offscreen theme, not the Plasma colours.

## Tests

| Test | Label | What it covers |
|---|---|---|
| `renderers` | `unit` | Which renderer each sample file gets, text loading (encodings, truncation, binary data, copying across chunks, finding a line, code-file detection, pixel line widths, right-to-left detection and Windows line ends), settings and `SettingsDraft`, finding characters, words and lines in a PDF, image sizes, which images are animated, splitting a table into cells and finding its header and numbers, and folder and archive listings. |
| `listing` | `unit` | The order of the list the arrows move through, and which files it leaves out. |
| `controller` | `offscreen` | The controller and the popup in one process: show, toggle, hide, moving between files, held arrows, Enter, the close keys, the copy keys, closing on losing focus, pinning and following, playing and pausing animated images, asking for a PDF's password, the title buttons, the move and resize areas, selecting in Dolphin and screenshots. Runs on a private bus. |
| `previews` | `offscreen` | Every sample file shown in the popup and compared with its reference screenshot, plus the popup's size and how it fits each file while moving, the fade-in, the position in the title, keeping the old preview until the new one is ready, scrolling, the media keys and a thumbnail. Runs on a private bus. |
| `selection` | `offscreen` | Selecting with the mouse and the keys, and copying: dragging, double and triple clicks, Shift + click, Ctrl + A, dragging past the edge across chunks, dragging the scroll bar, line numbers (alignment, wrapped arrows, chunk boundaries, selection highlighting, number-column dragging and visibility settings), word wrap (sideways scrolling with Shift + wheel, touchpad and edge dragging, horizontal scroll marker, chunked range stability and right-to-left wrapping), the details and error lines, the names in a folder and an archive, the same in a PDF from the margin and across pages, and that the wheel still scrolls text and PDFs. It compares no reference screenshots, so it runs in both CI jobs. Runs on a private bus. |
| `search` | `offscreen` | Searching text files and PDFs: match positions, case, where a search starts, the keys and buttons of the search bar, moving to another file while searching, scrolling to a match down and sideways, highlights on wrapped and right-to-left lines, and in PDFs phrases across lines, a long file and scrolling to a match on another page. Runs on a private bus. |
| `markdown` | `offscreen` | Formatted Markdown previews: front matter stripping, HTML cleaning, blocking remote images without touching the network, code block and quote decorations, oversized file fallback to text, selection, copying, searching and zooming. Runs on a private bus. |
| `table` | `offscreen` | CSV and TSV previews: selecting and copying cells, searching, the header staying above its columns while scrolling and zooming, dragging the scroll bars, switching to text and back, and the notice on a file that is not shown in full. Runs on a private bus. |
| `zoom` | `offscreen` | Zooming images, PDFs and text with the keys, the wheel, a pinch and a double click: the point under the pointer stays still, the popup keeps its size, pictures are drawn again sharply, a photo too large to decode in full keeps its smaller version, panning, the text size kept between files, and previews that do not zoom. It sends made-up gesture events, so it does not show whether the compositor sends real ones. Runs on a private bus. |
| `dolphinselection` | `session` | `DolphinSelection` against fake Dolphin windows on a private bus: which window is asked, which one selects, and that a window that does not show the file is left alone. |
| `cli` | `session` | The real `keekd` and `keek` programs on a private session bus started by `dbus-run-session`. |
| `dolphin` | `dolphin` | A real Dolphin in a headless KWin session with throwaway settings. It triggers the Preview with Keek action with two files selected, checks what reaches the popup, and checks that KWin keeps the popup centred as it changes size. It moves to another file and closes, triggers the action again to see that Dolphin now passes that file, and checks that a folder no window shows opens no window. It also binds Space on a fresh account and checks that Dolphin merges the stub, that selection mode loses Space and gets it back, and that edits wait for Dolphin to close. |
| `shortcut` | `unit` | `scripts/dolphin-shortcut.sh` on a sample `dolphinui.rc` and on variants of it: binding, unbinding, a missing file, a custom shortcut and a layout it must refuse. |
| `appstreamtest` | none | Added by a KDE build module. It passes because there is no metadata to check yet. |

- **The tests use their own settings.** They run with `QT_QPA_PLATFORM=offscreen`, the software renderer, and `XDG_*` folders under `build/test-home/<test>/`, so the user's settings and an installed Keek do not affect them. Each test has its own folder, so `ctest --preset dev -j4` can run them side by side.
- **Run tests only through `ctest`.** Every test program starts by checking `tests/testenvironment.h`'s `isTestEnvironment()`: the offscreen platform and all four `XDG_*` folders inside `build/test-home/<test>/`. Run any other way, it skips every test. Run directly from a desktop session, the tests showed popups there, played sound, wrote the user's `keekrc` and Dolphin view settings, and `previews` replaced and then deleted the user's `~/.config/kdeglobals`, which reset Plasma's colours and theme. The `cli` and `dolphinselection` tests also need the private session bus `ctest` gives them.
- **The `dolphin` test triggers the action over D-Bus.** It does not press the real Space key, and a headless session cannot show whether KWin would refuse focus at stricter settings.

### CI

GitHub Actions runs `.github/workflows/ci.yml` on every push to `main` and every pull request. A push or pull request that only changes `docs/`, `README.md` or `LICENSE` does not start a run; start one by hand from the Actions tab if needed. A newer push cancels the run still going for the same branch. It has two jobs, and both must pass.

The `fedora` job runs in a `fedora:45` container. It installs the build packages, then:

1. Builds with `cmake --workflow --preset build`.
2. Runs the `unit` tests.
3. Runs the `controller`, `selection`, `search`, `markdown`, `table`, `zoom` and `cli` tests.
4. Runs the QML linter.
5. Runs the `clang-format` target and fails if it changed any file.
6. Renders the screenshot page and attaches it to the run as the `screenshots` artifact. Download it from the run's summary page to see how a change looks before merging it.

The `ubuntu` job runs in an `ubuntu:26.04` container, with the Ubuntu packages listed under "Requirements". It runs steps 1 to 4. Its Qt 6.10 is older than Fedora's, so it catches code that needs a newer Qt than `CMakeLists.txt` asks for. It skips the formatting check, because Ubuntu's `clang-format` is a different version from Fedora's and can format the same code differently, and the screenshot page, because the Fedora job already makes one.

`.github/workflows/release.yml` runs when a `v*` tag is pushed. It runs `ci.yml` as its first job, then publishes the GitHub release, as described under "Releasing".

Dependabot checks the actions the workflow uses once a week, set in `.github/dependabot.yml`, and opens one pull request for all their updates.

The `previews` and `dolphin` tests do not run in CI. The reference screenshots depend on this machine's fonts, and the `dolphin` test does not run reliably in the container. Run them locally when a change touches what they cover.

### Comparing two screenshots in a test

Compare two grabs of the popup with `looksTheSame()` from `tests/imagecompare.h`, not with `==`. The software renderer the tests use sometimes does not repaint the last step of the fade-in, so a grab taken right after `ready` can be 1 level out of 255 lighter than a later one. An exact comparison failed at random because of it.

### Reference screenshots

`previews` fails when more than 0.1% of the pixels differ from the reference by more than 40 levels in a channel. On failure it saves what the popup drew to `build/test-output/<file>.actual.png`.

The offscreen platform cannot draw video frames, so the video reference shows the control bar over an empty picture. A real or headless KWin session draws them; the commands under "Trying a change" work there too.

Besides the sample files, it shows three cases made at run time: `missing.png`, which does not exist, and `unreadable.txt` and `locked/`, which have no permissions. The last two are skipped when run as root. The test shows copies of the sample files, all dated 2 January 2026 at 03:04, and runs with `TZ=UTC`, so the dates in the popup do not change between checkouts. A thumbnail depends on the plugins installed, so no reference screenshot shows one; `comic.cbz` is checked by a separate test that only asks whether a thumbnail appeared.

Draw SVG sample files without `clip-path`: Qt's SVG renderer ignores it, so the clipped parts show. `tests/fixtures/folder/Pictures/photo.png` counts towards the folder size that `tst_renderers.cpp` expects.

The references depend on the fonts and the Breeze icons installed on the machine, so a font or Qt update can change them. After checking that the new output is right, regenerate them:

```bash
KEEK_UPDATE_REFERENCES=1 ctest --preset dev -R previews
```

## The Fedora package

`packaging/fedora/keek.spec` builds the RPM for Fedora COPR. It downloads the release tarball from GitHub, so a version can be packaged only after its GitHub release exists.

- **A release updates it.** `scripts/release.sh prepare` sets `Version`, resets `Release` to `1%{?dist}` and adds a `%changelog` entry.
- **COPR builds it by itself.** The last step of `release.yml` calls the webhook saved in the `COPR_WEBHOOK` secret. COPR then clones `main`, runs `.copr/Makefile` to make the source RPM, and builds it for every Fedora version the project [rhilal/keek](https://copr.fedorainfracloud.org/coprs/rhilal/keek/) has turned on. Without the secret, the step prints a warning and the release still succeeds.
- **To change the packaging without a release**, raise `Release`, add a `%changelog` entry, push, and rebuild the package from the COPR page.
- **A new dependency goes in the spec too**, under `BuildRequires`, and under `Requires` if it is a QML module or a program. COPR only builds after the release is published, so a missing one shows up late.
- **`BUILD_TESTING=ON` is needed.** Fedora's `%cmake_kf6` turns tests off, and `%check` then finds none. It runs the tests CI runs; `previews`, `dolphinselection` and `dolphin` are left out.
- **The service-menu file loses its executable bit** in the package. That is fine: KDE trusts a root-owned file under `/usr/share`. The copy under `~/.local` still needs the bit.
- **The package does not bind Space.** People turn it on in the Keek window. See [dolphin-shortcut.md](dolphin-shortcut.md).
- **A copy under `~/.local` hides the package**, so run `scripts/uninstall.sh` before trying the RPM on a machine that has one.

To make the source RPM by hand, on Fedora with `rpm-build` and `rpmdevtools`:

```bash
spectool -g -R packaging/fedora/keek.spec
rpmbuild -bs packaging/fedora/keek.spec
```

## Releasing

Versions follow [Semantic Versioning](https://semver.org/). A change that breaks something people rely on bumps the major number: a `keek` command or flag, the settings file, the installed files, or the Space binding and the `keek.desktop` and `preview` names behind it. New features bump the minor number and fixes the patch number.

### The version

The version is set once, in `project(keek VERSION x.y.z)` in the top-level `CMakeLists.txt`. Only the release script changes it.

`keek --version` and `keekd --version` print the output of `git describe`, which `src/version.cmake` writes to `keek_version.h` on every build:

| Build | Prints |
|---|---|
| From the commit tagged `v1.1.0` | `1.1.0` |
| Four commits after it | `1.1.0-4-g9c2e1a0` |
| With uncommitted changes | `1.1.0-4-g9c2e1a0-dirty` |
| From the release tarball, or with no `v*` tag in the history | The version in `CMakeLists.txt` |

The header is rewritten only when the version changes, so only `keek` and `keekd`'s `main.cpp` rebuild after a commit.

### The changelog

`CHANGELOG.md` follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/). Every change a person using Keek would notice adds a line under `## Unreleased`, in the same commit, grouped under `### Added`, `### Changed`, `### Fixed` or `### Removed`. Refactors, tests, CI and developer docs get no entry. A release turns `## Unreleased` into `## 1.1.0 - 2026-12-14` and starts a new `## Unreleased` above it.

**`## Unreleased` is never left empty.** While it has no entries it says `None.`, and the release script writes that line back. Remove it when you add the first entry; `prepare` refuses to go on if both are there.

### Making a release

1. Bring `## Unreleased` up to date against `git log v<last>..HEAD` and commit it.
2. Run `scripts/release.sh prepare 1.1.0`.
3. Run `git push --atomic origin main v1.1.0`.

`prepare` refuses to go on unless it is on `main` with a clean tree, not behind `origin/main`, the version is higher than the current one, `v1.1.0` does not exist yet, and `## Unreleased` has entries. Then it configures and builds from scratch, runs every test group, the QML linter and the formatting check, and stops at the first failure without changing anything. Last, it sets the version in `CMakeLists.txt` and the spec file, dates the changelog section, commits `Release 1.1.0`, tags `v1.1.0` and builds once more, so `build/` holds the release.

Pushing the tag starts `release.yml`:

1. It runs the same checks as CI, in `fedora:45`.
2. `scripts/release.sh check v1.1.0` fails unless the tag, `CMakeLists.txt`, the spec file and the changelog agree.
3. It makes `keek-1.1.0.tar.gz` with `git archive` and its `.sha256`. The same tag gives the same tarball with the same version of git, unlike the "Source code" archives GitHub makes on the fly.
4. It publishes the GitHub release `Keek 1.1.0` with both files, and the changelog section from `scripts/release.sh notes 1.1.0` as the notes.
5. It tells COPR to build the Fedora package. See "The Fedora package".

To build a release from its tarball:

```bash
tar xf keek-1.1.0.tar.gz && cd keek-1.1.0
cmake --workflow --preset build
```

A fix for an older release, when `main` already holds changes that should not ship yet, goes on a `release/1.1` branch made from `v1.1.0`. `prepare` works only on `main`, so that case is done by hand.
