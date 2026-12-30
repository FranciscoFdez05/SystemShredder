<p align="center">
	<a href="README.md"><img src="https://img.shields.io/badge/Espa%C3%B1ol-238636?style=for-the-badge" alt="Español (idioma actual)" /></a>
	<a href="README.en.md"><img src="https://img.shields.io/badge/English-30363D?style=for-the-badge" alt="Read in English" /></a>
</p>

<p align="center">
	<img src="assets/logo.svg" alt="Logo de SystemShredder" width="140" />
</p>

<h1 align="center">SystemShredder</h1>

<p align="center">
	<a href="https://github.com/FranciscoFdez05/SystemShredder/releases/latest"><img src="https://img.shields.io/badge/versi%C3%B3n-1.0.0-3DDC97" alt="Versión 1.0.0" /></a>
	<a href="https://github.com/FranciscoFdez05/SystemShredder/actions/workflows/ci.yml"><img src="https://img.shields.io/github/actions/workflow/status/FranciscoFdez05/SystemShredder/ci.yml?branch=main&label=CI&logo=github" alt="Estado del CI" /></a>
	<a href="LICENSE"><img src="https://img.shields.io/badge/licencia-MIT-blue" alt="Licencia MIT" /></a>
</p>

<p align="center">
	<img src="https://img.shields.io/badge/Windows-10%20%7C%2011-0078D4" alt="Compatible con Windows 10 y 11" />
	<img src="https://img.shields.io/badge/arquitectura-x64%20%7C%20x86%20%7C%20ARM64-6E7681" alt="Arquitecturas x64, x86 y ARM64" />
	<img src="https://img.shields.io/badge/C-11-A8B9CC" alt="Escrito en C11" />
</p>

SystemShredder es una utilidad de Windows para comprobar, desbloquear y destruir archivos desde el clic derecho o la línea de comandos. Calcula y verifica hashes, muestra qué programa tiene abierto un archivo, cierra procesos que no responden y borra archivos sobrescribiendo su contenido. Es para quien necesita estas tareas a mano, con ventanas o en scripts.

> [!NOTE]
> SystemShredder es un proyecto independiente. No es un producto oficial de Microsoft ni de VirusTotal ni está respaldado por esas empresas.

<p align="center">
	<img src="assets/preview.png" alt="Ventana de verificación de SystemShredder con doce archivos correctos y uno alterado" width="840" />
</p>

## ✨ Características ✨

- **Hashes:** CRC32, MD5, SHA-1, SHA-256, SHA-384 y SHA-512 en una sola lectura, calculados en paralelo.
- **Verificación:** compara un archivo con su hash publicado, comprueba listas `SHA256SUMS`, `.md5` o `.sfv` y compara dos archivos byte a byte.
- **Destrucción segura:** sobrescribe con datos aleatorios y una pasada final de ceros, lo verifica en el disco, oculta el nombre y borra. Incluye los flujos alternativos y nunca sigue enlaces.
- **Bloqueos:** muestra los programas que usan un archivo o una carpeta y permite cerrarlos.
- **Cierre forzado:** termina procesos por nombre o PID y rechaza los críticos para Windows.
- **Información:** firma digital, origen de Internet, fechas y flujos ocultos.
- **Duplicados:** agrupa los archivos idénticos de una carpeta. Solo informa; nunca borra.
- **Protección:** rechaza las rutas críticas del sistema y pide confirmación antes de destruir.
- **Dos idiomas:** español e inglés, según el idioma de Windows.

## 🖥 Requisitos

**Para usarlo**

- Windows 10 u 11.
- Permisos de administrador para instalarlo, cerrar procesos ajenos y borrar al reiniciar. Las ventanas los piden por UAC, también para destruir archivos; `ftool shred` solo los necesita si tu usuario no puede modificar el archivo. El resto de acciones funciona sin ellos.

**Para compilarlo**

- Visual Studio con las herramientas de C++, o MinGW-w64 (`gcc` y `windres`).
- Python 3, solo para comprobar las traducciones.

## 📦 Guía de instalación ⚙

### Instalador

1. Descarga el archivo para tu equipo:

   | Equipo | Instalador | Portable | Línea de comandos |
   |---|---|---|---|
   | Windows de 64 bits (AMD/Intel) | [Instalador](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SystemShredder-1.0.0-win-x64-setup.exe) | [Portable](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SystemShredder-1.0.0-win-x64-portable.exe) | [CLI](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/systemshredder-cli-1.0.0-win-x64.exe) |
   | Windows en ARM | [Instalador](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SystemShredder-1.0.0-win-arm64-setup.exe) | [Portable](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SystemShredder-1.0.0-win-arm64-portable.exe) | [CLI](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/systemshredder-cli-1.0.0-win-arm64.exe) |
   | Windows de 32 bits | [Instalador](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SystemShredder-1.0.0-win-x86-setup.exe) | [Portable](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SystemShredder-1.0.0-win-x86-portable.exe) | [CLI](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/systemshredder-cli-1.0.0-win-x86.exe) |

