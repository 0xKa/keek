# Code style

The choices this project has made for C++, QML, Bash and CMake. Read it before editing a `.cpp`, `.h`, `.qml`, `.sh` or `CMakeLists.txt` file.

It lists only what is specific to Keek or has already caused a bug here. When an agent gets something wrong that a rule would have prevented, add the rule.

## Where logic goes

| Rule | Detail |
|---|---|
| State lives in `Controller` | The files being shown, the chosen renderer and the last error. Nothing else keeps a copy. |
| `DBusService` holds no logic | Each method checks its arguments, calls the controller, and turns a failure into a D-Bus error reply. |
| Window code lives in two classes | Creating, showing, focusing and grabbing the popup happen in `PopupWindow`, and the same for the Keek window in `MainWindow`. Nowhere else. |
| Views only report | A QML view draws one file and sets `ready` and `error`. It does not decide which file or which renderer. |
| Read QML state on demand | C++ asks the root item for `contentReady` and `contentError` when it needs them. Do not mirror them into C++ members; a missed change signal leaves the copy stale. |
| File work is C++ | Reading, decoding and measuring files belong in a C++ type exposed to QML, such as `TextFile` and `ImageInfo`. QML does not read files. |
| Highlight through `TextHighlighter` | It sets the text and the highlighting together. Do not use `SyntaxHighlighter` from `org.kde.syntaxhighlighting` in QML: it queues work on the old text's blocks, and replacing the text before that work runs crashed the daemon. |
| Text work stays linear | In a Qt Quick `TextEdit`, `QSyntaxHighlighter::rehighlight()` lays the whole document out again after every line it formats, and text set straight on the `QTextDocument` is drawn in full, not just the lines in view. `TextHighlighter` suspends the layout while it highlights and sets `ItemObservesViewport` on the `TextEdit`. Without them a 512 KiB file took 11 seconds and 230 MB. |

## C++

| Rule | Detail |
|---|---|
| No comments | Names and small functions carry the meaning. This includes licence headers. |
| Never load QML from a constructor | QML reads the controller's properties the moment it loads. Load it in a separate step once the object is fully built, as `PopupWindow::load()` does. This crashed the daemon twice. |
| Declare members in dependency order | A member used by another member's constructor comes first. In `Controller`, `m_window` is last. |
| Settings are one object per process | A settings type exposed to QML is a `QML_SINGLETON` with a private constructor and a static `create()` that returns `instance()` and keeps C++ ownership. Each window has its own QML engine, and a second instance would miss the other's change signals. With a public default constructor QML ignores `create()` and builds its own instance per engine, which left the Keek window blind to M in the popup. |
| `paint()` only draws images | A `QQuickPaintedItem`'s `paint()` runs on the scene graph's render thread. Prepare a `QImage` on the GUI thread and draw it there, as `FileIcon` and `Thumbnail` do. Calling `QIcon` from `paint()` reached KIconLoader from the render thread, and the popup sometimes showed no icons. |
| Qt macros, not keywords | `Q_SIGNALS`, `Q_SLOTS` and `Q_EMIT`, never `signals`, `slots` or `emit`. |
| String literals | `u"text"_s` for a `QString`, `"text"_L1` for comparisons and JSON keys, `QStringLiteral(MACRO)` when the text comes from a macro. No bare `"text"` where a `QString` is expected. |
| Ownership | `std::unique_ptr` for an object with no Qt parent, a parent for a `QObject` that has one. No bare `new` without one of the two. A `KJob` is the exception: it deletes itself when it finishes. |
| Properties for QML | Mark each `Q_PROPERTY` `FINAL`, and give every property that can change a `NOTIFY` signal. |
| QML types | Register with `QML_ELEMENT` in the header and list the files in `src/core/CMakeLists.txt`. Add `QML_UNCREATABLE` when QML must not create the type. |
| Errors | A function that can fail returns `bool` and fills a `QString *error`. No exceptions. |
| Translation | Text shown in the popup goes through `tr()`. Command-line output, D-Bus error replies and log messages stay in plain English, so scripts and agents can match them. |
| A new `QFutureWatcher` for each run | A watcher that is reused can still deliver the `finished` of the future it had before. `PdfSearch` took that for its own and gave up early. Keep it in a `std::unique_ptr` and make a new one. |
| Formatting | `.clang-format` holds the style. Run `cmake --build --preset dev --target clang-format` before committing C++ changes. |
| Logging | `qCInfo(lcKeek)` and `qCWarning(lcKeek)`. Never `qDebug()` or `std::cout` in the daemon; they break the JSON log. |
| File-local helpers | Put them in an anonymous namespace, not `static`. |
| Headers | `#pragma once`. Include the file's own header first, then project headers, KDE, Qt, and the standard library. |
| `keek` stays small | The command-line tool links only Qt Core and Qt D-Bus. Do not add Qt Gui or `keekcore` to it. |

## QML

