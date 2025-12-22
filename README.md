[🇪🇸 Español](docs/README-ESP.md) | [🇬🇧 English](README.md)

# 🛠️ ForceTool v2.0 (C-Core)

**ForceTool** is a high-performance system utility written in C that allows managing locked processes and files through direct use of the Windows API. It replaces conventional logic with a native implementation capable of interacting with deep layers of the operating system.

![alt text](img/image.png)

## ✨ Features ✨ 

* **Force Kill:** Aggressively terminates processes using debug privileges (`SeDebugPrivilege`).
* **File Shredding:** 
    * Automatic ownership takeover (`takeown`) and granting of full permissions (`icacls`) to overcome "Access Denied" errors.
    * Immediate deletion using `FILE_FLAG_DELETE_ON_CLOSE`.
    * **Kernel Fallback:** If the file is locked by the kernel, it is automatically scheduled to be deleted upon the next system reboot.

## 🖥️ Requirements

* **Operating System:** Windows 10 / 11.
* **Compiler:** GCC (via MSYS2/MinGW) for C script compilation.
* **Permissions:** Must be run with Administrator privileges to perform system changes.

## 📦 Installation Guide ⚙️
- You can use the executable from **Releases** or build the executable yourself.
- **To build the executable yourself:** From the VS Code terminal, run the following command:
    ```powershell
    gcc SystemShredder.c -o ForceTool.exe -ladvapi32 -luser32 -lkernel32
    ```

1.  **Move to system folder:**
    Copy the generated `ForceTool.exe` file to `C:\Windows\`.

2.  **Enable Context Menu:**
    Run the `ActivarMenu.reg` file to integrate the options into the Windows right-click menu.

## 📋 Usage Guide 🕹️

### Context Menu (Recommended):
* Right-click on a file -> **SystemShredder** -> **Force Kill** or **Shred File**.

### Command Line:
* `ForceTool.exe kill "process_name"`
* `ForceTool.exe shred "file_path"`

## 📜 License

📄 This project is licensed under the MIT License. See the `LICENSE` file for details.

---
**Developed with ❤️ by [Francisco](https://github.com/FranciscoFdez05)**
