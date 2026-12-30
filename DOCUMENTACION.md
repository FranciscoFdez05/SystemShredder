# Documentación de SystemShredder

[English](DOCUMENTATION.en.md) · [Historial de cambios](CHANGELOG.md)

Describe la versión 1.0.0.

- [Arquitectura](#arquitectura)
- [Línea de comandos](#línea-de-comandos)
- [Hash y verificación](#hash-y-verificación)
- [Destrucción de archivos](#destrucción-de-archivos)
- [Bloqueos y procesos](#bloqueos-y-procesos)
- [Duplicados](#duplicados)
- [Información del archivo](#información-del-archivo)
- [Ventanas y menú contextual](#ventanas-y-menú-contextual)
- [Instalación](#instalación)
- [Configuración](#configuración)
- [Compilación](#compilación)
- [Firma digital](#firma-digital)
- [Pruebas](#pruebas)
- [Publicar una versión](#publicar-una-versión)

## Arquitectura

SystemShredder está escrito en C11 y solo usa bibliotecas incluidas en Windows. El mismo código genera dos programas, que se diferencian en el subsistema:

| Programa | Subsistema | Uso |
|---|---|---|
| `ForceTool.exe` | Ventanas | Menú contextual, instalador y ventanas, sin abrir una consola |
| `ftool.exe` | Consola | Terminal y scripts: la consola espera a que termine y recibe su código de salida |

`src/main.c` decide el camino según los argumentos:

1. Si el primero empieza por `gui-`, abre la ventana de esa acción.
2. Si no hay consola y el primero es una ruta existente, pregunta qué hacer con los archivos.
3. En el resto de casos analiza la línea de comandos. Sin argumentos, muestra la ayuda en una consola o la ventana inicial con un doble clic.

La consola y las ventanas comparten el mismo núcleo: cada operación informa del progreso con una función que recibe, y cada interfaz la muestra a su manera.

### Carpetas

| Ruta | Contenido |
|---|---|
| `src/` | Código fuente, recursos y manifiesto |
| `tests/` | Pruebas de extremo a extremo y comprobación de traducciones |
| `assets/` | Logo y capturas |
| `.github/` | CI y texto de instalación de las releases |
| `build.ps1`, `Makefile` | Compilación |
| `package.ps1` | Archivos de una versión |
| `sign.ps1` | Firma digital |
| `install.ps1`, `uninstall.ps1` | Abren el instalador y el desinstalador |
| `ActivarMenu.reg`, `DesactivarMenu.reg` | Registran o quitan solo el menú contextual |

### Módulos de `src/`

| Módulo | Función |
|---|---|
| `main` | Punto de entrada y tabla de comandos |
| `cli` | Análisis de argumentos y ayuda |
| `gui` | Diálogos, elevación por UAC y reparto de acciones |
| `gui_hash` | Ventana de hashes de un archivo |
| `gui_list` | Ventana de lista: hashes, sumas y duplicados |
| `hash` | Cálculo de hashes |
| `verify` | Archivos de sumas y comparación |
| `shred` | Sobrescritura, borrado y borrado al reiniciar |
| `locks` | Consulta y cierre de los procesos que bloquean archivos |
| `process` | Cierre de procesos por nombre o PID |
| `dupes` | Búsqueda de duplicados |
| `info` | Firma, origen, fechas y flujos ocultos |
| `safety` | Rutas protegidas y confirmaciones |
| `setup` | Instalación y desinstalación |
| `collect` | Reúne la selección múltiple en un solo proceso |
| `filelist` | Lista de archivos con recorrido de carpetas |
| `lang`, `strings.inc` | Traducción de español a inglés |
| `privileges`, `log`, `ui`, `util` | Privilegios, mensajes, presentación en consola y utilidades |

## Línea de comandos

~~~text
ftool <comando> [argumentos] [opciones]
~~~

| Comando | Argumentos | Función |
|---|---|---|
| `hash` | `<archivo...>` | Calcula hashes; admite comodines |
| `verify` | `<archivo> [hash]` | Comprueba un archivo con un hash o con su archivo de sumas contiguo |
| `check` | `<sumas>` | Comprueba una lista de sumas |
| `compare` | `<a> <b>` | Compara dos archivos byte a byte |
| `dupes` | `<carpeta...>` | Busca duplicados; nunca borra |
| `info` | `<archivo>` | Fechas, origen, firma y flujos ocultos |
| `unblock` | `<archivo>` | Quita la marca de Internet |
| `shred` | `<ruta...>` | Sobrescribe, verifica y elimina |
| `reboot-delete` | `<archivo...>` | Programa el borrado para el próximo reinicio, sin sobrescribir |
| `locks` | `<ruta...>` | Muestra los procesos que usan los archivos |
| `unlock` | `<ruta...>` | Cierra esos procesos |
| `kill` | `<proceso\|pid>` | Cierra procesos por nombre o PID |
| `help`, `version` | | Ayuda y versión |

| Opción | Se aplica a | Por defecto | Efecto |
|---|---|---|---|
| `--algo <alg>` | `hash`, `verify` | `sha256` en `hash` | `crc32`, `md5`, `sha1`, `sha256`, `sha384`, `sha512`, `all` o varios separados por comas |
| `--out <archivo>` | `hash` | | Guarda las sumas en un archivo |
| `--passes <n>` | `shred` | `3` | Pasadas, de 0 a 99; con `0` borra sin sobrescribir |
| `--no-verify` | `shred` | Verifica | No relee el disco tras sobrescribir |
| `-r`, `--recursive` | `hash`, `shred` | No | Incluye carpetas completas |
| `-y`, `--yes` | Todos | No | No pide confirmación |
| `-f`, `--force` | `shred`, `reboot-delete`, `unlock`, `kill` | No | Permite rutas protegidas y procesos críticos |
| `-q`, `--quiet` | Todos | No | Solo muestra resultados, avisos y errores |
| `--pause` | Todos | No | Espera a ENTER al terminar |
| `--` | Todos | | Lo que sigue son rutas, aunque empiecen por `-` |

Los resultados salen por la salida estándar; los avisos, los errores y el progreso, por la de errores. El color y la barra de progreso solo aparecen en una terminal interactiva.

`shred`, `reboot-delete`, `unlock` y `kill` avisan si no hay permisos de administrador, pero lo intentan igualmente.

### Códigos de salida

| Código | Significado |
|---|---|
| `0` | Éxito |
| `1` | Uso incorrecto |
| `2` | No encontrado |
| `3` | Acceso denegado o ruta protegida |
| `4` | Resultado parcial |
| `5` | Error interno |
| `6` | Cancelado |
| `7` | El hash o el contenido no coincide |

## Hash y verificación

El archivo se lee una sola vez, en bloques de 4 MiB. Cada algoritmo procesa el bloque en paralelo mientras se lee el siguiente. MD5 y los SHA usan la API CNG de Windows (`bcrypt.dll`); CRC32, `ntdll.dll`.

### Archivos de sumas

`--out` y los botones de guardar escriben una línea por hash, en UTF-8 y con rutas relativas a la carpeta del archivo de sumas:

~~~text
<hash> *<ruta relativa>
~~~

`--out` escribe primero en un archivo `.tmp` y lo renombra al final, así que nunca deja un archivo a medias. Si el destino ya existe, pide confirmación.

`check` lee texto UTF-8 (con o sin BOM) o UTF-16LE de hasta 64 MiB. Ignora las líneas vacías y las que empiezan por `#` o `;`, y reconoce estos formatos:

| Formato | Ejemplo |
|---|---|
| GNU | `<hash> *archivo` |
| BSD | `SHA256 (archivo) = <hash>` |
| SFV | `archivo <crc32>` |
| Hash suelto | `<hash>`; el nombre se deduce del archivo, como en `imagen.iso.sha256` |

El algoritmo se detecta por la longitud del hash. `check` devuelve `7` si algún archivo no coincide, `4` si alguno no se pudo comprobar o hay líneas no reconocidas, y `1` si no hay ninguna suma válida.

`verify` acepta el hash en mayúsculas o minúsculas y con prefijo, como `sha256:...`. Sin hash, busca junto al archivo su `.sha512`, `.sha384`, `.sha256`, `.sha1` o `.md5`, en ese orden.

## Destrucción de archivos

`shred` sigue estos pasos con cada archivo:

1. Comprueba que la ruta existe y no está protegida, y pide confirmación.
2. Muestra los procesos que lo bloquean y, tras otra confirmación, los cierra. Las ventanas lo piden todo en un único diálogo.
3. Quita los atributos como *solo lectura*. Si Windows deniega el acceso, toma posesión y da control total a los administradores.
4. Sobrescribe el contenido y los flujos alternativos. Todas las pasadas usan datos aleatorios del generador criptográfico de Windows, salvo la última, que escribe ceros.
5. Relee el disco sin la caché de Windows para comprobar que solo hay ceros.
6. Trunca el archivo a cero bytes, lo renombra con un nombre aleatorio y lo borra.
7. Si no se puede borrar, lo programa para el próximo reinicio.

Si la sobrescritura no se completa o la verificación falla, el archivo se elimina igualmente, pero el resultado es parcial (código `4`) y se avisa de que podría ser recuperable.

### Casos especiales

| Caso | Comportamiento |
|---|---|
| Carpeta | Exige `--recursive`. Si no se puede leer entera, no borra nada |
| Enlace a un archivo | Borra el enlace, no su destino |
| Enlace o unión a una carpeta | Lo rechaza. Dentro de una carpeta, quita solo la unión |
| Archivo con enlaces duros | Avisa de que se destruirá el contenido de todos sus nombres |
| Más de 64 flujos alternativos | Lo elimina sin sobrescribir los que superan ese número, con resultado parcial |

### Rutas protegidas

`shred` y `reboot-delete` las rechazan salvo con `--force`. La comprobación usa la ruta real, después de resolver enlaces y nombres cortos.

- La raíz de cualquier unidad.
- Con todo su contenido: `Windows`, `Archivos de programa` (las dos), `ProgramData`, `Boot`, `Recovery` y `System Volume Information`.
- Solo la carpeta, no lo que hay dentro: `Users` y la del usuario actual.

### Limitaciones

Los SSD, las memorias USB y las carpetas sincronizadas o con instantáneas pueden conservar copias antiguas que ningún programa puede sobrescribir. Para datos sensibles en esos medios, usa cifrado de disco, como BitLocker.

`reboot-delete` no sobrescribe el contenido y solo admite archivos.

## Bloqueos y procesos

`locks` y `unlock` consultan Restart Manager, la API de Windows que indica qué procesos usan un archivo. En una carpeta consultan todos los archivos que contiene, en grupos de 500.

`unlock` cierra los procesos sin guardar sus cambios, tras pedir confirmación. Antes de cerrar cada uno comprueba su hora de inicio, para no afectar a otro proceso que haya reutilizado el PID.

`kill` acepta un PID, un nombre o una ruta, y cierra todos los procesos con ese nombre. Si el nombre no tiene extensión, añade `.exe`. No pide confirmación en la consola.

Los procesos críticos para Windows se omiten salvo con `--force`. Estas acciones activan `SeDebugPrivilege` cuando hay permisos de administrador.

## Duplicados

`dupes` descarta candidatos en tres fases:

1. Agrupa los archivos por tamaño.
2. Compara un resumen de los primeros 64 KiB.
3. Calcula el SHA-256 completo de los que siguen coincidiendo.

Ignora los archivos vacíos, los enlaces y los enlaces duros al mismo contenido. También omite los que solo están en la nube, para no descargarlos.

## Información del archivo

`info` muestra la ruta, el tamaño, las fechas, los atributos, la firma, el origen y los flujos ocultos.

- **Firma:** comprueba la firma Authenticode incrustada sin conectarse a la red, por lo que no consulta si el certificado está revocado. No busca firmas de catálogo.
- **Origen:** lee la marca que Windows añade a lo descargado de Internet (`Zone.Identifier`) y la dirección de descarga, si consta. `unblock` borra esa marca.

## Ventanas y menú contextual

El menú llama a `ForceTool.exe` con una acción interna y la ruta seleccionada:

| Acción | Archivos | Carpetas | Fondo de carpeta | Varios elementos |
|---|---|---|---|---|
| Calcular hashes | Sí | Sí | Sí | Sí |
| Verificar hash... | Sí | | | |
| Información | Sí | | | |
| Verificar SHA256SUMS | | Sí | Sí | |
| Buscar duplicados | | Sí | Sí | Sí |
| ¿Qué lo está usando? | Sí | Sí | Sí | Sí |
| Forzar cierre | Sí | | | |
| Borrar al reiniciar | Sí | | | Sí |
| Destruir archivo / carpeta | Sí | Sí | | Sí |

- **Selección múltiple:** Windows abre un proceso por elemento. El primero recibe las rutas de los demás y abre una sola ventana 300 ms después de la última.
- **Verificar hash:** usa el hash del portapapeles, si lo hay, o el archivo de sumas contiguo. Sobre un archivo de sumas, comprueba la lista entera.
- **Verificar SHA256SUMS:** usa el primero que encuentre en la carpeta: `SHA256SUMS`, `SHA256SUMS.txt`, `SHA512SUMS`, `SHA1SUMS`, `MD5SUMS`, `*.sha256`, `*.sha512`, `*.sha1`, `*.md5` o `*.sfv`.
- **Forzar cierre:** en un `.exe` cierra todos los procesos con su nombre. En otro archivo, muestra los programas que lo tienen abierto y ofrece cerrarlos.
- **VirusTotal:** abre en el navegador la página del SHA-256. No envía el archivo.
- **Doble clic en la lista:** muestra el archivo en su carpeta.
- **Administrador:** *Forzar cierre* de un `.exe`, cerrar programas, *Borrar al reiniciar*, *Destruir* y la instalación piden permiso por UAC.

## Instalación

*Instalar* en el programa de instalación hace estos cambios:

| Elemento | Ubicación |
|---|---|
| Programas | `%ProgramFiles%\SystemShredder\ForceTool.exe`, `ftool.exe` y, con el instalador, `LICENSE.txt` |
| Menú Inicio y escritorio | `SystemShredder.lnk`, para todos los usuarios; el del escritorio es opcional |
| Menú contextual | `HKLM\Software\Classes`, en `*`, `Directory` y `Directory\Background`, clave `shell\ForceToolMenu` |
| Archivos de sumas | Tipo `SystemShredder.Checksum` para `.sha256`, `.sha384`, `.sha512`, `.sha1`, `.md5` y `.sfv`, sin sustituir a otro programa |
| Comando `ftool` | `PATH` del sistema |
| Enviar a | `SystemShredder.lnk` en la carpeta *Enviar a* del usuario |
| Desinstalador | Aplicaciones de Windows |

Si existe `C:\Windows\ForceTool.exe`, de la versión 2.0, lo borra. *Actualizar o reparar* repite el proceso sobre la misma carpeta.

El instalador es el mismo programa con `ForceTool.exe` y `ftool.exe` dentro. `ForceTool.exe` también puede instalar si tiene `ftool.exe` al lado; suelto, como portable, solo ofrece elegir archivos.

Sin ventanas, para despliegues:

~~~text
SystemShredder-1.0.0-win-x64-setup.exe gui-install -y [desktop|nodesktop]
"%ProgramFiles%\SystemShredder\ForceTool.exe" gui-uninstall -y
~~~

El instalador x86 no funciona en un Windows de 64 bits, para no quedar al lado de la otra versión.

*Desinstalar* revierte todos estos cambios. Si un programa está en uso, lo aparta a la carpeta temporal y Windows lo borra al reiniciar. La carpeta de instalación solo se elimina si queda vacía.

`ActivarMenu.reg` y `DesactivarMenu.reg` registran o quitan solo el menú. `ActivarMenu.reg` da por hecho que los programas están en `C:\Program Files\SystemShredder`.

## Configuración

SystemShredder no usa archivos de configuración. Los ajustes son las opciones de cada comando y estas variables de entorno:

| Variable | Valores | Efecto |
|---|---|---|
| `FTOOL_LANG` | `es`, `en` | Idioma de la consola y las ventanas. Por defecto, español si Windows está en español e inglés en otro caso |
| `NO_COLOR` | Cualquiera | Desactiva el color y la barra de progreso en la consola |

Los nombres del menú contextual, y los botones de la ventana *¿Qué desea hacer?*, siguen siempre el idioma de Windows.

## Compilación

`build.ps1` usa MinGW-w64 si `gcc` y `windres` están en el `PATH`; si no, busca Visual Studio con las herramientas de C++ y compila para x64, o para la arquitectura de `-Arch` (`x64`, `x86` o `arm64`). `-Setup` crea el instalador con los programas ya compilados. Solo sustituye los ejecutables anteriores si todo compila.

~~~powershell
powershell -ExecutionPolicy Bypass -File build.ps1
~~~

| Parámetro | Por defecto | Efecto |
|---|---|---|
| `-Arch <arquitectura>` | `x64` | `x64`, `x86` o `arm64`; las dos últimas requieren Visual Studio |
| `-OutDir <carpeta>` | Raíz del repositorio | Dónde deja los programas |
| `-Setup` | No | Crea `setup.exe` con los programas que ya hay en `-OutDir` |
| `-Sign` | No | Firma lo compilado con `sign.ps1` |
| `-VisualStudio` | No | Usa Visual Studio aunque MinGW-w64 esté instalado |

Con MinGW-w64 también se puede usar `make`:

| Orden | Efecto |
|---|---|
| `make` | Compila los dos programas |
| `make debug` | Compila con símbolos y sin optimizar |
| `make test` | Compila y ejecuta las pruebas |
| `make clean` | Borra los programas y el recurso compilado |

`package.ps1` genera en `dist/` el instalador, el portable y la línea de comandos de las tres arquitecturas, con `SHA256SUMS`. Requiere Visual Studio y borra antes el contenido de `dist/`. Con `-Arch` genera solo las arquitecturas indicadas y con `-Sign` firma los programas.

Los archivos `.c` de `src/` se incluyen solos. Una biblioteca nueva hay que añadirla en `build.ps1` y en `Makefile`.

### Textos y traducciones

Los textos se escriben en español en el código y su traducción se añade a `src/strings.inc`:

~~~c
S("Texto en español: %s", "English text: %s")
~~~

Los formatos, como `%s`, deben coincidir en número y orden. Los nombres del menú contextual están en `src/resource.rc`, en los dos idiomas.

## Firma digital

~~~powershell
.\sign.ps1
~~~

Firma los dos programas con SHA-256 y un sello de tiempo. `.\build.ps1 -Sign` compila y firma.

| Parámetro | Por defecto | Efecto |
|---|---|---|
| `-Thumbprint <huella>` | | Usa un certificado concreto |
| `-SelfSigned` | No | Crea un certificado propio, válido 5 años, si no hay ninguno |
| `-TimestampServer <url>` | `http://timestamp.digicert.com` | Servidor del sello de tiempo |

Sin `-Thumbprint` elige entre los certificados de firma vigentes del usuario y prefiere los emitidos por una entidad. Un certificado propio delata modificaciones, pero Windows sigue mostrando *editor desconocido*.

## Pruebas

~~~powershell
powershell -ExecutionPolicy Bypass -File tests/run-tests.ps1
python tests/check-strings.py
~~~

| Prueba | Qué comprueba |
|---|---|
| `run-tests.ps1` | 78 comprobaciones de `ftool.exe`. Trabaja en una carpeta temporal, solo cierra procesos que ella misma inicia y no necesita administrador |
| `gui-test.ps1` | Que el portable permite elegir un archivo y calcula su hash. Requiere un escritorio |
| `install-test.ps1` | Actualización desde la 2.0, reinstalación y desinstalación. Cambia el sistema: solo se ejecuta en GitHub Actions |
| `check-strings.py` | Que cada texto visible tenga traducción, que no sobre ninguna y que los formatos coincidan |

`run-tests.ps1` necesita `ftool.exe` ya compilado; con `-Exe <ruta>` prueba otro. `check-strings.py` necesita Python 3.

`tests/release-notes.ps1` no es una prueba: el CI lo usa para escribir la descripción de la release.

## Publicar una versión

1. Cambia la versión en `src/version.h` (texto y números) y `src/app.manifest`.
2. Añade los cambios a `CHANGELOG.md`, con la versión y la fecha.
3. Sube los cambios a `main` y espera a que pase el CI, que compila y prueba en x64, x86 y ARM64.
4. Crea y sube la etiqueta `vX.Y.Z`. El CI crea la release en borrador, con los archivos y la descripción de `CHANGELOG.md` y `.github/instalacion.md`.
5. Revisa el borrador y publícalo.