| Rule | Detail |
|---|---|
| Lint stays clean | `cmake --build --preset dev --target all_qmllint` prints no warnings. Fix a warning; do not suppress it. |
| Typed properties | `required property Controller controller`, not `var` or `QtObject`. Cast a `Loader` item with `as` before using it. |
| Qualify by `id` | Write `root.controller` and `view.width`, never a bare name from an outer scope. |
| Views extend `PreviewView` | The root of every view is `PreviewView`. It reads the file from its own `source`, and the controller's error and notice from `fileError` and `notice`, which `Popup.qml` sets. Never from the controller, whose current file can move on before the preview does. |
| No popup keys in views | Space, Esc, Enter and the arrows without modifiers belong to `Popup.qml`. A view handles only its own keys, such as Ctrl + ↑ or Page Down, and leaves the rest unaccepted. |
| Ignore key repeat on close and open | The Space, Esc and Enter handlers return early when `event.isAutoRepeat` is set. Held arrows keep moving. |
| Sizes from `Metrics` | Margins, heights, font sizes and opacities in popup views come from the `Metrics` singleton. No inline numbers for layout; add a named value there instead. The Keek window uses `PageSection` and `Kirigami.Units`, leaving the popup free of Kirigami. Do not use `Kirigami.FormLayout` there: beside the sidebar it centres the settings away from the page's heading, and it pushes long descriptions off the page instead of wrapping them. |
| Shared pieces | Use `FileOverview` for a file's icon, details and an optional message, `FileSummary` when the details come from elsewhere, `EntryList` for a short list of entries with icons, `KeyScroller` for scrolling keys, `ScrollMarker` for a scroll bar, `PreviewView`'s zoom for anything that zooms, `SearchResults` for anything that can be searched, `SelectionArea` for selecting with the mouse in a long text and `SelectableLine` for a single line that can be selected. Do not copy their blocks. |
| Errors are reported, not drawn | A view sets `error` to a sentence that says what went wrong, ending with a full stop. `Popup.qml` draws every error the same way: the file's icon and details with the message below. |
| Colours from the palette | Use `palette.window`, `palette.base` and `palette.text`. No hard-coded colours, so light and dark themes both work. The one exception is the white behind a PDF page, which is paper. |
| No two QML files that name each other | When `A.qml` has a property or parameter of type `B` and `B.qml` one of type `A`, Qt 6.10 reports a cyclic dependency and loads neither, so the popup never opened on Ubuntu. Qt 6.12 accepts it, so local tests pass. Give one of them a base type, as `LineSelection` does with `TextEdit`. |
| Names that do not shadow | Do not name a property after one `Item` already has, such as `scale`, `opacity` or `state`. It replaces the built-in one and moves things in odd ways. The same goes for a signal: a property named `position` on a `MouseArea` adds its own `positionChanged`, and the area's `onPositionChanged` never sees the pointer move. |
| Centre `ListView` delegates from inside | A `ListView` places its delegates at x = 0. Make the delegate as wide as the list and centre the content inside it. |
| Anchor a `Repeater`'s delegates by `id` | Write `summary.horizontalCenter`, not `parent.horizontalCenter`. A delegate loses its parent before it is destroyed, and the `parent` binding then runs once more and logs a TypeError, which fails the tests. |
| No `TableView` for a grid that scrolls far | It estimates where columns are after a long jump, so anything lined up with them drifts. `TableFileView` places its cells from known positions instead. |
| No stale content | Set `cache: false` on an `Image`. `Popup.qml` unloads both preview slots when the popup hides, and every move loads a fresh view instead of changing the `source` of an existing one. |
| Delay work with a `Timer`, not `Qt.callLater` | In a view, `Qt.callLater(view.method)` can run while the view is being destroyed and logs a TypeError. A `Timer` with `interval: 0` goes away with the view. |
| Short text on a small `ToolButton` | Draw it with a `Text` inside the button, as `Aa` in `SearchBar.qml` does. Breeze pads a button's own `text` and cuts it to "…", which the plain style the tests use does not show. |
| No page width from wrapped text | A wrapping `Label` reports the width of its whole text on one line as its `implicitWidth`. `WindowPage` has a fixed `implicitWidth` because the Keys page otherwise opened the window 1500 pixels wide. |
| Text for the user | Wrap it in `qsTr()`. |
| Window scroll areas reach the edge | Build a page of the Keek window on `WindowPage`, which does this. Its `ScrollView` fills the page without margins and sets `ScrollBar.vertical.policy: ScrollBar.AlwaysOn`. Put the margins inside, around the content. Breeze then docks the scrollbar at the window's edge and hides it when everything fits. The default policy draws a transient bar over the content that shows only on hover. |
| Popup controls never take focus | In the popup's views, give every `Button`, `ToolButton` and `Slider` `focusPolicy: Qt.NoFocus`. A focused control would swallow Space and the arrows. The search field and the password field are one exception, and the rows of the title bar's menu, which hold the focus only while it is open, are the other. Controls in the Keek window keep their focus, so it works from the keyboard. |
| Follow a setting with `Binding on` | A control that shows a setting follows it with `Binding on checked { value: ... }` and writes user edits back (`onToggled`, `onValueChanged`, `onActivated`) to `SettingsDraft`. A plain `checked: ...` binding breaks the first time the control is clicked, and then misses later updates from Defaults or changes made elsewhere, such as M in the popup. |
| Change a C++ list from C++ | A `list<string>` that a QML function returns empty cannot be assigned to a `QStringList` property: QML prints "Cannot assign an unknown type" and keeps the old value. Turning the last hidden title button back on was ticked but never saved. Give the C++ type an invokable such as `setButtonShown()` instead. |
| One notify signal per setting | `Binding on` writes its value again whenever the property's notify signal fires. When two settings shared one signal, changing one wiped an unapplied edit to the other. A shared `changed` signal is fine for C++ listeners, beside the per-property ones. |
| Colour controls from the view's palette | Set `color` on a `Label` and `icon.color` on a button from `view.palette`. The Controls style may use other colours than the popup's background. |
| Select text from your own state | A `TextEdit` that shows a selection kept elsewhere calls `select()` when that state changes, or when `TextHighlighter` emits `applied`. Never from `onTextChanged`: on Qt 6.10 `select()` emits `textChanged` before it moves the selection, and the handler called itself until the stack ran out. A binding that reads the `TextEdit`'s `length` loops the same way. |
| Curve-rendered shapes only in views | `Shape.CurveRenderer` loses its drawing when the popup is hidden and shown again, and a shape that was synced before stays blank. Use it only in views, which are created for each preview. A shape that lives as long as the popup, such as `CheckMark` in `CopyNotice`, keeps the default renderer. Offscreen tests don't show this; check it in a headless KWin session. |
| `sourceSize` is in device pixels | Qt does not multiply an `Image`'s or a `PdfPageImage`'s `sourceSize` by the pixel ratio. Multiply by `Screen.devicePixelRatio` yourself, or the picture is soft on a scaled screen. |
| Do not name an `id` after the property it is bound to | `KeyScroller { flickable: flickable }` binds the property to itself. Give the `Flickable` another `id`, such as `pan`. |
| Handle wheel in `MouseArea`, not a child `WheelHandler` | Placing a `WheelHandler` inside `SelectionArea` (`MouseArea`) prevented middle clicks from reaching the ancestor `TapHandler` in `Popup.qml`. Use `MouseArea.onWheel` and set `wheel.accepted = false` for events to pass through. |
| No sound in tests | Anything that shows audio or video runs with `KEEK_AUTOPLAY=0`. |

