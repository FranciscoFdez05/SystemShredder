[🇪🇸 Español](docs/README-ESP.md) | [🇬🇧 English](README.md)

# ForceTool / SystemShredder
---
![Version 1.0.0](https://img.shields.io/badge/version-1.0.0-3DDC97)

Native Windows utility written in C to manage locked processes and files
through the Windows API. It terminates stubborn processes, reveals what holds a
file open, securely destroys files (multi-pass overwrite) and computes file
hashes — all through **native windows** from the context menu, or from the
command line.

![alt text](img/image.png)

## ✨ Features ✨ 
---
* **Hashing** — CRC32, MD5, SHA-1, SHA-256 (default), SHA-384 and SHA-512 in a
  single read, computed in parallel through the native **BCrypt (CNG)** API.
* **Integrity checks** — verify a file against a published hash (algorithm
  auto-detected), check `SHA256SUMS` / `.md5` / `.sfv` lists and compare two
  files byte by byte.
* **Secure Shred** — random passes plus a final zero pass, **verification read
  from disk**, alternate data streams, **name obfuscation and truncation**, and
  a **reboot-delete fallback**. Links are never followed.
* **Locks** — uses the **Restart Manager API** to show, and optionally close,
  the programs that have a file open.
* **Force Kill** — terminates processes by **name** or **PID** using
  `SeDebugPrivilege`; processes critical to Windows are refused.
* **File info** — Authenticode signature, Internet origin (*Mark of the Web*),
  dates and hidden streams.
* **Native GUI** — real windows with live progress, no console flashes;
  elevates via **UAC** only when needed.
* **Safety** — protects critical system paths (unless `--force`), confirms
  before destroying (unless `-y`), and uses clear exit codes.

## 🖥️ Requirements
---
* **Operating System:** Windows 10 / 11.
* **Compiler** (only to build it): MinGW-w64 (GCC + `windres`) or Visual Studio with C++ tools.
* **Permissions:** `kill`, `unlock` and `shred` may need Administrator (the
  context menu elevates via UAC); the rest do not.

## 📦 Installation Guide ⚙️
---
| Windows | Installer | Portable | Command line |
| --- | --- | --- | --- |
| 64-bit (AMD/Intel) | [Setup](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SystemShredder-1.0.0-win-x64-setup.exe) | [Portable](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SystemShredder-1.0.0-win-x64-portable.exe) | [CLI](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/systemshredder-cli-1.0.0-win-x64.exe) |
| ARM | [Setup](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SystemShredder-1.0.0-win-arm64-setup.exe) | [Portable](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SystemShredder-1.0.0-win-arm64-portable.exe) | [CLI](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/systemshredder-cli-1.0.0-win-arm64.exe) |
| 32-bit | [Setup](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SystemShredder-1.0.0-win-x86-setup.exe) | [Portable](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SystemShredder-1.0.0-win-x86-portable.exe) | [CLI](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/systemshredder-cli-1.0.0-win-x86.exe) |

**Installer** (recommended): open it → **Install**. It asks for administrator
once, installs to *Program Files*, adds SystemShredder to the top of the
right-click menu and to the Start menu, and makes `ftool` available in new
terminals. It upgrades any previous version.

**Portable:** a single `.exe` that needs no installation. Open it and choose
files, or drag them onto it. **Command line:** `ftool` as a single file.

The programs are not digitally signed, so Windows SmartScreen may show a warning.
Check your download with [`SHA256SUMS`](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SHA256SUMS). See the
[changelog](CHANGELOG.md) and the [documentation](DOCUMENTATION.en.md).

**From source:** right-click `install.ps1` → *Run with PowerShell*; it builds and
opens the installer. To build only: `.\build.ps1` (MinGW-w64 or Visual Studio) or
`make`.

**Uninstall:** Settings → Apps → SystemShredder, or `ForceTool.exe` →
*Uninstall*.

**Not in the first menu?**
* *Windows 11 Explorer* with the new menu lists it under *Show more options*
  (Shift + right-click opens that menu directly). With the classic menu it is
  already in the first one.
* *Files*: Settings → General → context menu options, turn off moving shell
  extensions to a submenu (the wording varies by version).
* *rustyfiles*: Settings → Context menu → turn off *Move shell extensions to a
  submenu*.

## 📋 Usage Guide 🕹️
---
### Context Menu (recommended)
Right-click → **SystemShredder**. The menu follows the Windows language
(Spanish, or English for any other). Selecting several items opens one window
for all of them.

| On files | What it does |
| --- | --- |
| Calculate Hashes | Every hash at once, with *Copy*, *Save .sha256* and *VirusTotal*. |
| Verify Hash... | Compares with the clipboard, a `.sha256` next to it, or checks a whole list. |
| File Info | Signature, origin, dates and hidden streams; can remove the Internet mark. |
| What's Using This? | Lists the programs using the file and can close them. |
| Force Close | Closes the program. On a document, offers to close whatever has it open. |
| Delete on Restart | For files that refuse to go away. Does not overwrite. |
| Shred File | Overwrites, verifies and deletes. |

| On folders (*) | What it does |
| --- | --- |
| Calculate Hashes | Lists the SHA-256 of all its files and can save a `SHA256SUMS`. |
| Verify SHA256SUMS | Checks the folder against its checksum file, in green or red. |
| Find Duplicates | Groups identical files. It only reports; it never deletes. |
| What's Using This? | Programs using any file inside. |
| Shred Folder | Destroys the folder and everything in it. |

(*) Also on the empty area of an open folder, except *Shred Folder*.

**Other file managers.** Those that show the Windows context menu get the same
entries. For the rest, use **Send to → SystemShredder**, drag files onto
`ForceTool.exe`, or set up a custom command `ForceTool.exe "<path>"`: it asks
what to do with them.

Double-clicking `.sha256`, `.sha512`, `.sha1`, `.md5` or `.sfv` checks the list,
unless another program already opens them. *VirusTotal* opens the web page for
that SHA-256 in your browser: only the hash is sent, never the file.

Destructive actions ask for confirmation and request admin via UAC.

### Command line
Use `ftool.exe` in terminals and scripts. `ForceTool.exe` accepts the same
commands, but as a GUI program the shell does not wait for it to finish.

```
ftool hash    <file...>        Compute hashes (wildcards allowed)
ftool verify  <file> [hash]    Check a file against a hash or its .sha256/.md5 file
ftool check   <sums>           Check a list (SHA256SUMS, .md5, .sfv...)
ftool compare <a> <b>          Compare two files byte by byte
ftool dupes   <folder...>      Find duplicate files (report only)
ftool info    <file>           Dates, origin, digital signature, hidden streams
ftool unblock <file>           Remove the "downloaded from the Internet" mark
ftool shred   <path...>        Overwrite, verify and delete files
ftool reboot-delete <file...>  Delete on next restart, without overwriting
ftool locks   <path...>        Show which processes lock files or folders
ftool unlock  <path...>        Close the processes that lock them
ftool kill    <process|pid>    Terminate processes by name or PID
ftool help | version
```

| Option            | Description                                                  |
| ----------------- | ------------------------------------------------------------ |
| `--algo <alg>`    | `crc32`, `md5`, `sha1`, `sha256` (default), `sha384`, `sha512`, `all`, or a comma-separated list. |
| `--out <file>`    | `hash`: save the sums to a file that `check` can read.       |
| `--passes <n>`    | `shred`: passes, 0 to 99 (default `3`; `0` = delete only).   |
| `--no-verify`     | `shred`: do not re-read the disk to verify the wipe.         |
| `-r, --recursive` | `hash` and `shred`: include whole folders.                   |
| `-y, --yes`       | Do not ask for confirmation.                                 |
| `-f, --force`     | Allow protected system paths and critical processes.         |
| `-q, --quiet`     | Show only results, warnings and errors.                      |

```powershell
ftool hash *.iso --out SHA256SUMS
ftool check SHA256SUMS
ftool verify image.iso 9f86d081884c7d659a2feaa0c55ad015a3bf4f1b2b0b822cd15d6c15b0f00a08
ftool shred "C:\Users\me\secret.txt" --passes 7 -y
```

Set `FTOOL_LANG` to `en` or `es` to override the language.

**Exit codes:** `0` success · `1` usage · `2` not found · `3` access denied ·
`4` partial · `5` internal error · `6` aborted · `7` mismatch.

> ℹ️ **SSDs and shredding:** SSDs, USB sticks and cloud-synced or
> snapshotted folders may keep old copies that no program can overwrite. For
> sensitive data on those, use full-disk encryption (BitLocker).

> ⚠️ **Disclaimer:** this tool **irreversibly destroys files** and terminates
> processes. Use it only on systems and data you own or are authorized to
> manage. The author is not responsible for data loss.

## 🔏 Code signing
---
`.\build.ps1 -Sign` (or `.\sign.ps1`) signs both programs with your code-signing
certificate and a timestamp. `.\sign.ps1 -SelfSigned` creates your own if you have
none: it reveals tampering, but Windows still shows *Unknown publisher*. Removing
that requires a certificate from a trusted authority.

## 🤝 Contributing 🤝
---
Contributions are welcome! To collaborate:

1. Fork the repository and create a branch (`git checkout -b feature/...`).
2. Build and run `tests/run-tests.ps1` (or `make test`); keep the build
   warning-free and follow the modular layout under `src/`.
3. Open a Pull Request describing the change, or report bugs and ideas in the
   **Issues** tab.

## 📜 License
---
📄 This project is licensed under the MIT License. See the `LICENSE` file for details..  

---

**Developed with ❤️ by [Francisco](https://github.com/FranciscoFdez05)**
