<div align="center">

<img src="media/bowser-blue-256.png" alt="SuperDuperF4 Blue-Shell Thug Life Bowser" width="128" height="128" />

# SuperDuperF4

**Cierra al instante prácticamente cualquier juego o programa congelado en Windows 10 y Windows 11, con protección férrea contra el cierre accidental de procesos del sistema.**

[![Versión](https://img.shields.io/badge/versi%C3%B3n-2.0.0-0052E0.svg)](CHANGELOG.md)
[![Licencia](https://img.shields.io/badge/licencia-GPL--3.0-green.svg)](LICENSE)
[![Plataforma](https://img.shields.io/badge/plataforma-Windows%2010%20%2F%2011%20(x64%20%26%20x86)-blue.svg)](https://github.com/ixyren/SuperDuperF4/releases)
[![Basado en](https://img.shields.io/badge/basado%20en-SuperF4%20v1.4%20(Stefan%20Sundin)-lightgrey.svg)](https://github.com/stefansundin/superf4)

</div>

---

## ¿Qué es SuperDuperF4?

**SuperDuperF4** es una modernización completa (v2.0.0) de [SuperF4](https://github.com/stefansundin/superf4) —el clásico programa de Stefan Sundin que no recibía actualizaciones desde 2019— conservando su esencia minimalista, ultra ligera y sin interfaz pesada, pero rediseñando por completo su motor de detección y terminación de procesos para Windows modernos.

Muchos juegos en pantalla completa exclusiva, aplicaciones Electron/Chromium, juegos de Xbox Game Pass / Microsoft Store (UWP) y programas bloqueados ignoran `Alt+F4` e incluso sobreviven al `TerminateProcess` simple del SuperF4 original. **SuperDuperF4** resuelve esto con un **motor escalonado de 6 etapas**, **detección de atajos en 3 capas**, **desenvolvimiento automático de ventanas fantasma y UWP**, **terminación de árbol de procesos**, **liberación del cursor atrapado** y un **escudo integrado para procesos críticos de Windows**.

---

## Descargas (v2.0.0)

Desde la página oficial de [Releases en GitHub](https://github.com/ixyren/SuperDuperF4/releases/tag/v2.0.0) puedes descargar:

- **Instalador Windows (x64 y x86 automático):** [`SuperDuperF4-2.0.0-Setup.exe`](https://github.com/ixyren/SuperDuperF4/releases/download/v2.0.0/SuperDuperF4-2.0.0-Setup.exe)
- **Portable 64-bit (x64):** [`SuperDuperF4-2.0.0-x64.zip`](https://github.com/ixyren/SuperDuperF4/releases/download/v2.0.0/SuperDuperF4-2.0.0-x64.zip)
- **Portable 32-bit (x86):** [`SuperDuperF4-2.0.0-x86.zip`](https://github.com/ixyren/SuperDuperF4/releases/download/v2.0.0/SuperDuperF4-2.0.0-x86.zip)

---

## ¿Qué cambia respecto a SuperF4 v1.4?

| Característica | SuperF4 v1.4 (2019) | SuperDuperF4 v2.0.0 (2026) |
| :--- | :--- | :--- |
| **Motor de cierre** | Solo `TerminateProcess` simple | **Motor escalonado de 6 etapas**: `TerminateProcess` → `NtTerminateProcess` → `JobObject` (`TerminateJobObject`) → `EndTask` (DWM/CSRSS) → Suspensión (`NtSuspendProcess`) + cierre de todos los hilos → `taskkill /F /T` oculto |
| **Ventanas congeladas ("No responde")** | Mataba la ventana fantasma o fallaba | Desenvuelve la ventana real con `HungWindowFromGhostWindow` |
| **Juegos UWP / Xbox Game Pass / Store** | Apuntaba a `ApplicationFrameHost.exe` | Detecta el proceso hijo real (`CoreWindow`) dentro de `ApplicationFrameHost.exe` y cierra el juego/app real sin tumbar el contenedor |
| **Procesos hijos / auxiliares** | Quedaban vivos (launchers, renderers, crash reporters) | **Terminación de árbol (`KillProcessTree=1`)** de abajo hacia arriba verificando tiempos de creación para evitar colisiones de PID reciclado |
| **Detección de `Ctrl+Alt+F4`** | Hook único síncrono (Windows podía desactivarlo bajo carga o juegos con Raw Input) | **3 capas**: `WH_KEYBOARD_LL` (Ctrl/Alt izq. y der., despacho asíncrono <1 ms) + `RegisterHotKey` + `TimerCheck` (50 ms activo por defecto) |
| **Protección del sistema** | Solo `explorer.exe` en el `.ini` | **Escudo multinivel**: bloquea PID 0/4/propio, Sesión 0, procesos críticos de Windows (`IsProcessCritical`), clases de escritorio/barra (`Progman`, `WorkerW`, `Shell_TrayWnd`), lista interna de >40 procesos críticos de Windows y `ProcessDenylist` del usuario |
| **Cursor atrapado por juegos** | Podía quedar bloqueado en un rectángulo invisible | Libera automáticamente el cursor con `ClipCursor(NULL)` (`UnclipCursor=1`) |
| **Pantallas HiDPI / Multi-monitor** | Sin manifiesto DPI moderno | Manifiesto **PerMonitorV2** + compatibilidad declarada Windows 10/11 |
| **Autostart con privilegios** | Usaba Registro `Run -elevate` (provocaba UAC al iniciar sesión) | Usa **Programador de Tareas** (`/RL HIGHEST`) cuando se configura estando elevado para iniciar sin ventana UAC |
| **Ícono** | Bowser clásico verde / rojo | **Bowser Caparazón Azul con gafas Thug Life** (Azul = activo, Rojo = desactivado) |

---

## Controles y Uso

Al igual que SuperF4, SuperDuperF4 vive discretamente en la bandeja del sistema:

- **`Ctrl + Alt + F4`**: Fuerza el cierre inmediato de la ventana en primer plano y su árbol de procesos (soporta `Ctrl` y `Alt` izquierdo o derecho).
- **`Win + F4`** *(o clic central en el ícono de la bandeja, o menú `xkill`)*: Activa el cursor calavera (`xkill`). Haz **clic izquierdo** sobre cualquier ventana para forzar su cierre; pulsa **`Esc`** o **clic derecho** para cancelar.
  - *Nota:* `Ctrl + Win + F4` sigue funcionando normalmente para cerrar escritorios virtuales de Windows.
- **Clic izquierdo en el ícono de la bandeja**: Activa / desactiva SuperDuperF4.
  - **Bowser Caparazón Azul + Thug Life**: Activo.
  - **Bowser Caparazón Rojo + Thug Life**: Desactivado.
- **Shift + Clic central en la bandeja**: Abre `SuperDuperF4.ini`.
- **Clic derecho en la bandeja**: Abre el menú contextual (`Enable/Disable`, `Elevate`, `Options`, `xkill`, `Exit`).

> **Consejo para juegos con permisos de Administrador:** Si un juego o programa se ejecuta como Administrador, debes elevar SuperDuperF4 (clic derecho en bandeja → `Elevate`, o activar `AlwaysElevate=1` en `SuperDuperF4.ini`). Windows bloquea por seguridad que un proceso estándar cierre un proceso elevado.

---

## Protección contra procesos del sistema

SuperDuperF4 está diseñado para **no cerrar jamás** procesos esenciales de Windows ni tu escritorio por accidente:

1. **IDs protegidos de raíz:** PID `0` (Idle), PID `4` (System) y el propio PID de SuperDuperF4.
2. **Sesión 0:** Ningún servicio del sistema en Sesión 0 puede ser terminado.
3. **Procesos críticos del kernel (`IsProcessCritical`):** Cualquier proceso cuya terminación causaría un pantallazo azul (BSOD) es rechazado automáticamente.
4. **Ventanas del Shell:** Clases `Progman`, `WorkerW`, `Shell_TrayWnd`, `Shell_SecondaryTrayWnd`, `DV2ControlHost` y `Shell_InputSwitchTopLevelWindow` son ignoradas incluso en modo `xkill`.
5. **Lista interna de procesos protegidos (`ProtectSystemProcesses=1`):** Protege `explorer.exe`, `csrss.exe`, `dwm.exe`, `svchost.exe`, `lsass.exe`, `wininit.exe`, `winlogon.exe`, `services.exe`, `smss.exe`, `sihost.exe`, `taskhostw.exe`, `ShellExperienceHost.exe`, `StartMenuExperienceHost.exe`, `SearchHost.exe`, `MsMpEng.exe`, `SecurityHealthService.exe`, `ApplicationFrameHost.exe`, entre otros.
6. **`ProcessDenylist` personalizado:** Puedes añadir cualquier programa adicional en `SuperDuperF4.ini` (por ejemplo, `obs64.exe` o `discord.exe`).

---

## Configuración (`SuperDuperF4.ini`)

```ini
[General]
TimerCheck=1
KillProcessTree=1
ProtectSystemProcesses=1
UnclipCursor=1
ProcessDenylist=explorer.exe

[Advanced]
AlwaysElevate=0
```

Para recargar cambios editados manualmente en el `.ini`, haz doble clic izquierdo en el ícono de la bandeja (Desactivar y Activar).

---

## Nota técnica sobre Anti-Cheat a nivel de Kernel

SuperDuperF4 opera en modo usuario con `SeDebugPrivilege` y APIs nativas (`NtTerminateProcess`, `NtSuspendProcess`, Job Objects, terminación de hilos y `taskkill`). Esto permite cerrar prácticamente cualquier aplicación, juego congelado, proceso UWP o proceso con permisos de Administrador.

El único límite infranqueable desde modo usuario en Windows son los **procesos protegidos por driver kernel (PPL / Ring-0)** —como ciertos sistemas anti-cheat dedicados (Vanguard, FACEIT AC, EasyAntiCheat en su servicio kernel) o procesos del sistema protegidos por Windows Defender PPL—, ya que el propio núcleo de Windows deniega cualquier handle `PROCESS_TERMINATE` sin un driver firmado en kernel.

---

## Compilación desde código fuente

Requisitos: `llvm-mingw` o `mingw-w64` (`x86_64-w64-mingw32-gcc`, `i686-w64-mingw32-gcc`, `windres`) y Python 3 (solo si deseas regenerar los íconos).

```powershell
# Regenerar íconos (opcional, usa solo librería estándar de Python)
python scripts/generate_icons.py

# Compilar binarios portables x64 y x86 (sin dependencias externas)
powershell -ExecutionPolicy Bypass -File .\build.ps1 -Mode release

# Ejecutar pruebas automatizadas de seguridad y cierre forzado
powershell -ExecutionPolicy Bypass -File .\build.ps1 -Mode test
```

---

## Historial de Versiones

Consulta [CHANGELOG.md](CHANGELOG.md) para ver el hilo completo de versiones y cada corrección o mejora publicada.

---

## Créditos, Autor Original y Donaciones

**SuperDuperF4** es un fork modernizado y ampliado basado en el excelente trabajo original de **Stefan Sundin** en **SuperF4** (bajo licencia **GPL-3.0**). Todo el concepto original, el enfoque minimalista, la mecánica de `Ctrl+Alt+F4`, el modo `xkill` con `Win+F4` y el sprite base de Bowser provienen de su proyecto.

Si este programa te resulta útil y deseas apoyar al creador original de SuperF4, puedes visitar su página oficial y donarle directamente aquí:

- **Proyecto original SuperF4 (GitHub):** https://github.com/stefansundin/superf4
- **Página oficial de SuperF4 (Stefan Sundin):** https://stefansundin.github.io/superf4/
- **Sitio web y centro de donaciones de Stefan Sundin:** https://stefansundin.github.io/ *(también https://stefansundin.com/)*
- **Donar vía GitHub Sponsors (100% para el autor):** https://github.com/sponsors/stefansundin
- **Apoyar vía Patreon:** https://www.patreon.com/stefansundin

---

## Licencia

Distribuido bajo la licencia **GNU General Public License v3.0 (GPL-3.0)**. Consulta el archivo [LICENSE](LICENSE) para más detalles.
