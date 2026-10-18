[🇪🇸 Español](README-ESP.md) | [🇬🇧 English](../README.md)

# ForceTool / SystemShredder
---
Utilidad nativa de Windows escrita en C para gestionar procesos y archivos
bloqueados mediante la API de Windows. Finaliza procesos rebeldes, revela qué
mantiene abierto un archivo, destruye archivos de forma segura (sobrescritura
en varias pasadas) y calcula hashes — todo con **ventanas nativas** desde el
menú contextual o por línea de comandos.

![alt text](../img/image.png)

## ✨ Características ✨ 
---
* **Forzar Cierre (Kill)** — finaliza procesos por **nombre** (`notepad.exe`) o
  por **PID** (`4812`) con privilegios de depuración (`SeDebugPrivilege`).
* **Detección de bloqueos (Locks)** — con la **Restart Manager API** muestra
  qué procesos tienen abierto un archivo (y su tipo).
* **Destrucción Segura (Shred)** — sobrescritura en varias pasadas (xorshift +
  pasada final de ceros), **verificación** por relectura, **ofuscación del
  nombre y truncado** antes de borrar, toma de posesión (`takeown`/`icacls`) y
  **respaldo de borrado al reiniciar** si un driver bloquea el archivo.
* **Hash** — SHA-256 (def.), SHA-1, SHA-384, SHA-512 o MD5 vía **BCrypt (CNG)**.
* **Interfaz gráfica nativa** — el menú contextual abre **ventanas reales**
  (TaskDialog): confirmación, **barra de progreso con MB/s en vivo** durante el
  shred, resultados y botón *Copiar* para el hash. `shred`/`kill` se elevan por
  **UAC**. No parpadea ninguna consola.
* **Unicode completo** — rutas en `wchar_t` (UTF-16) y consola en UTF-8.
* **Seguridad** — protege rutas críticas del sistema (salvo `--force`), pide
  confirmación (salvo `-y`) y usa códigos de salida claros.

## 🖥️ Requisitos
---
* **Sistema Operativo:** Windows 10 / 11.
* **Compilador:** GCC + `windres` (MSYS2 / MinGW-w64).
* **Permisos:** `kill` y `shred` requieren Administrador (se eleva solo por
  UAC); `hash` y `locks` no lo necesitan.

## 📦Guía de instalación⚙️
---
**Opción A — automática (recomendada):** clic derecho en `install.ps1` →
*Ejecutar con PowerShell*. Compila (si hace falta), copia `ForceTool.exe` a
`C:\Windows\` y registra el menú contextual.

**Opción B — manual:**

1. Compila el ejecutable:
   ```bash
   make                 # genera ForceTool.exe (subsistema GUI, optimizado)
   # o, sin make:
   windres src/resource.rc -O coff -o src/resource.o -I src
   gcc -O2 -s -std=c11 -D_WIN32_WINNT=0x0600 -mwindows src/*.c src/resource.o \
       -o ForceTool.exe \
       -ladvapi32 -luser32 -lkernel32 -lshell32 -lbcrypt -lrstrtmgr -lcomctl32 -lole32
   ```
2. Copia `ForceTool.exe` a `C:\Windows\` (como administrador).
3. Doble clic en `ActivarMenu.reg` → **Sí**.

**Desinstalar:** ejecuta `uninstall.ps1` (o doble clic en `DesactivarMenu.reg`).

## 📋Guía de uso 🕹️
---
### Menú contextual (recomendado)
Clic derecho sobre un archivo → **SystemShredder** → *Force Kill / Shred File /
Show Hash / Who Locks This?*. Cada opción abre una **ventana nativa**; las
destructivas piden confirmación y solicitan admin vía UAC.

### Línea de comandos
```
ForceTool.exe kill  <proceso|ruta|pid>    Finaliza procesos por nombre o PID
ForceTool.exe shred <ruta>                Sobrescribe, ofusca y elimina un archivo
ForceTool.exe hash  <ruta>                Calcula el hash de un archivo
ForceTool.exe locks <ruta>                Muestra qué procesos bloquean el archivo
ForceTool.exe help | version
```

| Opción          | Descripción                                               |
| --------------- | --------------------------------------------------------- |
| `--passes <n>`  | Pasadas de sobrescritura (def. `3`; `0` = solo borrar).   |
| `--no-verify`   | No releer el archivo para verificar el borrado.           |
| `--algo <alg>`  | `sha256` (def.), `sha1`, `sha384`, `sha512`, `md5`.       |
| `-y, --yes`     | No pedir confirmación.                                    |
| `-f, --force`   | Permitir rutas protegidas del sistema.                    |
| `-q, --quiet`   | Silenciar mensajes informativos.                          |

```powershell
ForceTool.exe hash  "C:\ruta\imagen.iso" --algo sha1
ForceTool.exe shred "C:\Users\yo\secreto.txt" --passes 7 -y
```

**Códigos de salida:** `0` éxito · `1` uso · `2` no encontrado · `3` acceso
denegado · `4` parcial · `5` error interno · `6` cancelado.

> ⚠️ **Aviso:** esta herramienta **destruye archivos de forma irreversible** y
> finaliza procesos. Úsala solo en sistemas y datos que te pertenezcan o estés
> autorizado a gestionar. El autor no se responsabiliza de la pérdida de datos.

## 🤝 Contribuciones 🤝
---
¡Las contribuciones son bienvenidas! Para colaborar:

1. Haz un *fork* del repositorio y crea una rama (`git checkout -b mejora/...`).
2. Compila y prueba tus cambios (`make`; mantén el código sin warnings con
   `-Wall -Wextra` y respeta la estructura modular de `src/`).
3. Abre un *Pull Request* describiendo el cambio, o reporta errores e ideas en
   la pestaña **Issues**.

## 📜 Licencia
---
📄 Este proyecto está licenciado bajo la Licencia MIT. Consulta el archivo `LICENSE` para más detalles..  

---

**Developed with ❤️ by [Francisco](https://github.com/FranciscoFdez05)**
