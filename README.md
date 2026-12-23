<p align="center">
  <img src="data/icons/keek.svg" width="128" alt="Keek logo">
</p>
<h1 align="center">Keek</h1>
<p align="center">Instant file previews for KDE's Dolphin.</p>

<p align="center">
  <a href="https://github.com/0xKa/keek/releases/latest"><img src="https://img.shields.io/github/v/release/0xKa/keek" alt="Latest release"></a>
  <a href="https://copr.fedorainfracloud.org/coprs/rhilal/keek/"><img src="https://img.shields.io/badge/Fedora-COPR-51a2da" alt="Fedora package on COPR"></a>
  <a href="LICENSE"><img src="https://img.shields.io/github/license/0xKa/keek" alt="License: GPL-3.0"></a>
</p>

Select a file in Dolphin and press **Space** to see what's in it, without opening an application. Use the arrow keys to look through the rest of the folder, and press Space again to close the preview.

<p align="center">
  <img src="docs/images/demo.gif" width="860" alt="Pressing Space in Dolphin opens a preview of an image, then the arrow keys move through code, a PDF, a Markdown file and a table">
</p>

<details>
<summary><h2>What it previews</h2></summary>

| | |
|---|---|
| ![A formatted Markdown file with a task list, a table and a code block](docs/images/screenshot-markdown.png)<br>**Markdown**, formatted, with a switch to the source | ![A PDF with every match for "whale" highlighted](docs/images/screenshot-pdf.png)<br>**PDFs**, with search, text selection and password support |
| ![A C++ file with syntax highlighting and line numbers](docs/images/screenshot-text.png)<br>**Text and code**, with syntax highlighting | ![A CSV file shown as a table](docs/images/screenshot-table.png)<br>**CSV and TSV**, as a table |
| ![The contents of a zip archive](docs/images/screenshot-archive.png)<br>**Archives**: zip, 7-Zip and tar | ![The contents of a folder](docs/images/screenshot-folder.png)<br>**Folders**, with their size and contents |
| ![The General page of Keek's settings, with the Space key turned on](docs/images/screenshot-settings-general.png)<br>**Settings** for the Space key and how Keek runs | ![The Title bar page of Keek's settings, with a list of buttons to show, hide and reorder](docs/images/screenshot-settings-title-bar.png)<br>**Title bar buttons** you can hide and reorder |

It also shows **images**, including animated ones, and plays **audio and video**. For any other file, you see its thumbnail or icon, type, size and date.

</details>

## Install

Keek needs KDE Plasma 6 and Dolphin.

### Fedora 44 and 45

```bash
sudo dnf copr enable rhilal/keek
sudo dnf install keek
```

The first time, `dnf` asks you to confirm the repository and its signing key. The default answer to its question about vendors is fine. Updates then arrive with the rest of your system.

### Other distributions

There is no package yet, so [build it from source](#build-from-source).

### Turn on the Space key

1. Close every Dolphin window.
2. Open **Keek** from the application menu.
3. Click **Use Space for previews**.

Space normally turns on Dolphin's selection mode, which stays available in Dolphin's menu. You can give Space back at any time on the same page.

<details>
<summary><h2>Keys</h2></summary>

| Key | Action |
|---|---|
| Space or Esc | Close the preview |
| ↑ ↓ or ← → | Show the previous or next file |
| Enter | Open the file in its default application |
| P | Pin the preview, so it stays open when you click elsewhere |
| Ctrl+F | Search in text, PDFs and tables |
| Ctrl+C | Copy the selected text, or the file's path |
| Ctrl+wheel or pinch | Zoom |
| Ctrl+U | Switch Markdown or CSV between formatted and source |
| K, M | Play or pause, mute |

The **Keys** page in the Keek window lists them all.

</details>

<details>
<summary><h2>Good to know</h2></summary>

- Keek is developed and tested on Fedora 45 with Wayland. It has not been tested on X11.
- Some videos need codecs that your distribution may not install by default.
- Keek stays in the background so previews open instantly. You can turn this off, or make Keek stop after a while, on the **General** page of its settings.

</details>

<details>
<summary><h2>Build from source</h2></summary>

1. Install the [build requirements](docs/development.md#requirements). There are package lists for Fedora and Ubuntu 26.04.
2. Build Keek:
   ```bash
   git clone https://github.com/0xKa/keek.git
   cd keek
   cmake --workflow --preset build
   ```
3. Close every Dolphin window, then install Keek under `~/.local` and turn on the Space key:
   ```bash
   scripts/install.sh
   ```

If you use the Fedora package, remove it first, so you don't end up with two copies.

</details>

<details>
<summary><h2>Uninstall</h2></summary>

- **Fedora package:** close Dolphin, open Keek and click **Give Space back to Dolphin**. Then run `sudo dnf remove keek`.
- **Built from source:** close Dolphin and run `scripts/uninstall.sh`. This also deletes your Keek settings.

</details>

<details>
<summary><h2>Help and feedback</h2></summary>

Found a bug, or a file that doesn't preview well? [Open an issue](https://github.com/0xKa/keek/issues) with your distribution and the output of `keek --version`.

[Changelog](CHANGELOG.md) · [Development guide](docs/development.md)

</details>

## License

[GNU General Public License, version 3](LICENSE)
