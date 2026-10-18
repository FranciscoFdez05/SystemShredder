[🇪🇸 Español](docs/README-ESP.md) | [🇬🇧 English](README.md)

# ForceTool / SystemShredder
---
Native Windows utility written in C to manage locked processes and files
through the Windows API. It terminates stubborn processes, reveals what holds a
file open, securely destroys files (multi-pass overwrite) and computes file
hashes — all through **native windows** from the context menu, or from the
command line.

![alt text](img/image.png)

## ✨ Features ✨ 
---
* **Force Kill** — terminates processes by **name** (`notepad.exe`) or by
  **PID** (`4812`) using debug privileges (`SeDebugPrivilege`).
* **Lock detection (Locks)** — uses the **Restart Manager API** to show which
  processes have a file open (and their type).
* **Secure Shred** — multi-pass overwrite (xorshift + final zero pass),
  **verification** by re-reading, **name obfuscation and truncation** before
  deletion, ownership takeover (`takeown`/`icacls`) and a **reboot-delete
  fallback** when a driver holds the file.
* **Hashing** — SHA-256 (default), SHA-1, SHA-384, SHA-512 or MD5 via the
  native **BCrypt (CNG)** API.
* **Native GUI** — the context menu opens **real windows** (TaskDialogs):
  confirmation, a **live progress bar with MB/s** while shredding, results, and
  a *Copy* button for hashes. `shred`/`kill` self-elevate via **UAC**. No
  console window ever flashes.
* **Full Unicode** — `wchar_t` paths (UTF-16) with a UTF-8 console.
* **Safety** — protects critical system paths (unless `--force`), asks for
  confirmation (unless `-y`), and uses clear exit codes.

## 🖥️ Requirements
---
* **Operating System:** Windows 10 / 11.
* **Compiler:** GCC + `windres` (MSYS2 / MinGW-w64).
* **Permissions:** `kill` and `shred` require Administrator (auto-elevated via
  UAC); `hash` and `locks` do not.

## 📦 Installation Guide ⚙️
---
**Option A — automatic (recommended):** right-click `install.ps1` → *Run with
PowerShell*. It builds (if needed), copies `ForceTool.exe` to `C:\Windows\` and
registers the context menu.

**Option B — manual:**

1. Build the executable:
   ```bash
   make                 # produces ForceTool.exe (GUI subsystem, optimized)
   # or, without make:
   windres src/resource.rc -O coff -o src/resource.o -I src
   gcc -O2 -s -std=c11 -D_WIN32_WINNT=0x0600 -mwindows src/*.c src/resource.o \
       -o ForceTool.exe \
       -ladvapi32 -luser32 -lkernel32 -lshell32 -lbcrypt -lrstrtmgr -lcomctl32 -lole32
   ```
2. Copy `ForceTool.exe` to `C:\Windows\` (as administrator).
3. Double-click `ActivarMenu.reg` → **Yes**.

**Uninstall:** run `uninstall.ps1` (or double-click `DesactivarMenu.reg`).

## 📋 Usage Guide 🕹️
---
### Context Menu (recommended)
Right-click a file → **SystemShredder** → *Force Kill / Shred File / Show Hash /
Who Locks This?*. Each opens a **native window**; the destructive ones ask for
confirmation and request admin via UAC.

### Command line
```
ForceTool.exe kill  <process|path|pid>    Terminate processes by name or PID
ForceTool.exe shred <path>                Overwrite, obfuscate and delete a file
ForceTool.exe hash  <path>                Compute a file hash
ForceTool.exe locks <path>                Show which processes lock the file
ForceTool.exe help | version
```

| Option          | Description                                               |
| --------------- | --------------------------------------------------------- |
| `--passes <n>`  | Overwrite passes (default `3`; `0` = delete only).        |
| `--no-verify`   | Do not re-read the file to verify the wipe.               |
| `--algo <alg>`  | `sha256` (default), `sha1`, `sha384`, `sha512`, `md5`.    |
| `-y, --yes`     | Do not ask for confirmation.                              |
| `-f, --force`   | Allow operating on protected system paths.                |
| `-q, --quiet`   | Suppress informational messages.                          |

```powershell
ForceTool.exe hash  "C:\path\image.iso" --algo sha1
ForceTool.exe shred "C:\Users\me\secret.txt" --passes 7 -y
```

**Exit codes:** `0` success · `1` usage · `2` not found · `3` access denied ·
`4` partial · `5` internal error · `6` aborted.

> ⚠️ **Disclaimer:** this tool **irreversibly destroys files** and terminates
> processes. Use it only on systems and data you own or are authorized to
> manage. The author is not responsible for data loss.

## 🤝 Contributing 🤝
---
Contributions are welcome! To collaborate:

1. Fork the repository and create a branch (`git checkout -b feature/...`).
2. Build and test your changes (`make`; keep the build warning-free with
   `-Wall -Wextra` and follow the modular layout under `src/`).
3. Open a Pull Request describing the change, or report bugs and ideas in the
   **Issues** tab.

## 📜 License
---
📄 This project is licensed under the MIT License. See the `LICENSE` file for details..  

---

**Developed with ❤️ by [Francisco](https://github.com/FranciscoFdez05)**
