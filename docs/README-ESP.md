[🇪🇸 Español](README-ESP.md) | [🇬🇧 English](../README.md)
# 🛠️ ForceTool v2.0 (C-Core)

**ForceTool** es una utilidad de sistema de alto rendimiento escrita en C que permite gestionar procesos y archivos bloqueados mediante el uso directo de la API de Windows. Sustituye la lógica convencional por una implementación nativa capaz de interactuar con capas profundas del sistema operativo.

![alt text](../img/image.png)

## ✨ Características ✨ 

* **Forzar Cierre (Kill):** Finaliza procesos de forma agresiva utilizando privilegios de depuración (`SeDebugPrivilege`).
* **Destrucción de Archivo (Shred):** 
    * Toma de posesión automática (`takeown`) y concesión de permisos totales (`icacls`) para superar errores de acceso denegado.
    * Borrado inmediato mediante `FILE_FLAG_DELETE_ON_CLOSE`.
    * **Kernel Fallback:** Si el archivo está bloqueado por el núcleo, se programa automáticamente para ser eliminado en el próximo reinicio del sistema.

## 🖥️ Requisitos

* **Sistema Operativo:** Windows 10 / 11.
* **Compilador:** GCC (vía MSYS2/MinGW) para la compilación del script de C.
* **Permisos:** Debe ejecutarse con privilegios de Administrador para realizar cambios en el sistema.

## 📦 Guía de instalación ⚙️
- Puedes usar el ejecutable de **Releases** o crear tu mismo el ejecutable
- **Para crear el ejecutable:** Desde la terminal de VS Code, usa el siguiente comando:

    ```powershell
     gcc SystemShredder.c -o ForceTool.exe -ladvapi32 -luser32 -lkernel32
    ```

1.  **Mover a la carpeta de sistema:**
    Copia el archivo `ForceTool.exe` generado a `C:\Windows\`.

2.  **Habilitar Menú Contextual:**
    Ejecuta el archivo `ActivarMenu.reg` para integrar las opciones en el clic derecho de Windows.

## 📋 Guía de uso 🕹️

### Menú Contextual (Recomendado):
* Haz clic derecho sobre un archivo -> **SystemShredder** -> **Force Kill** (Forzar Cierre) o **Shred File** (Destruir Archivo).

### Línea de comandos:
* `ForceTool.exe kill "nombre_del_proceso"`
* `ForceTool.exe shred "ruta_del_archivo"`

## 📜 Licencia

📄 Este proyecto está licenciado bajo la Licencia MIT. Consulta el archivo `LICENSE` para más detalles.


**Developed with ❤️ by [Francisco](https://github.com/FranciscoFdez05)**