2. Abre el instalador, elige **Instalar** y acepta el aviso de administrador.

Añade SystemShredder al menú del clic derecho, a *Enviar a* y al menú Inicio, y deja el comando `ftool` disponible en las consolas nuevas. El icono del escritorio es opcional. Si ya tenías otra versión, la actualiza.

Los programas no llevan firma digital, así que Windows SmartScreen puede mostrar una advertencia. Puedes comprobar la descarga con [`SHA256SUMS`](https://github.com/FranciscoFdez05/SystemShredder/releases/download/v1.0.0/SHA256SUMS).

### Portable y línea de comandos

Funcionan sin instalar nada:

- **Portable:** ábrelo para elegir archivos, o arrástralos sobre él.
- **Línea de comandos:** los mismos comandos que `ftool`, para terminales y scripts.

### Desde el código

1. Clona el repositorio:

   ```powershell
   git clone https://github.com/FranciscoFdez05/SystemShredder.git
   cd SystemShredder
   ```

2. Compila `ForceTool.exe` y `ftool.exe`. Con MinGW-w64 también sirve `make`:

   ```powershell
   powershell -ExecutionPolicy Bypass -File build.ps1
   ```

3. Para instalarlos, abre `ForceTool.exe` y elige **Instalar**, o usa `install.ps1`, que además compila los programas si faltan. También puedes hacer clic derecho en él y elegir *Ejecutar con PowerShell*:

   ```powershell
   powershell -ExecutionPolicy Bypass -File install.ps1
   ```

Para firmar los programas, consulta [Firma digital](DOCUMENTACION.md#firma-digital).

### Desinstalar

Ve a Configuración → Aplicaciones → SystemShredder, o abre SystemShredder desde el menú Inicio y elige **Desinstalar**.

## 📋 Guía de uso 🕹

> [!WARNING]
> SystemShredder destruye archivos de forma irreversible y cierra procesos. Úsalo solo en sistemas y datos que te pertenezcan o que estés autorizado a gestionar. El autor no se responsabiliza de la pérdida de datos.

### Menú contextual

Haz clic derecho en un archivo o una carpeta y elige **SystemShredder**. Si seleccionas varios elementos, se abre una sola ventana para todos.

| En archivos | Qué hace |
|---|---|
| Calcular hashes | Todos los hashes a la vez, con *Copiar*, *Guardar .sha256* y *VirusTotal* |
| Verificar hash... | Compara con el portapapeles o el archivo de sumas contiguo, o comprueba una lista entera |
| Información | Firma, origen, fechas y flujos ocultos; permite quitar la marca de Internet |
| ¿Qué lo está usando? | Muestra los programas que usan el archivo y permite cerrarlos |
| Forzar cierre | Cierra el programa. En un documento, ofrece cerrar quien lo tenga abierto |
| Borrar al reiniciar | Para archivos que no se dejan eliminar. No sobrescribe |
| Destruir archivo | Sobrescribe, verifica y elimina |

| En carpetas | Qué hace |
|---|---|
| Calcular hashes | Lista el SHA-256 de todos sus archivos y permite guardar un `SHA256SUMS` |
| Verificar SHA256SUMS | Comprueba la carpeta con su archivo de sumas, en verde o rojo |
| Buscar duplicados | Agrupa los archivos idénticos |
| ¿Qué lo está usando? | Muestra los programas que usan algún archivo de dentro |
| Destruir carpeta | Destruye la carpeta y todo su contenido |

Las acciones de carpeta también están en el fondo de una carpeta abierta, salvo *Destruir carpeta*.

<p align="center">
	<img src="assets/verify-hash.png" alt="Ventana de hashes de SystemShredder con un SHA-256 que coincide" width="735" />
</p>

*VirusTotal* abre en el navegador la página de ese SHA-256: solo se envía el hash, nunca el archivo.

<p align="center">
	<img src="assets/duplicates.png" alt="Ventana de archivos duplicados de SystemShredder con tres grupos" width="840" />
</p>

### Otras formas de abrirlo

- **Enviar a → SystemShredder**, el icono del menú Inicio, o arrastrar archivos sobre el programa: pregunta qué hacer con ellos.
- **Otro gestor de archivos:** los que muestran el menú contextual de Windows tienen las mismas entradas. En los demás, crea un comando `"C:\Program Files\SystemShredder\ForceTool.exe" "<ruta>"`.
- **Doble clic** en `.sha256`, `.sha384`, `.sha512`, `.sha1`, `.md5` o `.sfv`: comprueba la lista, salvo que ya los abra otro programa.

### Línea de comandos

Usa `ftool` en terminales y scripts. `ForceTool.exe`, el programa de ventanas, acepta los mismos comandos, pero la consola no espera a que termine.

| Comando | Qué hace |
|---|---|
| `ftool hash <archivo...>` | Calcula hashes; admite comodines |
| `ftool verify <archivo> [hash]` | Comprueba un archivo con un hash o con su archivo de sumas contiguo |
| `ftool check <sumas>` | Comprueba una lista (`SHA256SUMS`, `.md5`, `.sfv`...) |
| `ftool compare <a> <b>` | Compara dos archivos byte a byte |
| `ftool dupes <carpeta...>` | Busca archivos duplicados |
| `ftool info <archivo>` | Fechas, origen, firma digital y flujos ocultos |
| `ftool unblock <archivo>` | Quita la marca «descargado de Internet» |
| `ftool shred <ruta...>` | Sobrescribe, verifica y elimina |
| `ftool reboot-delete <archivo...>` | Borra en el próximo reinicio, sin sobrescribir |
| `ftool locks <ruta...>` | Muestra qué procesos bloquean archivos o carpetas |
| `ftool unlock <ruta...>` | Cierra los procesos que los bloquean |
| `ftool kill <proceso\|pid>` | Cierra procesos por nombre o PID |
| `ftool help`, `ftool version` | Muestra la ayuda o la versión |

```powershell
ftool hash *.iso --out SHA256SUMS
ftool check SHA256SUMS
ftool verify imagen.iso 9f86d081884c7d659a2feaa0c55ad015a3bf4f1b2b0b822cd15d6c15b0f00a08
ftool shred "C:\Datos\secreto.txt" --passes 7 -y
```

### Ajustes

| Opción | Por defecto | Qué hace |
|---|---|---|
| `--algo <alg>` | `sha256` | `crc32`, `md5`, `sha1`, `sha256`, `sha384`, `sha512`, `all` o varios separados por comas |
| `--out <archivo>` | | En `hash`, guarda las sumas en un archivo que `check` entiende |
| `--passes <n>` | `3` | En `shred`, pasadas de 0 a 99; con `0` solo borra |
| `--no-verify` | Verifica | En `shred`, no relee el disco para verificar el borrado |
| `-r`, `--recursive` | No | En `hash` y `shred`, incluye carpetas completas |
| `-y`, `--yes` | No | No pide confirmación |
| `-f`, `--force` | No | Permite rutas protegidas y procesos críticos del sistema |
| `-q`, `--quiet` | No | Muestra solo resultados, avisos y errores |

La variable de entorno `FTOOL_LANG` (`es` o `en`) fuerza el idioma. Los nombres del menú contextual siguen siempre el de Windows.

**Códigos de salida:** `0` éxito · `1` uso · `2` no encontrado · `3` acceso denegado · `4` parcial · `5` error interno · `6` cancelado · `7` no coincide.

### Limitaciones

Los SSD, las memorias USB y las carpetas sincronizadas o con instantáneas pueden conservar copias antiguas que ningún programa puede sobrescribir. Para datos sensibles ahí, usa cifrado de disco, como BitLocker.

### Problemas frecuentes

| Problema | Solución |
|---|---|
| No aparece en el primer menú de Windows 11 | Está en *Mostrar más opciones*; Mayús + clic derecho lo abre directamente. Con el menú clásico ya sale en el primero |
| En *Files* sale en un submenú | En Ajustes → General, en las opciones del menú contextual, desactiva mover las extensiones del shell a un submenú. El texto varía según la versión |
| En *rustyfiles* sale en un submenú | En Ajustes → Menú contextual, desactiva la opción que mueve las extensiones del shell a un submenú |
| La consola no reconoce `ftool` | Abre una consola nueva. Si sigue igual, abre el instalador y elige *Actualizar o reparar* |

### Documentación

- [Documentación completa](DOCUMENTACION.md)
- [Historial de cambios](CHANGELOG.md)

## 🤝 Contribuciones 🤝

1. Haz un *fork* y crea una rama: `git checkout -b mejora/nombre`.
2. Haz los cambios respetando los módulos de `src/` y compila sin avisos.
3. Pasa las pruebas:

   ```powershell
   powershell -ExecutionPolicy Bypass -File tests/run-tests.ps1
   python tests/check-strings.py
   ```

4. Abre un *Pull Request* que describa el cambio.

Los errores y las ideas van en [Issues](https://github.com/FranciscoFdez05/SystemShredder/issues). El CI compila, prueba y prepara cada versión en borrador, y se publica a mano. Los pasos están en [Publicar una versión](DOCUMENTACION.md#publicar-una-versión).

## 📜 Licencia

SystemShredder se distribuye bajo la [licencia MIT](LICENSE). No incluye código de terceros: solo usa bibliotecas de Windows.

---

<p align="center">Developed with ❤ by <a href="https://github.com/FranciscoFdez05">Francisco</a></p>
