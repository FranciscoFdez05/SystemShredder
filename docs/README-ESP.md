[🇪🇸 Español](README-ESP.md) | [🇬🇧 English](../README.md)

# ForceTool / SystemShredder
---
![Versión 1.0.0](https://img.shields.io/badge/versi%C3%B3n-1.0.0-3DDC97)

Utilidad nativa de Windows escrita en C para gestionar procesos y archivos
bloqueados mediante la API de Windows. Finaliza procesos rebeldes, revela qué
mantiene abierto un archivo, destruye archivos de forma segura (sobrescritura
en varias pasadas) y calcula hashes — todo con **ventanas nativas** desde el
menú contextual o por línea de comandos.

![alt text](../img/image.png)

## ✨ Características ✨ 
---
* **Hash** — CRC32, MD5, SHA-1, SHA-256 (def.), SHA-384 y SHA-512 en una sola
  lectura, calculados en paralelo con la API nativa **BCrypt (CNG)**.
* **Verificación** — comprueba un archivo con el hash publicado (detecta el
  algoritmo), listas `SHA256SUMS` / `.md5` / `.sfv`, y compara dos archivos
  byte a byte.
* **Destrucción Segura (Shred)** — pasadas aleatorias y una final de ceros,
  **verificación leída del disco**, flujos alternativos, **ofuscación del nombre
  y truncado**, y **borrado al reiniciar** como respaldo. Nunca sigue enlaces.
* **Bloqueos (Locks)** — con la **Restart Manager API** muestra, y permite
  cerrar, los programas que tienen abierto un archivo.
* **Forzar Cierre (Kill)** — finaliza procesos por **nombre** o **PID** con
  `SeDebugPrivilege`; rechaza los que son críticos para Windows.
* **Información** — firma Authenticode, origen de Internet (*Mark of the Web*),
  fechas y flujos ocultos.
* **Interfaz gráfica nativa** — ventanas reales con progreso en vivo, sin
  parpadeos de consola; se eleva por **UAC** solo cuando hace falta.
* **Seguridad** — protege rutas críticas del sistema (salvo `--force`), pide
  confirmación antes de destruir (salvo `-y`) y usa códigos de salida claros.

## 🖥️ Requisitos
---
* **Sistema Operativo:** Windows 10 / 11.
* **Compilador** (solo para compilarlo): MinGW-w64 (GCC + `windres`) o Visual Studio con C++.
* **Permisos:** `kill`, `unlock` y `shred` pueden requerir Administrador (el
  menú contextual se eleva por UAC); el resto no.

## 📦Guía de instalación⚙️
---
| Windows | Instalador | Portable | Línea de comandos |
| --- | --- | --- | --- |
| 64 bits (AMD/Intel) | [Instalador](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SystemShredder-1.0.0-win-x64-setup.exe) | [Portable](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SystemShredder-1.0.0-win-x64-portable.exe) | [CLI](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/systemshredder-cli-1.0.0-win-x64.exe) |
| ARM | [Instalador](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SystemShredder-1.0.0-win-arm64-setup.exe) | [Portable](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SystemShredder-1.0.0-win-arm64-portable.exe) | [CLI](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/systemshredder-cli-1.0.0-win-arm64.exe) |
| 32 bits | [Instalador](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SystemShredder-1.0.0-win-x86-setup.exe) | [Portable](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SystemShredder-1.0.0-win-x86-portable.exe) | [CLI](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/systemshredder-cli-1.0.0-win-x86.exe) |

**Instalador** (recomendado): ábrelo → **Instalar**. Pide administrador una vez,
se instala en *Archivos de programa*, añade SystemShredder arriba del menú del
clic derecho y al menú Inicio, y deja `ftool` disponible en las consolas nuevas.
Actualiza cualquier versión anterior.

**Portable:** un único `.exe` que no se instala. Ábrelo y elige archivos, o
arrástralos sobre él. **Línea de comandos:** `ftool` en un solo archivo.

Los programas no llevan firma digital, así que Windows SmartScreen puede mostrar
una advertencia. Comprueba la descarga con [`SHA256SUMS`](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SHA256SUMS).
Consulta el [historial de cambios](../CHANGELOG.md) y la
[documentación](../DOCUMENTACION.md).

**Desde el código fuente:** clic derecho en `install.ps1` → *Ejecutar con
PowerShell*; compila y abre el instalador. Solo compilar: `.\build.ps1` (MinGW-w64
o Visual Studio) o `make`.

**Desinstalar:** Configuración → Aplicaciones → SystemShredder, o `ForceTool.exe`
→ *Desinstalar*.

**¿No sale en el primer menú?**
* *Explorador de Windows 11* con el menú nuevo: está en *Mostrar más opciones*
  (Mayús + clic derecho lo abre directamente). Con el menú clásico ya sale en el
  primero.
* *Files*: Ajustes → General → opciones del menú contextual, desactiva mover las
  extensiones del shell a un submenú (el texto varía según la versión).
* *rustyfiles*: Ajustes → Menú contextual → desactiva la opción que mueve las
  extensiones del shell a un submenú.

## 📋Guía de uso 🕹️
---
### Menú contextual (recomendado)
Clic derecho → **SystemShredder**. El menú sigue el idioma de Windows (español,
o inglés en cualquier otro). Si seleccionas varios elementos, se abre una sola
ventana para todos.

| En archivos | Qué hace |
| --- | --- |
| Calcular hashes | Todos los hashes a la vez, con *Copiar*, *Guardar .sha256* y *VirusTotal*. |
| Verificar hash... | Compara con el portapapeles o el `.sha256` contiguo, o comprueba una lista entera. |
| Información | Firma, origen, fechas y flujos ocultos; permite quitar la marca de Internet. |
| ¿Qué lo está usando? | Muestra los programas que usan el archivo y permite cerrarlos. |
| Forzar cierre | Cierra el programa. Sobre un documento, ofrece cerrar quien lo tenga abierto. |
| Borrar al reiniciar | Para archivos que no se dejan eliminar. No sobrescribe. |
| Destruir archivo | Sobrescribe, verifica y elimina. |

| En carpetas (*) | Qué hace |
| --- | --- |
| Calcular hashes | Lista el SHA-256 de todos sus archivos y permite guardar un `SHA256SUMS`. |
| Verificar SHA256SUMS | Comprueba la carpeta con su archivo de sumas, en verde o rojo. |
| Buscar duplicados | Agrupa los archivos idénticos. Solo informa; nunca borra. |
| ¿Qué lo está usando? | Programas que usan algún archivo de dentro. |
| Destruir carpeta | Destruye la carpeta y todo su contenido. |

(*) También en el fondo de una carpeta abierta, salvo *Destruir carpeta*.

**Otros gestores de archivos.** Los que muestran el menú contextual de Windows
tienen las mismas entradas. En los demás, usa **Enviar a → SystemShredder**,
arrastra archivos sobre `ForceTool.exe` o crea un comando propio
`ForceTool.exe "<ruta>"`: preguntará qué hacer con ellos.

El doble clic en `.sha256`, `.sha512`, `.sha1`, `.md5` o `.sfv` comprueba la
lista, salvo que ya los abra otro programa. *VirusTotal* abre en el navegador la
página de ese SHA-256: solo se envía el hash, nunca el archivo.

Las acciones destructivas piden confirmación y solicitan admin vía UAC.

### Línea de comandos
Usa `ftool.exe` en terminales y scripts. `ForceTool.exe` acepta los mismos
comandos, pero al ser un programa de ventanas la consola no espera a que acabe.

```
ftool hash    <archivo...>        Calcula hashes (admite comodines)
ftool verify  <archivo> [hash]    Comprueba un archivo con un hash o su .sha256/.md5
ftool check   <sumas>             Comprueba una lista (SHA256SUMS, .md5, .sfv...)
ftool compare <a> <b>             Compara dos archivos byte a byte
ftool dupes   <carpeta...>        Busca archivos duplicados (solo informa)
ftool info    <archivo>           Fechas, origen, firma digital y flujos ocultos
ftool unblock <archivo>           Quita la marca "descargado de Internet"
ftool shred   <ruta...>           Sobrescribe, verifica y elimina archivos
ftool reboot-delete <archivo...>  Borra en el próximo reinicio, sin sobrescribir
ftool locks   <ruta...>           Muestra qué procesos bloquean archivos o carpetas
ftool unlock  <ruta...>           Cierra los procesos que los bloquean
ftool kill    <proceso|pid>       Finaliza procesos por nombre o PID
ftool help | version
```

| Opción            | Descripción                                                  |
| ----------------- | ------------------------------------------------------------ |
| `--algo <alg>`    | `crc32`, `md5`, `sha1`, `sha256` (def.), `sha384`, `sha512`, `all`, o varios separados por comas. |
| `--out <archivo>` | `hash`: guarda las sumas en un archivo que `check` entiende. |
| `--passes <n>`    | `shred`: pasadas, de 0 a 99 (def. `3`; `0` = solo borrar).   |
| `--no-verify`     | `shred`: no releer el disco para verificar el borrado.       |
| `-r, --recursive` | `hash` y `shred`: incluir carpetas completas.                |
| `-y, --yes`       | No pedir confirmación.                                       |
| `-f, --force`     | Permitir rutas protegidas y procesos críticos del sistema.   |
| `-q, --quiet`     | Mostrar solo resultados, avisos y errores.                   |

```powershell
ftool hash *.iso --out SHA256SUMS
ftool check SHA256SUMS
ftool verify imagen.iso 9f86d081884c7d659a2feaa0c55ad015a3bf4f1b2b0b822cd15d6c15b0f00a08
ftool shred "C:\Users\yo\secreto.txt" --passes 7 -y
```

Con la variable `FTOOL_LANG` (`es` o `en`) se fuerza el idioma.

**Códigos de salida:** `0` éxito · `1` uso · `2` no encontrado · `3` acceso
denegado · `4` parcial · `5` error interno · `6` cancelado · `7` no coincide.

> ℹ️ **Shred y SSD:** los SSD, las memorias USB y las carpetas sincronizadas o
> con instantáneas pueden conservar copias antiguas que ningún programa puede
> sobrescribir. Para datos sensibles ahí, usa cifrado de disco (BitLocker).

> ⚠️ **Aviso:** esta herramienta **destruye archivos de forma irreversible** y
> finaliza procesos. Úsala solo en sistemas y datos que te pertenezcan o estés
> autorizado a gestionar. El autor no se responsabiliza de la pérdida de datos.

## 🔏 Firma digital
---
`.\build.ps1 -Sign` (o `.\sign.ps1`) firma los dos programas con tu certificado de
firma y un sello de tiempo. `.\sign.ps1 -SelfSigned` crea uno propio si no tienes:
delata modificaciones, pero Windows sigue mostrando *editor desconocido*. Para
quitarlo hace falta un certificado de una entidad de confianza.

## 🤝 Contribuciones 🤝
---
¡Las contribuciones son bienvenidas! Para colaborar:

1. Haz un *fork* del repositorio y crea una rama (`git checkout -b mejora/...`).
2. Compila y ejecuta `tests/run-tests.ps1` (o `make test`); mantén el código
   sin warnings y respeta la estructura modular de `src/`.
3. Abre un *Pull Request* describiendo el cambio, o reporta errores e ideas en
   la pestaña **Issues**.

## 📜 Licencia
---
📄 Este proyecto está licenciado bajo la Licencia MIT. Consulta el archivo `LICENSE` para más detalles..  

---

**Developed with ❤️ by [Francisco](https://github.com/FranciscoFdez05)**
