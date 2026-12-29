# Historial de cambios

Los cambios de cada versión de SystemShredder, de la más reciente a la más antigua.

La numeración empieza de nuevo en la 1.0.0, que es posterior a la 2.0: el programa se ha rehecho por completo.

## 1.0.0 - 2026-12-29

### Cambiado

- **`shred` pide confirmación y `kill` rechaza los procesos críticos para Windows.** Si usas el programa en scripts, añade `-y` para no confirmar y `--force` solo si de verdad necesitas cerrar un proceso crítico.
- **El programa ya no está en `C:\Windows`: se instala en `Archivos de programa\SystemShredder`.** El instalador quita la copia antigua y su menú. En scripts, cambia `C:\Windows\ForceTool.exe` por `ftool`, que queda disponible en cualquier consola.
- Destruir un archivo ahora sobrescribe su contenido: varias pasadas de datos aleatorios, una final de ceros y una lectura del disco para comprobarlo. La 2.0 solo lo borraba, así que se podía recuperar.
- Las carpetas del sistema, la raíz de las unidades y la carpeta de tu perfil están protegidas y no se pueden destruir salvo con `--force`.
- El menú del clic derecho abre ventanas con progreso en lugar de una consola, y solo pide permiso de administrador en las acciones que lo necesitan.

### Añadido

- Instalador `SystemShredder-1.0.0-win-x64-setup.exe`, con acceso en el menú Inicio, icono de escritorio opcional y desinstalador en las aplicaciones de Windows.
- Portable `SystemShredder-1.0.0-win-x64-portable.exe`: ábrelo, elige archivos y decide qué hacer con ellos, sin instalar nada. También puedes arrastrarlos sobre él.
- Línea de comandos `systemshredder-cli-1.0.0-win-x64.exe`, que el instalador añade como `ftool`: la consola espera a que termine y recibe un código de salida distinto según el resultado.
- Versiones para Windows en ARM y para Windows de 32 bits.
- Cálculo de hashes CRC32, MD5, SHA-1, SHA-256, SHA-384 y SHA-512 en una sola lectura, con botones para copiarlos, guardarlos o buscarlos en VirusTotal sin enviar el archivo.
- Verificación de un archivo con el hash publicado por su autor, y de listas `SHA256SUMS`, `.sha256`, `.sha384`, `.sha512`, `.sha1`, `.md5` y `.sfv` con doble clic.
- Búsqueda de archivos duplicados en carpetas. Solo informa: nunca borra.
- «¿Qué lo está usando?»: muestra los programas que tienen abierto un archivo o una carpeta y permite cerrarlos.
- «Información»: firma digital, origen de Internet, fechas y flujos ocultos. También puede quitar la marca de descargado de Internet.
- «Borrar al reiniciar», para archivos que no se dejan borrar.
- Destrucción de carpetas completas y de los flujos ocultos de cada archivo.
- Menú también en carpetas y en el fondo de una carpeta abierta, con selección múltiple en una sola ventana, y entrada en «Enviar a».
- Comparación de dos archivos byte a byte con `ftool compare`.
- Interfaz en español e inglés según el idioma de Windows. Se puede cambiar con la variable `FTOOL_LANG`.

### Corregido

- Al destruir un archivo ya no se cierran los programas que solo comparten su nombre: con `chrome.txt` se cerraba Chrome. Ahora se cierran los que tienen abierto ese archivo, después de avisar.
- Los permisos de un archivo bloqueado se cambian también en un Windows que no esté en español.
- Funcionan los archivos con caracteres de cualquier idioma en el nombre.

## 2.0 - 2025-12-22

Primera versión publicada.

- `kill`: cierra procesos por nombre con `SeDebugPrivilege`.
- `shred`: toma posesión del archivo y lo borra, o programa el borrado para el próximo reinicio. No sobrescribe el contenido.
- Menú contextual mediante `ActivarMenu.reg`.
- Documentación en español e inglés.
