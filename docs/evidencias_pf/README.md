# Evidencias del proyecto final

Una carpeta por prueba (`PF-A01/`, `PF-A02/`, …). Cada una lleva su `README.md` con la fecha y hora (Bolivia y UTC), el responsable, el commit del firmware, el log, la salida del análisis y el veredicto.

Comandos, desde la raíz del proyecto, con el Serial Monitor cerrado. `COM3` = placa 1 y `COM4` = placa 2; cambiarlos por los puertos reales:

```powershell
python tools/serial_logger.py --port COM3 --out docs/evidencias_pf/PF-A01/PF-A01_vent_ESP32.log
python tools/analyze_log.py docs/evidencias_pf/PF-A01/PF-A01_vent_ESP32.log -o docs/evidencias_pf/PF-A01/PF-A01_analisis.txt
```

`analyze_log.py` imprime una línea por criterio, terminada en PASS, FAIL, NOT ENOUGH DATA (todavía no hay suficientes repeticiones) o INFO.

| Prueba | Qué mide | Criterio | Sección de `analyze_log.py` |
|---|---|---|---|
| PF-A01 | Portal WiFi (RF16, RNF-PF2) | Configuración ≤ 120 s (×10); con contraseña mala el portal sigue abierto; las credenciales sobreviven a un reinicio; E1 actúa con el portal abierto; sin reinicios del watchdog | `RNF-PF2 WiFi portal (PF-A01)` |
| PF-A02 | Buzzer (F4) | `GAS_ALARM_ON` → `BUZZER_ON` ≤ 100 ms y apagado ≤ 100 ms (×10); nunca suena en `manual` | `F4 alarm buzzer (PF-A02)` |
| PF-A03 | LED de presencia (F5) | `PRESENCE_DETECTED` → `PRESENCE_LED_ON` ≤ 100 ms y apagado ≤ 100 ms (×10) | `F5 presence LED (PF-A03)` |
| PF-A10 | Bloqueo de la conexión MQTT sin Internet (D-08) | Hueco máximo entre `GAS_SAMPLE` < 3 s, con ≥ 10 intentos fallidos | `D-08 connection blocking (PF-A10)` |
| PF-A07 | Estabilidad del sistema completo (RNF-PF1) | ≥ 30 min sin reinicios, integridad ≥ 99 % por `seq`, latencia de almacenamiento ≤ 5 s | `RNF1 stability`, `RNF4 reporting`, `--dynamo` |

## PF-A01 — Portal WiFi

Placa 1 con el firmware `vent`, grabando el log. Celular conectado al AP de la placa (`smartloft-739264-vent`, contraseña `PORTAL_PASSWORD` de `secrets_vent.h`).

1. **Primer arranque sin red guardada.** Borrar la red guardada (`pio run -e vent -t erase`, y volver a cargar el firmware), arrancar la placa y cronometrar desde que aparece el AP hasta que el LED de estado queda fijo. El log muestra `WIFI_PORTAL_OPEN reason=no_saved_network`, `WIFI_CREDENTIALS_SAVED` y `WIFI_CONNECTED`.
2. **Contraseña incorrecta.** Con el portal abierto (BOOT 3 s), enviar el hotspot con una contraseña mala: `WIFI_CREDENTIALS_SUBMITTED` → `WIFI_CREDENTIALS_FAILED`, y el portal sigue abierto (el LED sigue con destellos cortos). Después, enviar la contraseña buena.
3. **Las credenciales persisten.** Reiniciar con EN: la placa se une sola (`WIFI_CONNECTED` sin `WIFI_PORTAL_OPEN`).
4. **Router apagado y vuelto a prender.** Apagar el hotspot: `WIFI_LOST`, reintentos (`WIFI_CONNECTING`) y, a los 120 s, `WIFI_PORTAL_OPEN reason=network_unavailable`. Prender el hotspot: mientras el portal está abierto, WiFiManager apaga la estación para que el AP responda bien, así que la placa no reintenta la red guardada hasta que el portal se cierra por tiempo (`WIFI_PORTAL_CLOSED reason=timeout`, 180 s sin uso). Entonces reintenta la red durante 120 s (`WIFI_CONNECTING` cada 10 s) antes de reabrir el portal, y se une (`WIFI_CONNECTED`). Un escaneo en segundo plano con el portal abierto se probó y falla siempre (`WIFI_SCAN networks=-2`), por eso no se usa.
5. **Reapertura con BOOT.** Mantener BOOT 3 s: `WIFI_PORTAL_OPEN reason=button`.
6. **E1 con el portal abierto.** Con el portal abierto y la placa en `auto`, acercar el gas: `GAS_ALARM_ON` → `ACTUATOR_DONE` y el buzzer suena.
7. Repetir la configuración (pasos 5 y 2 con la contraseña buena) hasta tener **10 tiempos**; el cronómetro mide la parte humana y el log el resto.

