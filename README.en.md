<p align="center">
	<a href="README.md"><img src="https://img.shields.io/badge/Espa%C3%B1ol-30363D?style=for-the-badge" alt="Leer en español" /></a>
	<a href="README.en.md"><img src="https://img.shields.io/badge/English-238636?style=for-the-badge" alt="English (current language)" /></a>
</p>

<p align="center">
	<img src="assets/logo.svg" alt="SystemShredder logo" width="140" />
</p>

<h1 align="center">SystemShredder</h1>

<p align="center">
	<a href="https://github.com/FranciscoFdez05/SystemShredder/releases/latest"><img src="https://img.shields.io/badge/version-1.0.0-3DDC97" alt="Version 1.0.0" /></a>
	<a href="https://github.com/FranciscoFdez05/SystemShredder/actions/workflows/ci.yml"><img src="https://img.shields.io/github/actions/workflow/status/FranciscoFdez05/SystemShredder/ci.yml?branch=main&label=CI&logo=github" alt="CI status" /></a>
	<a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-blue" alt="MIT license" /></a>
</p>

<p align="center">
	<img src="https://img.shields.io/badge/Windows-10%20%7C%2011-0078D4" alt="Works on Windows 10 and 11" />
	<img src="https://img.shields.io/badge/architecture-x64%20%7C%20x86%20%7C%20ARM64-6E7681" alt="x64, x86 and ARM64 architectures" />
	<img src="https://img.shields.io/badge/C-11-A8B9CC" alt="Written in C11" />
</p>

SystemShredder is a Windows utility for checking, unlocking and destroying files from the right-click menu or the command line. It computes and verifies hashes, shows which program has a file open, closes stuck processes and deletes files by overwriting their contents. It is for anyone who wants these tasks close at hand, in windows or in scripts.

> [!NOTE]
> SystemShredder is an independent project. It is not an official product of Microsoft or VirusTotal, nor is it endorsed by those companies.

<p align="center">
	<img src="assets/preview.en.png" alt="SystemShredder verification window with twelve intact files and one altered" width="840" />
</p>

## ✨ Features ✨

- **Hashes:** CRC32, MD5, SHA-1, SHA-256, SHA-384 and SHA-512 in a single read, computed in parallel.
- **Verification:** checks a file against its published hash, checks `SHA256SUMS`, `.md5` or `.sfv` lists and compares two files byte by byte.
- **Secure shredding:** overwrites with random data and a final pass of zeros, verifies it on disk, hides the name and deletes. It covers alternate data streams and never follows links.
- **Locks:** shows the programs using a file or folder and lets you close them.
- **Force close:** terminates processes by name or PID and refuses those critical to Windows.
- **Information:** digital signature, Internet origin, dates and hidden streams.
- **Duplicates:** groups identical files in a folder. It only reports; it never deletes.
- **Protection:** refuses critical system paths and asks before destroying anything.
- **Two languages:** Spanish and English, following the Windows language.

## 🖥 Requirements

**To use it**

- Windows 10 or 11.
- Administrator rights to install it, close processes that are not yours and delete on restart. The windows ask for them through UAC, also to shred files; `ftool shred` only needs them if your user cannot modify the file. Everything else works without them.

**To build it**

- Visual Studio with the C++ tools, or MinGW-w64 (`gcc` and `windres`).
- Python 3, only to check the translations.

## 📦 Installation guide ⚙

### Installer

1. Download the file for your computer:

   | Computer | Installer | Portable | Command line |
   |---|---|---|---|
   | 64-bit Windows (AMD/Intel) | [Installer](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SystemShredder-1.0.0-win-x64-setup.exe) | [Portable](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SystemShredder-1.0.0-win-x64-portable.exe) | [CLI](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/systemshredder-cli-1.0.0-win-x64.exe) |
   | Windows on ARM | [Installer](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SystemShredder-1.0.0-win-arm64-setup.exe) | [Portable](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SystemShredder-1.0.0-win-arm64-portable.exe) | [CLI](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/systemshredder-cli-1.0.0-win-arm64.exe) |
   | 32-bit Windows | [Installer](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SystemShredder-1.0.0-win-x86-setup.exe) | [Portable](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SystemShredder-1.0.0-win-x86-portable.exe) | [CLI](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/systemshredder-cli-1.0.0-win-x86.exe) |

