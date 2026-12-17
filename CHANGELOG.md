# Historial de Versiones (Changelog)

Todos los cambios notables, modernizaciones y futuras correcciones de **SuperDuperF4** se documentarán cronológicamente en este archivo siguiendo [Versionado Semántico](https://semver.org/lang/es/) (`MAJOR.MINOR.PATCH`).

- Cada corrección de errores recibirá un incremento de parche (`v2.0.1`, `v2.0.2`, etc.).
- Cada nueva funcionalidad compatible recibirá un incremento menor (`v2.1.0`, `v2.2.0`, etc.).
- Cada release contará con su etiqueta Git (`vX.Y.Z`) y compilaciones verificadas en GitHub Releases.

---

## [2.0.0] - 2026-12-16

Primera versión modernizada bajo el nombre **SuperDuperF4**, basada en SuperF4 v1.4 de Stefan Sundin.

### Añadido
- **Motor de terminación escalonado en 6 etapas (`include/killer.c`):**
  1. `TerminateProcess` con espera verificada (`WaitForSingleObject`).
  2. Llamada nativa directa `NtTerminateProcess` vía `ntdll.dll`.
  3. Contención y terminación mediante `JobObject` (`CreateJobObjectW` + `AssignProcessToJobObject` + `TerminateJobObject`).
  4. Cierre forzado de ventana vía `user32!EndTask` (notifica a DWM y CSRSS en aplicaciones congeladas o pantalla completa).
  5. Congelamiento total (`NtSuspendProcess`) + terminación individual de todos los hilos del proceso (`TerminateThread`) + reintento de `NtTerminateProcess`.
  6. Respaldo oculto con `taskkill.exe /F /T /PID <pid>` (`CREATE_NO_WINDOW`).
- **Desenvolvimiento de ventanas modernas:**
  - Soporte para ventanas fantasma congeladas (`HungWindowFromGhostWindow`).
  - Soporte para juegos/apps UWP, Microsoft Store y Xbox Game Pass alojados en `ApplicationFrameHost.exe` (localiza el `CoreWindow` o proceso hijo real).
- **Terminación del árbol de procesos (`KillProcessTree=1`):** Identifica y cierra procesos hijos/auxiliares antes que el proceso padre, comparando marcas de tiempo de creación (`GetProcessTimes`) para evitar falsos positivos por reutilización de PIDs.
- **Escudo de protección de procesos del sistema (`include/safety.c`):**
  - Bloquea PID `0`, `4`, el propio PID de SuperDuperF4 y cualquier proceso en Sesión 0.
  - Consulta `IsProcessCritical` para impedir cierres que provoquen pantallazo azul (BSOD).
  - Protege ventanas del shell (`Progman`, `WorkerW`, `Shell_TrayWnd`, `Shell_SecondaryTrayWnd`, `DV2ControlHost`, `Shell_InputSwitchTopLevelWindow`).
  - Lista interna ampliada de >40 procesos críticos del sistema (`explorer.exe`, `csrss.exe`, `dwm.exe`, `svchost.exe`, `lsass.exe`, `winlogon.exe`, `MsMpEng.exe`, etc.) con respaldo vía `CreateToolhelp32Snapshot` incluso sin permisos elevados.
- **Liberación automática del cursor (`UnclipCursor=1`):** Ejecuta `ClipCursor(NULL)` tras cerrar un proceso para desbloquear el ratón atrapado por juegos en pantalla completa.
- **Detección de atajos en 3 capas:**
  - Hook `WH_KEYBOARD_LL` compatible con `Ctrl`/`Alt` izquierdo y derecho, con despacho asíncrono (`PostMessageW`) para no bloquear el hook nunca.
  - Respaldo a nivel del sistema con `RegisterHotKey(MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, VK_F4)`.
  - `TimerCheck` activado por defecto (`TimerCheck=1`, 50 ms) para máxima compatibilidad con juegos que usan Raw Input o protecciones anti-hook.
- **Autostart elevado sin UAC (`include/autostart.c`):** Creación/eliminación de tarea programada `SuperDuperF4_Autostart` (`/RL HIGHEST`) cuando se activa estando elevado, con respaldo automático a registro `Run -elevate`.
- **Nuevo ícono Bowser Caparazón Azul + Thug Life (`scripts/generate_icons.py`):**
  - Sprites regenerados en alta precisión (Azul = activo, Rojo = desactivado) e íconos `.ico` multi-resolución (`16`, `24`, `32`, `48`, `64`, `256`).
- **Compatibilidad moderna Windows 10/11 y HiDPI (`include/app.exe.manifest`):** Manifiesto `PerMonitorV2` para coordenadas precisas de `xkill` en monitores múltiples o con escalado DPI.
- **Instancia única segura:** Mutex `Local\SuperDuperF4_SingleInstance_Mutex` y soporte `-replace` al elevar privilegios.
- **Suite de pruebas automatizadas (`tests/test_suite.c`, `tests/stubborn_app.c`)** y flujo de CI en GitHub Actions (`.github/workflows/build.yml`).
- **Créditos completos y enlaces de donación al autor original (Stefan Sundin)** tanto en la documentación como en el menú contextual de la bandeja.

### Cambiado
- `TimerCheck` ahora viene activado por defecto (`1`) en `SuperDuperF4.ini`.
- El menú `Options` incluye alternadores directos para `Kill process tree`, enlace al repositorio de `SuperDuperF4`, enlace a `Original SuperF4 (Stefan Sundin)` y enlace `Donate to original author`.
- El deshookeo del ratón en `xkill` ahora utiliza un temporizador Win32 limpio (`UNHOOK_MOUSE_TIMER`) en lugar de crear un hilo separado.

### Corregido (respecto a SuperF4 v1.4)
- Corregido el bug en `ProcessDenylist` que asignaba tamaño incorrecto (`sizeof(struct wchar**)`) y filtraba memoria al recargar la configuración.
- Corregido el bug en `CheckAutostart()` que no verificaba el retorno de `RegOpenKeyEx` antes de leer/cerrar el handle del registro.
- Corregido potencial desbordamiento negativo en `include/error.c` cuando `FormatMessage` devolvía `0` o longitud `< 2`.
- Corregida la posible pérdida de respuesta del hook `WH_KEYBOARD_LL` al ejecutar `TerminateProcess` de forma síncrona dentro del callback del hook.

---

## [1.4] - 2019-01-13 *(SuperF4 original por Stefan Sundin)*
- Última versión oficial de **SuperF4** publicada por Stefan Sundin ([stefansundin/superf4](https://github.com/stefansundin/superf4/releases/tag/v1.4)).
- Sirve como base histórica y funcional para SuperDuperF4.
