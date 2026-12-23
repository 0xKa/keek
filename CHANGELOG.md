# Changelog

Every change people using Keek would notice, newest first. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and versions follow [Semantic Versioning](https://semver.org/).

## Unreleased

None.

## 1.7.0 - 2026-12-22

### Added

- CSV and TSV files open as a table, with a header row that stays in place and numbers aligned to the right. Cells can be selected, copied into a spreadsheet, searched and zoomed. Ctrl+U or the Source button shows the file as text. Files over 4 MiB show their first rows, with a notice.
- A PDF protected by a password asks for it in the popup instead of only showing an error. Enter unlocks it, and Keek remembers the password until the popup closes, without saving it anywhere. `keek state` prints `locked`.
- Animated images, such as GIF and WebP, play in the popup instead of showing only their first frame. K pauses and resumes them, and they start paused when Plasma's animation speed is set to instant. `keek state` prints `animation`.

## 1.6.0 - 2026-12-21

### Added

- Markdown files open formatted, with headings, lists, task lists, tables, quotes, local images, right-to-left text and syntax-highlighted code blocks. Remote images show their alt text without fetching from the network, and files over 256 KiB open as plain source. Formatted Markdown supports selection, copying (the copy button copies the Markdown source when nothing is selected), search and zoom.
- Ctrl+U, or the Source button in the title bar, switches a Markdown file between formatted and source until the popup closes. `keek source [on|off|toggle]` does the same from the command line, and `keek state` prints `source`.
- Links in formatted Markdown work: web and `mailto:` links open in your default application, `#heading` links scroll to that heading, and links to other Markdown files open in the popup with Alt+← and Alt+→ (or mouse back and forward buttons) to move through history.
- An "Open Markdown files as" setting on the Text files page lets you choose Formatted (the default) or Source.
- Ctrl+click opens `http://`, `https://` and `mailto:` links in text, code and Markdown source previews, as well as web, `mailto:` and internal page links in PDFs; holding Ctrl over a link underlines it and turns the pointer into a hand.
- Text files and PDFs can be searched: Ctrl+F, or the search button in the title, opens a search bar at the bottom of the popup. Matches light up as you type, Enter and Shift+Enter, or F3 and Shift+F3, move between them, and Esc closes the bar. The `Aa` button, or Alt+C, matches upper and lower case. The search stays open while you move to other files with ↑ and ↓.
- `keek search <text>`, `keek search --next`, `keek search --previous` and `keek search --close` search from the command line, and `keek state` prints the search.
- A "Title bar" page in the Keek window chooses which buttons the popup's title bar shows and in what order, and whether it shows the file's position, such as 21 / 32. A hidden button's shortcut keeps working.
- Right-clicking the popup's title bar opens a menu that shows or hides each button and the file's position at once, with a "Configure buttons…" entry that opens the Title bar page. A button the file cannot use says "Not for this file".
- The Keek window offers to use Space for previews when Dolphin does not do so yet, and a "Space key" setting on its General page takes Space or gives it back to Dolphin at any time. Dolphin has to be closed while the change is made. The setting shows whether Space is on, and the Keys page links to it while Space is off.
- An About page in the Keek window shows the version and links to the source code, the changes in each version and the place to report a problem.

### Changed

- The Keek window has a sidebar instead of tabs, with the settings split into General, Title bar, Text files, and Audio and video. The Defaults button resets only the page that is open, and Apply saves the changes from every page.
- The scroll bar in the popup can be dragged, for text files, PDFs and zoomed images. Clicking above or below it jumps there, and it stands out more under the pointer. Dragging it no longer selects the text underneath.
- Mouse wheel and touchpad scrolling in the popup now scroll at browser speed (following the system wheel scroll lines setting for mouse wheels, with smooth scrolling that speeds up when you spin the wheel fast, and faster touchpad tracking).
- Building Keek from source now needs `md4c`: `md4c-devel` on Fedora, or `libmd4c-dev` and `libmd4c-html0-dev` on Ubuntu.

## 1.5.0 - 2026-12-20

### Added

- Images, PDFs and text files can be zoomed: Ctrl+wheel or a touchpad pinch zooms around the pointer, Ctrl++ and Ctrl+- zoom in and out, Ctrl+0 goes back to the size the file opened at and Ctrl+1 shows it at 100%. Double-clicking an image switches between its opening size and 100%. Drag, scroll or use Ctrl+arrows to move around. The popup keeps its size, and the text size stays the same for the next files until you close it.
- `keek zoom in`, `keek zoom out`, `keek zoom reset` and `keek zoom 150` zoom from the command line, and `keek state` prints the zoom.
- Text previews show dimmed line numbers on the left, with `↪` markers on wrapped rows. Selected lines light up their numbers, and numbers are never copied. A "Line numbers" setting in the Settings tab lets you show them on all text files, on code files only, or never.
- A "Wrap to fit the popup" setting in the Settings tab lets you turn off line wrapping in text previews and scroll long lines sideways with Shift+wheel or the touchpad while the line numbers stay in place. Right-to-left files keep wrapping so their lines stay in view.
- Ctrl+C in the popup copies the file's full path, and Ctrl+Shift+C copies its name.
- A short message at the bottom of the popup confirms what Ctrl+C or Ctrl+Shift+C copied: the text, the path or the name.
- Text previews have a copy button in the title bar, next to pin. It copies the selection, or the whole file when nothing is selected, up to 10 MiB.
- Text files can be selected in the popup: drag to select, double click to select a word, triple click to select a line, Shift+click to extend and Ctrl+A to select everything. Ctrl+C copies the selection, and dragging past the top or bottom scrolls.
- A file's details, such as its type and size, and error messages can be selected and copied.
- The file names listed for a folder or an archive can be selected and copied, one at a time. A name shortened with "…" copies in full.
- Text in a PDF can be selected and copied the same way: drag, double click for a word, triple click for a line, Shift+click and Ctrl+A, across pages too. Scanned PDFs have no text to select.
- When `keekd` cannot start, `keek` says why and how to fix it, and pressing Space in Dolphin shows a notification instead of doing nothing.

### Changed

- The file's position in the list, such as 17 / 29, moved to the left end of the title bar.
- Moving between files with the arrow keys fits the popup to each file again, so it also shrinks for a smaller file instead of keeping the largest size it reached.
- Moving to a file of another size grows or shrinks the popup smoothly instead of snapping, following Plasma's animation speed. The file you leave fades out at its own size instead of being squeezed into the new one.

### Fixed

- Images are drawn at full sharpness on high-resolution screens with display scaling. Before, they were decoded at their unscaled size and looked soft.
- Moving to another file with the arrows no longer shows the old and new files on top of each other while the new one fades in.
- Keek keeps working after a Qt update. Before, a new Qt minor version stopped `keekd` from starting until Keek was rebuilt.
- Keek builds again with Qt 6.8 to 6.10, such as on Ubuntu 26.04. Version 1.4.0 needed Qt 6.11 or newer.

## 1.4.0 - 2026-12-12

### Changed

- The pin and close buttons sit closer to the popup's right edge.
- Large text and source files open much faster and use far less memory by laying out and highlighting only the visible chunks.
- Images and PDFs decode and render at their target size right away instead of redoing the work after the popup resizes.
- Opening files in large folders and previewing large folders or archives is faster.
- `keekd` starts faster by deferring shadow, image-format, and error-view setup until needed, and caches icons, renderer lookups, and thumbnail plugin lists.
- `keek quit` returns as soon as the daemon unregisters from D-Bus instead of polling.

### Fixed

- Archive and fallback previews wait for their contents before opening instead of flashing at a placeholder size and resizing.

## 1.3.0 - 2026-12-04

### Added

- A pin button in the popup's title, or P, keeps the popup open when you click elsewhere. While it is pinned, pressing Space on another file in Dolphin shows that file in the popup and leaves the focus in Dolphin, and Space on the file it shows closes it. `keek pin` does the same from the command line.
- A close button in the popup's title.
- A middle click anywhere on the popup closes it, as Esc does.
- You can move the popup by dragging its title, and resize it by dragging its edges or corners. A size you set, there or with KWin's own resizing and tiling, stays while you move between files, until the popup closes.

### Changed

- The popup has a soft shadow and a faint outline, so it stands out from the window behind it.
- The popup closes when you click outside it, instead of staying open behind the window you clicked.
- Dolphin's Preview with Keek action runs `keek toggle` instead of `keek show`. Restart Dolphin after updating so it picks up the new command.

## 1.2.0 - 2026-12-04

### Added

- Previews for zip, 7-Zip and tar archives: how many files and folders they hold, their packed and unpacked size, and their first entries. When everything sits in one folder, the list shows that folder expanded, as Dolphin's tree view does.
- A Keys tab in the Keek window that lists every key the popup understands.
- After moving to another file with the arrow keys, closing the popup with Space or Esc selects that file in Dolphin, if a Dolphin window shows its folder. A "Select the last file shown" checkbox in the Settings tab turns this off.
- The popup's title shows where the file sits in the list the arrow keys move through, such as `3 / 12`.

### Changed

- Dolphin's action is now called "Preview with Keek" instead of "Quick Look", and its ID is `preview` instead of `quicklook`. Run `scripts/install.sh` again with Dolphin closed to move Space to it: the shortcut script removes the old `quicklook` binding.
- Dolphin's menu entry for Keek shows Keek's icon instead of a generic preview icon.
- The popup no longer shrinks while you move between files with the arrow keys. It grows when a file needs more room, and starts from the file's own size again the next time it opens.
- Moving to another file keeps the current preview on screen until the next one is ready, then fades the new one in over it, instead of blanking the popup first. A spinner shows when the next preview takes a moment.
- Holding an arrow key moves quickly through the folder: the title follows every step, and the preview loads once you stop or let go.
- The arrow keys move through a folder in the order Dolphin shows it: its sort field and direction, folders first or mixed in, hidden files shown or not and hidden files last. The folder preview's list follows the same order.
- Folders in a folder's list of entries are marked with a chevron, as in Dolphin's tree view.
- Scrollbars in the Keek window sit at the window's edge and stay visible while there is more to scroll, as in other KDE settings pages.
- Building Keek now needs KDE Frameworks 6.23 or newer.

## 1.1.0 - 2026-12-03

### Added

- A Defaults button in the Settings tab that restores every setting to its default value once Apply is pressed.

### Changed

- The popup now scales its title, details, folder list and message text from the system font size instead of using fixed pixel sizes.
- The Settings tab in the Keek window now uses Kirigami's `FormLayout` and spacing units to match KDE's settings pages.
- `keekd` now falls back to the `org.kde.breeze` Qt Quick Controls style when no style is set by the environment or desktop theme and `qqc2-breeze-style` is installed.

## 1.0.0 - 2026-11-29

### Added

- Press Space in Dolphin to preview the selected files in a popup, and Space or Esc to close it.
- Previews for images, PDF documents, text and source code with syntax highlighting, audio, video and folders. Other files show Dolphin's thumbnail or their icon, with the type, size and modification date.
- Right-to-left text, such as Arabic and Hebrew, is laid out from the right, line by line.
- Large text files open at once: Keek reads the first 512 KiB and draws only the lines in view.
- The popup sizes itself to the file and fades in at Plasma's animation speed.
- The arrow keys move through the other files in the folder, in Dolphin's order, and Enter opens the file in its default application.
- Keys for audio and video: K plays or pauses, M mutes, and Shift + ← or → skips 5 seconds.
- Errors show the file's icon and details with what went wrong.
- The Keek window, from the application menu or `keek`, with a Settings tab: whether Keek stops after the popup closes and after how long, and whether audio and video start muted.
- The `keek` command: `show`, `toggle`, `hide`, `next`, `previous`, `state`, `screenshot` and `quit`.
- `scripts/install.sh` installs Keek under `~/.local` and binds Space in Dolphin, optionally with `--autostart`, and `scripts/uninstall.sh` removes it all.