2. Open the installer, choose **Install** and accept the administrator prompt.

It adds SystemShredder to the right-click menu, *Send to* and the Start menu, and makes the `ftool` command available in new terminals. The desktop icon is optional. If you already had another version, it is updated.

The programs are not digitally signed, so Windows SmartScreen may show a warning. You can check the download with [`SHA256SUMS`](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SHA256SUMS).

### Portable and command line

They run without installing anything:

- **Portable:** open it to choose files, or drag them onto it.
- **Command line:** the same commands as `ftool`, for terminals and scripts.

### From source

1. Clone the repository:

   ```powershell
   git clone https://github.com/FranciscoFdez05/SystemShredder.git
   cd SystemShredder
   ```

2. Build `ForceTool.exe` and `ftool.exe`. With MinGW-w64, `make` works too:

   ```powershell
   powershell -ExecutionPolicy Bypass -File build.ps1
   ```

3. To install them, open `ForceTool.exe` and choose **Install**, or use `install.ps1`, which also builds the programs if they are missing. You can also right-click it and choose *Run with PowerShell*:

   ```powershell
   powershell -ExecutionPolicy Bypass -File install.ps1
   ```

To sign the programs, see [Code signing](DOCUMENTATION.en.md#code-signing).

### Uninstall

Go to Settings → Apps → SystemShredder, or open SystemShredder from the Start menu and choose **Uninstall**.

## 📋 User guide 🕹

> [!WARNING]
> SystemShredder destroys files irreversibly and terminates processes. Use it only on systems and data you own or are authorized to manage. The author is not responsible for data loss.

### Context menu

Right-click a file or folder and choose **SystemShredder**. If you select several items, a single window opens for all of them.

| On files | What it does |
|---|---|
| Calculate Hashes | Every hash at once, with *Copy*, *Save .sha256* and *VirusTotal* |
| Verify Hash... | Compares with the clipboard or the checksum file next to it, or checks a whole list |
| File Info | Signature, origin, dates and hidden streams; can remove the Internet mark |
| What's Using This? | Shows the programs using the file and can close them |
| Force Close | Closes the program. On a document, offers to close whatever has it open |
| Delete on Restart | For files that refuse to go away. Does not overwrite |
| Shred File | Overwrites, verifies and deletes |

| On folders | What it does |
|---|---|
| Calculate Hashes | Lists the SHA-256 of all its files and can save a `SHA256SUMS` |
| Verify SHA256SUMS | Checks the folder against its checksum file, in green or red |
| Find Duplicates | Groups identical files |
| What's Using This? | Shows the programs using any file inside |
| Shred Folder | Destroys the folder and everything in it |

The folder actions are also available on the empty area of an open folder, except *Shred Folder*.

<p align="center">
	<img src="assets/verify-hash.en.png" alt="SystemShredder hash window with a matching SHA-256" width="735" />
</p>

*VirusTotal* opens the page for that SHA-256 in your browser: only the hash is sent, never the file.

<p align="center">
	<img src="assets/duplicates.en.png" alt="SystemShredder duplicate files window with three groups" width="840" />
</p>

### Other ways to open it

- **Send to → SystemShredder**, the Start menu icon, or dragging files onto the program: asks what to do with them.
- **Other file managers:** those that show the Windows context menu get the same entries. For the rest, set up a `"C:\Program Files\SystemShredder\ForceTool.exe" "<path>"` command.
- **Double-clicking** a `.sha256`, `.sha384`, `.sha512`, `.sha1`, `.md5` or `.sfv` file: checks the list, unless another program already opens them.

### Command line

Use `ftool` in terminals and scripts. `ForceTool.exe`, the windowed program, accepts the same commands, but the console does not wait for it to finish.

| Command | What it does |
|---|---|
| `ftool hash <file...>` | Computes hashes; wildcards allowed |
| `ftool verify <file> [hash]` | Checks a file against a hash or the checksum file next to it |
| `ftool check <sums>` | Checks a list (`SHA256SUMS`, `.md5`, `.sfv`...) |
| `ftool compare <a> <b>` | Compares two files byte by byte |
| `ftool dupes <folder...>` | Finds duplicate files |
| `ftool info <file>` | Dates, origin, digital signature and hidden streams |
| `ftool unblock <file>` | Removes the "downloaded from the Internet" mark |
| `ftool shred <path...>` | Overwrites, verifies and deletes |
| `ftool reboot-delete <file...>` | Deletes on the next restart, without overwriting |
| `ftool locks <path...>` | Shows which processes lock files or folders |
| `ftool unlock <path...>` | Closes the processes locking them |
| `ftool kill <process\|pid>` | Terminates processes by name or PID |
| `ftool help`, `ftool version` | Shows the help or the version |

```powershell
ftool hash *.iso --out SHA256SUMS
ftool check SHA256SUMS
ftool verify image.iso 9f86d081884c7d659a2feaa0c55ad015a3bf4f1b2b0b822cd15d6c15b0f00a08
ftool shred "C:\Data\secret.txt" --passes 7 -y
```

### Settings

| Option | Default | What it does |
|---|---|---|
| `--algo <alg>` | `sha256` | `crc32`, `md5`, `sha1`, `sha256`, `sha384`, `sha512`, `all`, or several separated by commas |
| `--out <file>` | | For `hash`, saves the checksums to a file that `check` can read |
| `--passes <n>` | `3` | For `shred`, passes from 0 to 99; `0` only deletes |
| `--no-verify` | Verifies | For `shred`, does not re-read the disk to verify the wipe |
| `-r`, `--recursive` | No | For `hash` and `shred`, includes whole folders |
| `-y`, `--yes` | No | Does not ask for confirmation |
| `-f`, `--force` | No | Allows protected paths and critical system processes |
| `-q`, `--quiet` | No | Shows only results, warnings and errors |

The `FTOOL_LANG` environment variable (`es` or `en`) overrides the language. The context menu names always follow the Windows language.

**Exit codes:** `0` success · `1` usage · `2` not found · `3` access denied · `4` partial · `5` internal error · `6` cancelled · `7` mismatch.

### Limitations

SSDs, USB sticks and synced or snapshotted folders may keep old copies that no program can overwrite. For sensitive data on those, use disk encryption such as BitLocker.

### Troubleshooting

| Problem | Solution |
|---|---|
| It is not in the first Windows 11 menu | It is under *Show more options*; Shift + right-click opens it directly. With the classic menu it is already in the first one |
| In *Files* it appears in a submenu | In Settings → General, under the context menu options, turn off moving shell extensions to a submenu. The wording varies by version |
| In *rustyfiles* it appears in a submenu | In Settings → Context menu, turn off *Move shell extensions to a submenu* |
| The console does not recognize `ftool` | Open a new console. If it still fails, open the installer and choose *Update or repair* |

### Documentation

- [Full documentation](DOCUMENTATION.en.md)
- [Changelog](CHANGELOG.md)

## 🤝 Contributing 🤝

1. Fork the repository and create a branch: `git checkout -b feature/name`.
2. Make your changes following the modules in `src/`, and build without warnings.
3. Pass the tests:

   ```powershell
   powershell -ExecutionPolicy Bypass -File tests/run-tests.ps1
   python tests/check-strings.py
   ```

4. Open a pull request describing the change.

Bugs and ideas go in [Issues](https://github.com/FranciscoFdez05/SystemShredder/issues). CI builds, tests and drafts each version, which is then published by hand. The steps are in [Releasing a version](DOCUMENTATION.en.md#releasing-a-version).

## 📜 License

SystemShredder is distributed under the [MIT license](LICENSE). It includes no third-party code: it only uses Windows libraries.

---

<p align="center">Developed with ❤ by <a href="https://github.com/FranciscoFdez05">Francisco</a></p>