## PF-A02 — Buzzer

**Primero sin humo**, con el firmware `vent_local_test` (el gas se simula con `sim_gas_pct`). El script recorre las 7 situaciones 10 veces:

```powershell
pio run -e vent_local_test -t upload
python tools/serial_check.py --board buzzer --port COM3 --log docs/evidencias_pf/PF-A02/PF-A02_local_vent_ESP32.log
python tools/analyze_log.py docs/evidencias_pf/PF-A02/PF-A02_local_vent_ESP32.log -o docs/evidencias_pf/PF-A02/PF-A02_local_analisis.txt
```

| # | Situación | Esperado |
|---|---|---|
| 1 | Sensor calentando después del arranque | No suena y el LED de gas está apagado |
| 2 | `auto` + alarma de gas | Suena como alarma (2 s sonando / 2 s en silencio) y el LED de gas parpadea con el mismo ritmo |
| 3 | Alarma activa y la voz pone `manual` | Deja de sonar |
| 4 | Alarma activa en `manual` y la Nube (C1) pone `auto` | Vuelve a sonar |
| 5 | El gas vuelve a la normalidad | Deja de sonar |
| 6 | `manual` + alarma de gas | No suena nunca y el LED de gas queda apagado |
| 7 | Reporte al Shadow | `buzzer` pasa a `"on"` con la alarma y a `"off"` al terminar |

**Después con gas real**: firmware `vent`, log grabando, el encendedor cerca del MQ-2 en `auto` y luego en `manual`. Filmar el buzzer junto con el LED de gas.

## PF-A03 — LED de presencia

Placa 2 con el firmware `lights`, grabando el log. Esperar `PIR_READY` (30 s), pasar frente al PIR y alejarse; repetir **10 veces**, dejando más de 10 s entre pasadas para que llegue `PRESENCE_CLEARED`. Filmar el LED de presencia (el de la puerta, GPIO32) junto con el PIR.

## PF-A10 — Bloqueo sin Internet (antes y después)

- **Antes:** el log de la P4 `docs/evidencias_p4/A09/A09_vent_ESP32.log`, analizado con la versión actual del script (`max` de los huecos entre `GAS_SAMPLE`: 10 809 ms).
- **Después:** placa 1 con el firmware `vent` en el hotspot. Primero con los datos móviles prendidos hasta `MQTT_CONNECTED` (así la placa guarda la IP del endpoint, `MQTT_DNS_OK`); después **apagar los datos móviles** (hay WiFi pero no Internet). Grabar al menos 10 intentos fallidos de MQTT (≈ 5 min, por la espera creciente entre intentos), luego prender los datos y esperar `MQTT_CONNECTED`.
- **Caso aparte, anotarlo como tal:** si la placa arranca sin Internet, todavía no tiene la IP guardada y cada intento espera la respuesta del DNS (`stage=dns`); medir también ese caso y anotar su `blocked_ms`.

En el log nuevo, cada intento deja `MQTT_CONNECT_FAILED stage=… blocked_ms=…` y cada conexión `MQTT_TIMING tls_ms=… mqtt_ms=… blocked_ms=…`.

## PF-A07 — Estabilidad del sistema completo

Las dos placas con el firmware final, grabando sus logs a la vez, sin tocar la red durante **al menos 30 min**. En ese periodo se pueden hacer PF-A06 y PF-A09 sin reiniciar las placas. Al terminar, exportar los ítems del periodo (`tools/export_dynamo.py`, o el CSV de la consola de DynamoDB) y analizar:

```powershell
python tools/analyze_log.py docs/evidencias_pf/PF-A07/PF-A07_vent_ESP32.log docs/evidencias_pf/PF-A07/PF-A07_lights_ESP32.log --dynamo docs/evidencias_pf/PF-A07/PF-A07_smartloft-data.csv -o docs/evidencias_pf/PF-A07/PF-A07_analisis.txt
```

El mismo periodo se muestra en el dashboard (`reports/dashboard.html`, filtro de fechas); la captura va en esta carpeta.
