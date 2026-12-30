# SystemShredder documentation

[Español](DOCUMENTACION.md) · [Changelog (in Spanish)](CHANGELOG.md)

Covers version 1.0.0.

- [Architecture](#architecture)
- [Command line](#command-line)
- [Hashing and verification](#hashing-and-verification)
- [Shredding files](#shredding-files)
- [Locks and processes](#locks-and-processes)
- [Duplicates](#duplicates)
- [File information](#file-information)
- [Windows and context menu](#windows-and-context-menu)
- [Installation](#installation)
- [Configuration](#configuration)
- [Building](#building)
- [Code signing](#code-signing)
- [Tests](#tests)
- [Releasing a version](#releasing-a-version)

## Architecture

SystemShredder is written in C11 and only uses libraries that ship with Windows. The same code produces two programs, which differ in their subsystem:

| Program | Subsystem | Use |
|---|---|---|
| `ForceTool.exe` | Windows | Context menu, installer and windows, without opening a console |
| `ftool.exe` | Console | Terminals and scripts: the console waits for it to finish and gets its exit code |

`src/main.c` picks the path from the arguments:

1. If the first one starts with `gui-`, it opens the window for that action.
2. If there is no console and the first one is an existing path, it asks what to do with the files.
3. Otherwise it parses the command line. With no arguments, it shows the help in a console, or the start window on a double-click.

The console and the windows share the same core: each operation reports progress through a function it receives, and each interface displays it in its own way.

### Folders

| Path | Contents |
|---|---|
| `src/` | Source code, resources and manifest |
| `tests/` | End-to-end tests and translation check |
| `assets/` | Logo and screenshots |
| `.github/` | CI and installation text for the releases |
| `build.ps1`, `Makefile` | Build |
| `package.ps1` | Files for a release |
| `sign.ps1` | Code signing |
| `install.ps1`, `uninstall.ps1` | Open the installer and the uninstaller |
| `ActivarMenu.reg`, `DesactivarMenu.reg` | Register or remove the context menu only |

### Modules in `src/`

| Module | Purpose |
|---|---|
| `main` | Entry point and command table |
| `cli` | Argument parsing and help |
| `gui` | Dialogs, UAC elevation and action dispatch |
| `gui_hash` | Hash window for a single file |
| `gui_list` | List window: hashes, checksums and duplicates |
| `hash` | Hash computation |
| `verify` | Checksum files and comparison |
| `shred` | Overwriting, deletion and deletion on restart |
| `locks` | Finds and closes the processes locking files |
| `process` | Terminates processes by name or PID |
| `dupes` | Duplicate search |
| `info` | Signature, origin, dates and hidden streams |
| `safety` | Protected paths and confirmations |
| `setup` | Installation and removal |
| `collect` | Gathers a multiple selection into one process |
| `filelist` | File list with folder traversal |
| `lang`, `strings.inc` | Spanish to English translation |
| `privileges`, `log`, `ui`, `util` | Privileges, messages, console output and utilities |

## Command line

~~~text
ftool <command> [arguments] [options]
~~~

| Command | Arguments | Purpose |
|---|---|---|
| `hash` | `<file...>` | Computes hashes; wildcards allowed |
| `verify` | `<file> [hash]` | Checks a file against a hash or the checksum file next to it |
| `check` | `<sums>` | Checks a checksum list |
| `compare` | `<a> <b>` | Compares two files byte by byte |
| `dupes` | `<folder...>` | Finds duplicates; never deletes |
| `info` | `<file>` | Dates, origin, signature and hidden streams |
| `unblock` | `<file>` | Removes the Internet mark |
| `shred` | `<path...>` | Overwrites, verifies and deletes |
| `reboot-delete` | `<file...>` | Schedules deletion for the next restart, without overwriting |
| `locks` | `<path...>` | Shows the processes using the files |
| `unlock` | `<path...>` | Closes those processes |
| `kill` | `<process\|pid>` | Terminates processes by name or PID |
| `help`, `version` | | Help and version |

| Option | Applies to | Default | Effect |
|---|---|---|---|
| `--algo <alg>` | `hash`, `verify` | `sha256` for `hash` | `crc32`, `md5`, `sha1`, `sha256`, `sha384`, `sha512`, `all`, or several separated by commas |
| `--out <file>` | `hash` | | Saves the checksums to a file |
| `--passes <n>` | `shred` | `3` | Passes, 0 to 99; `0` deletes without overwriting |
| `--no-verify` | `shred` | Verifies | Does not re-read the disk after overwriting |
| `-r`, `--recursive` | `hash`, `shred` | No | Includes whole folders |
| `-y`, `--yes` | All | No | Does not ask for confirmation |
| `-f`, `--force` | `shred`, `reboot-delete`, `unlock`, `kill` | No | Allows protected paths and critical processes |
| `-q`, `--quiet` | All | No | Shows only results, warnings and errors |
| `--pause` | All | No | Waits for ENTER when finished |
| `--` | All | | What follows are paths, even if they start with `-` |

Results go to standard output; warnings, errors and progress go to standard error. Color and the progress bar only appear in an interactive terminal.

`shred`, `reboot-delete`, `unlock` and `kill` print a notice when not running as administrator, but try anyway.

### Exit codes

| Code | Meaning |
|---|---|
| `0` | Success |
| `1` | Wrong usage |
| `2` | Not found |
| `3` | Access denied or protected path |
| `4` | Partial result |
| `5` | Internal error |
| `6` | Cancelled |
| `7` | The hash or the contents do not match |

## Hashing and verification

The file is read once, in 4 MiB blocks. Each algorithm processes the block in parallel while the next one is read. MD5 and the SHA family use the Windows CNG API (`bcrypt.dll`); CRC32 uses `ntdll.dll`.

### Checksum files

`--out` and the save buttons write one line per hash, in UTF-8 and with paths relative to the checksum file's folder:

~~~text
<hash> *<relative path>
~~~

`--out` first writes a `.tmp` file and renames it at the end, so it never leaves a half-written file. If the destination already exists, it asks for confirmation.

`check` reads UTF-8 text (with or without BOM) or UTF-16LE, up to 64 MiB. It ignores empty lines and those starting with `#` or `;`, and understands these formats:

| Format | Example |
|---|---|
| GNU | `<hash> *file` |
| BSD | `SHA256 (file) = <hash>` |
| SFV | `file <crc32>` |
| Bare hash | `<hash>`; the name comes from the file, as in `image.iso.sha256` |

The algorithm is detected from the length of the hash. `check` returns `7` if any file does not match, `4` if any could not be checked or there are unrecognized lines, and `1` if there are no valid checksums.

`verify` accepts the hash in upper or lower case and with a prefix, such as `sha256:...`. Without a hash, it looks next to the file for its `.sha512`, `.sha384`, `.sha256`, `.sha1` or `.md5`, in that order.

## Shredding files

`shred` follows these steps for each file:

1. Checks that the path exists and is not protected, and asks for confirmation.
2. Shows the processes locking it and, after another confirmation, closes them. The windows ask for everything in a single dialog.
3. Clears attributes such as *read-only*. If Windows denies access, it takes ownership and grants administrators full control.
4. Overwrites the contents and the alternate data streams. Every pass uses random data from the Windows cryptographic generator, except the last one, which writes zeros.
5. Re-reads the disk, bypassing the Windows cache, to check that only zeros remain.
6. Truncates the file to zero bytes, renames it to a random name and deletes it.
7. If it cannot be deleted, schedules it for the next restart.

If the overwrite does not finish or the verification fails, the file is still deleted, but the result is partial (code `4`) and a warning says it may be recoverable.

### Special cases

| Case | Behavior |
|---|---|
| Folder | Requires `--recursive`. If it cannot be read in full, nothing is deleted |
| Link to a file | Deletes the link, not its target |
| Link or junction to a folder | Refused. Inside a folder, only the junction is removed |
| File with hard links | Warns that the contents of all its names will be destroyed |
| More than 64 alternate streams | Deleted without overwriting those beyond that number, with a partial result |

### Protected paths

`shred` and `reboot-delete` refuse them unless `--force` is given. The check uses the real path, after resolving links and short names.

- The root of any drive.
- With everything inside: `Windows`, `Program Files` (both), `ProgramData`, `Boot`, `Recovery` and `System Volume Information`.
- Only the folder itself, not what is inside: `Users` and the current user's folder.

### Limitations

SSDs, USB sticks and synced or snapshotted folders may keep old copies that no program can overwrite. For sensitive data on those, use disk encryption such as BitLocker.

`reboot-delete` does not overwrite the contents and only accepts files.

## Locks and processes

`locks` and `unlock` query Restart Manager, the Windows API that reports which processes are using a file. For a folder they query every file inside it, in groups of 500.

`unlock` closes the processes without saving their changes, after asking for confirmation. Before closing each one it checks its start time, so it does not affect another process that has reused the PID.

`kill` accepts a PID, a name or a path, and terminates every process with that name. If the name has no extension, it adds `.exe`. It does not ask for confirmation in the console.

Processes critical to Windows are skipped unless `--force` is given. These actions enable `SeDebugPrivilege` when running as administrator.

## Duplicates

`dupes` narrows down candidates in three stages:

1. Groups files by size.
2. Compares a digest of the first 64 KiB.
3. Computes the full SHA-256 of those that still match.

It ignores empty files, links and hard links to the same contents. It also skips files that are only in the cloud, to avoid downloading them.

## File information

`info` shows the path, size, dates, attributes, signature, origin and hidden streams.

- **Signature:** checks the embedded Authenticode signature without going online, so it does not check whether the certificate has been revoked. It does not look for catalog signatures.
- **Origin:** reads the mark Windows adds to Internet downloads (`Zone.Identifier`) and the download address, if recorded. `unblock` deletes that mark.

## Windows and context menu

The menu runs `ForceTool.exe` with an internal action and the selected path:

| Action | Files | Folders | Folder background | Several items |
|---|---|---|---|---|
| Calculate Hashes | Yes | Yes | Yes | Yes |
| Verify Hash... | Yes | | | |
| File Info | Yes | | | |
| Verify SHA256SUMS | | Yes | Yes | |
| Find Duplicates | | Yes | Yes | Yes |
| What's Using This? | Yes | Yes | Yes | Yes |
| Force Close | Yes | | | |
| Delete on Restart | Yes | | | Yes |
| Shred File / Folder | Yes | Yes | | Yes |

- **Multiple selection:** Windows starts one process per item. The first one receives the paths from the others and opens a single window 300 ms after the last one.
- **Verify Hash:** uses the hash in the clipboard, if there is one, or the checksum file next to it. On a checksum file, it checks the whole list.
- **Verify SHA256SUMS:** uses the first one it finds in the folder: `SHA256SUMS`, `SHA256SUMS.txt`, `SHA512SUMS`, `SHA1SUMS`, `MD5SUMS`, `*.sha256`, `*.sha512`, `*.sha1`, `*.md5` or `*.sfv`.
- **Force Close:** on an `.exe`, terminates every process with its name. On any other file, shows the programs that have it open and offers to close them.
- **VirusTotal:** opens the page for the SHA-256 in the browser. The file is not sent.
- **Double-click in the list:** shows the file in its folder.
- **Administrator:** *Force Close* on an `.exe`, closing programs, *Delete on Restart*, *Shred* and the installation ask for permission through UAC.

## Installation

*Install* in the setup program makes these changes:

| Item | Location |
|---|---|
| Programs | `%ProgramFiles%\SystemShredder\ForceTool.exe`, `ftool.exe` and, with the setup program, `LICENSE.txt` |
| Start menu and desktop | `SystemShredder.lnk`, for all users; the desktop one is optional |
| Context menu | `HKLM\Software\Classes`, under `*`, `Directory` and `Directory\Background`, key `shell\ForceToolMenu` |
| Checksum files | `SystemShredder.Checksum` type for `.sha256`, `.sha384`, `.sha512`, `.sha1`, `.md5` and `.sfv`, without replacing another program |
| `ftool` command | System `PATH` |
| Send to | `SystemShredder.lnk` in the user's *Send to* folder |
| Uninstaller | Windows apps list |

If `C:\Windows\ForceTool.exe` from version 2.0 exists, it is deleted. *Update or repair* runs the process again on the same folder.

The setup program is the same program with `ForceTool.exe` and `ftool.exe` inside. `ForceTool.exe` can also install if `ftool.exe` is next to it; on its own, as the portable version, it only offers to choose files.

Without windows, for deployments:

~~~text
SystemShredder-1.0.0-win-x64-setup.exe gui-install -y [desktop|nodesktop]
"%ProgramFiles%\SystemShredder\ForceTool.exe" gui-uninstall -y
~~~

The x86 installer does not work on 64-bit Windows, so that it does not end up next to the other version.

*Uninstall* reverts all these changes. If a program is in use, it is moved to the temporary folder and Windows deletes it on restart. The installation folder is only removed if it ends up empty.

`ActivarMenu.reg` and `DesactivarMenu.reg` register or remove the menu only. `ActivarMenu.reg` assumes the programs are in `C:\Program Files\SystemShredder`.

## Configuration

SystemShredder has no configuration files. The settings are each command's options and these environment variables:

| Variable | Values | Effect |
|---|---|---|
| `FTOOL_LANG` | `es`, `en` | Language of the console and the windows. By default, Spanish if Windows is in Spanish and English otherwise |
| `NO_COLOR` | Any | Turns off color and the progress bar in the console |

The context menu names, and the buttons in the *What do you want to do?* window, always follow the Windows language.

## Building

`build.ps1` uses MinGW-w64 if `gcc` and `windres` are in the `PATH`; otherwise it looks for Visual Studio with the C++ tools and builds for x64, or for the architecture given with `-Arch` (`x64`, `x86` or `arm64`). `-Setup` creates the setup program from the programs already built. It only replaces the previous executables if everything compiles.

~~~powershell
powershell -ExecutionPolicy Bypass -File build.ps1
~~~

| Parameter | Default | Effect |
|---|---|---|
| `-Arch <architecture>` | `x64` | `x64`, `x86` or `arm64`; the last two require Visual Studio |
| `-OutDir <folder>` | Repository root | Where it leaves the programs |
| `-Setup` | No | Creates `setup.exe` from the programs already in `-OutDir` |
| `-Sign` | No | Signs the output with `sign.ps1` |
| `-VisualStudio` | No | Uses Visual Studio even if MinGW-w64 is installed |

With MinGW-w64 you can also use `make`:

| Command | Effect |
|---|---|
| `make` | Builds both programs |
| `make debug` | Builds with symbols and no optimization |
| `make test` | Builds and runs the tests |
| `make clean` | Deletes the programs and the compiled resource |

`package.ps1` creates the installer, the portable version and the command line tool for all three architectures in `dist/`, with `SHA256SUMS`. It requires Visual Studio and deletes the contents of `dist/` first. `-Arch` limits it to the given architectures and `-Sign` signs the programs.

The `.c` files in `src/` are picked up automatically. A new library must be added to both `build.ps1` and `Makefile`.

### Texts and translations

Texts are written in Spanish in the code, and their translation goes in `src/strings.inc`:

~~~c
S("Texto en español: %s", "English text: %s")
~~~

Format specifiers such as `%s` must match in number and order. The context menu names are in `src/resource.rc`, in both languages.

## Code signing

~~~powershell
.\sign.ps1
~~~

Signs both programs with SHA-256 and a timestamp. `.\build.ps1 -Sign` builds and signs.

| Parameter | Default | Effect |
|---|---|---|
| `-Thumbprint <thumbprint>` | | Uses a specific certificate |
| `-SelfSigned` | No | Creates a self-signed certificate, valid for 5 years, if there is none |
| `-TimestampServer <url>` | `http://timestamp.digicert.com` | Timestamp server |

Without `-Thumbprint` it chooses among the user's valid signing certificates and prefers those issued by an authority. A self-signed certificate reveals tampering, but Windows still shows *Unknown publisher*.

## Tests

~~~powershell
powershell -ExecutionPolicy Bypass -File tests/run-tests.ps1
python tests/check-strings.py
~~~

| Test | What it checks |
|---|---|
| `run-tests.ps1` | 78 checks on `ftool.exe`. It works in a temporary folder, only closes processes it starts itself and does not need administrator rights |
| `gui-test.ps1` | That the portable version lets you choose a file and computes its hash. Requires a desktop |
| `install-test.ps1` | Upgrade from 2.0, reinstallation and uninstallation. It changes the system: it only runs on GitHub Actions |
| `check-strings.py` | That every visible text has a translation, that none is left over and that the format specifiers match |

`run-tests.ps1` needs `ftool.exe` to be built already; use `-Exe <path>` to test another one. `check-strings.py` needs Python 3.

`tests/release-notes.ps1` is not a test: CI uses it to write the release description.

## Releasing a version

1. Change the version in `src/version.h` (text and numbers) and `src/app.manifest`.
2. Add the changes to `CHANGELOG.md`, with the version and the date.
3. Push the changes to `main` and wait for CI, which builds and tests on x64, x86 and ARM64.
4. Create and push the tag `vX.Y.Z`. CI creates a draft release with the files and the description from `CHANGELOG.md` and `.github/instalacion.md`.
5. Review the draft and publish it.