## Bash

| Rule | Detail |
|---|---|
| Start with `set -euo pipefail` | Leave out `-e` only in a script that reports failures itself, as `tests/dolphin-session.sh` does. |
| Never touch the user's session | A script that starts `keekd` or Dolphin sets throwaway `XDG_*` folders and a private bus with `dbus-run-session`. |
| Keep throwaway paths short | A Wayland socket path cannot exceed 108 bytes. Use `mktemp -d /tmp/keek-XXXXXX`. |
| Poll, do not sleep | Wait for a condition with a bounded loop on `keek state`. A fixed `sleep` is either slow or flaky. |
| No comments | Same as the C++ rule. |

## CMake

| Rule | Detail |
|---|---|
| One source for names | The application ID is `KEEK_APP_ID` in the top-level file. Files that need it are generated with `configure_file`. |
| New tests go through `keek_add_test` | Then add the test with a label: `unit`, `offscreen`, `session` or `dolphin`. Call `keek_test_environment(<name>)` for it, which gives it its own settings folder, so it cannot read the user's settings or another test's, and start its `initTestCase()` with `if (!isTestEnvironment()) { QSKIP(runThroughCtest); }` from `tests/testenvironment.h`, so running the program directly cannot touch the user's desktop or files. |
| Let a layout settle before clicking | An item that has just become visible has no size or place until the next frame, and a click then misses it. In `tst_controller.cpp`, use `clickOnceSettled()` for anything that appears during the test. It failed on Ubuntu and passed on Fedora. |
| Shared test helpers | `tests/fixtures.h` gives the path of a sample file and copies the sample files with a fixed date, and `tests/imagecompare.h` compares screenshots. Do not redefine them in a test. |
| QML compiles to bytecode only | `src/core/CMakeLists.txt` passes `--only-bytecode` to qmlcachegen. The default also compiles QML to C++ that calls Qt's private API, tied to one Qt minor version, and a Qt 6.11 build of `keekd` refused to start once Fedora shipped Qt 6.12. Check with `objdump -T build/bin/keekd \| grep PRIVATE_API`, which must print nothing. Measured against the C++ build, startup and previews were within 1 ms. |
| Link only what is used | Do not add a Qt or KDE component to `find_package` until code needs it. |
