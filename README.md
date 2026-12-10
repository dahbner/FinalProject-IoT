# SmartLoft: monoambiente inteligente — SIS-234, Proyecto Final

Maqueta de un monoambiente con **dos objetos inteligentes** conectados a AWS IoT Core:

- **Placa 1 — ventilación:** un MQ-2 mide gas y humo; si el índice supera un umbral, un servo SG90 abre la ventana y la cierra al volver a la normalidad. La regla funciona en la placa (Edge), aun sin Internet.
- **Placa 2 — luces y entrada:** cinco LEDs representan las luces de la cocina, la habitación, la sala de estar, el baño y el escritorio (con nombres que se cambian por voz); un PIR AM312 detecta presencia en la entrada y un LED la indica.

Se controlan por voz o texto desde la skill de Alexa **"monoambiente inteligente"**. Alexa y la Nube nunca hablan con las placas: todo pasa por el **Device Shadow** de cada una. Cada reporte se guarda en DynamoDB con su origen (`voice`, `edge`, `cloud`, `boot`).

```text
Usuario → Alexa (simulador) → AWS Lambda (skill) → DynamoDB (vinculación)
                                                 → Shadow -vent   ⇄ Placa 1 (MQTT/TLS) → MQ-2 + servo
                                                 → Shadow -lights ⇄ Placa 2 (MQTT/TLS) → 5 LEDs + PIR
Shadows → reglas de AWS IoT → Lambda de datos   → DynamoDB (histórico)
                            → Lambda de control → Shadow -vent (vuelve a automático)
```

- **Informe del proyecto final:** [Informe_Proyecto_Final.md](Informe_Proyecto_Final.md)
- **Evidencia del proyecto final:** [docs/evidencias_pf/](docs/evidencias_pf/)
- **Informe técnico de la Práctica 4:** [Informe_P4.md](Informe_P4.md)
- **Informe de la Práctica 3** (sin cambios): [Informe.md](Informe.md). El código que describe ese informe está en el tag [`p3-final`](https://github.com/Andres004/FourthProject-AWS-IoT/tree/p3-final) (commit `73fed14`): los enlaces de `Informe.md` a `src/`, `lambda/` e `include/config.h` corresponden a esa versión, porque en la P4 el código se reorganizó.
- **Evidencia de cada prueba:** [docs/evidencias_p4/](docs/evidencias_p4/)

---

## 1. Qué necesitas

| Hardware | Software y cuentas |
|---|---|
| ESP32 DOIT DevKit V1 (30 pines) — placa 1 | VS Code con PlatformIO |
| ESP32-DevKitC (38 pines) — placa 2 | Python 3.11 o más reciente (para los scripts) |
| Sensor MQ-2 (módulo con salida AO) y servo SG90 | Cuenta de AWS (región `us-east-2`, Ohio) |
| Sensor PIR AM312 | Cuenta de Amazon Developer (Alexa Developer Console) |
| 5 LEDs amarillos (luces) y 3 LEDs indicadores (gas y conexión en la placa 1, presencia en la placa 2) y uno opcional de conexión en la placa 2, cada uno con 220 Ω | Una red WiFi de 2.4 GHz (un solo hotspot para las dos placas) |
| Divisor de 10 kΩ / 15 kΩ y capacitor de 100 nF para el MQ-2 | |
| Módulo buzzer activo de 3 pines (se activa con LOW) | |
| Fuente de 5 V / 2 A para el servo y el MQ-2, y un capacitor de 1000 µF / 10 V | |

## 2. Conexiones

**Placa 1 (ventilación).** La ESP32 se alimenta por USB. El servo y el MQ-2 se alimentan de la fuente externa de 5 V / 2 A, con **GND común** con la placa. El 5 V de la fuente nunca va a VIN, 3V3 ni a un GPIO. Las dos placas **no comparten GND**.

| Componente | Pin del componente | Conexión |
|---|---|---|
| Servo SG90 | Señal (naranja) | GPIO13 (cable `SERVO`) |
| Servo SG90 | V+ (rojo) / GND (marrón) | Fuente 5 V / GND común, con un capacitor de 1000 µF / 10 V entre 5 V y GND cerca del servo (franja "−" a GND) |
| MQ-2 | AO | Divisor: AO → 10 kΩ → **GPIO34** → 15 kΩ → GND, con 100 nF de GPIO34 a GND (cable `MQ2`) |
| MQ-2 | VCC / GND | Fuente 5 V / GND común |
| LED indicador de gas | D32 → LED → 220 Ω → GND | Parpadea con el buzzer (2 s / 2 s) durante la alarma de gas en modo automático; apagado en cualquier otro caso, también en manual |
| Buzzer (módulo de 3 pines) | I/O | GPIO25: suena con LOW; mientras hay alarma de gas en modo automático suena 2 s y calla 2 s, con el LED de gas a la par |
| Buzzer (módulo de 3 pines) | VCC / GND | VCC → GPIO33, que el firmware deja en HIGH (el pin 3V3 queda tapado por la protoboard, y con VCC a 5 V un HIGH de 3.3 V no lo silenciaba) / GND común |
| LED de estado de la conexión (blanco) | D26 → LED → 220 Ω → GND | Destello corto: portal WiFi abierto · Parpadeo rápido: sin WiFi · Parpadeo lento: sin AWS · Fijo: en línea |

El divisor deja 5 V × 15 / 25 = **3.0 V** en GPIO34. **Antes de conectar el AO real**, comprobarlo con la punta del AO en +5 V: el multímetro debe marcar unos 3.0 V en GPIO34, nunca más de 3.3 V.

**Placa 2 (luces y entrada).** Alimentada por USB.

| Componente | Conexión | Cable |
|---|---|---|
| Luz de la cocina | GPIO23 → 220 Ω → LED → GND | `L-COC` |
| Luz de la habitación | GPIO22 | `L-HAB` |
| Luz de la sala de estar | GPIO21 | `L-SAL` |
| Luz del baño | GPIO19 | `L-BAN` |
| Luz del escritorio | GPIO18 | `L-ESC` |
| PIR AM312 | OUT → GPIO26; VCC → 3V3; GND → GND | `PIR` |
| LED de presencia (en la puerta) | GPIO32 → 220 Ω → LED → GND | Encendido fijo mientras el PIR detecta presencia; se apaga 10 s después del último movimiento |
| LED de estado de la conexión (opcional, sin cablear en la maqueta) | GPIO33 → 220 Ω → LED → GND | Destello corto: portal WiFi abierto · Parpadeo rápido: sin WiFi · Parpadeo lento: sin AWS · Fijo: en línea |

Esquemáticos: [placa 1](docs/img/esquematico_vent.svg) y [placa 2](docs/img/esquematico_lights.svg).

## 3. Puesta en marcha

### 3.1 AWS y Alexa (una sola vez)

La configuración de AWS IoT Core, las reglas, las Lambdas, DynamoDB y la skill está en el [Informe_P4 §3.4–3.5](Informe_P4.md#34-configuración-en-aws) y en [aws/](aws/).

Cada placa necesita su propio *Thing* y su propio certificado: `smartloft-739264-vent` (placa 1) y `smartloft-739264-lights` (placa 2).

### 3.2 Firmware de las placas

1. Copia `include/secrets_vent.example.h` como `include/secrets_vent.h` y `include/secrets_lights.example.h` como `include/secrets_lights.h`. Completa en cada uno la contraseña del portal WiFi (`PORTAL_PASSWORD`), el endpoint de AWS IoT, el certificado raíz (`AmazonRootCA1.pem`) y **el certificado y la clave privada de esa placa**. **Nunca subas los `secrets_*.h` ni los certificados al repositorio**: están en `.gitignore`.
2. Si usas otros *Things*, cambia `LINK_CODE` en [include/config_common.h](include/config_common.h) (`smartloft-<LINK_CODE>-vent` / `-lights`).
3. Antes de la primera carga de la placa 1, pon en [include/config_vent.h](include/config_vent.h) los valores medidos: `gas::SUPPLY_MV` (tensión del bus de 5 V con carga), `gas::WARMUP_MS`, los umbrales por defecto y los ángulos de la ventana.
4. Carga cada firmware en su placa y abre el monitor:

```bash
pio run -e vent -t upload -t monitor
```

```bash
pio run -e lights -t upload -t monitor
```

La primera vez, la placa abre su portal WiFi (`WIFI_PORTAL_OPEN`; el LED de estado, si está cableado, da destellos cortos): conéctate desde el celular al AP `smartloft-739264-vent` o `-lights` con la contraseña del portal y elige la red. La red queda guardada; para cambiarla, mantén presionado BOOT 3 s.

Al arrancar, el monitor muestra `LINK_CODE 739264`. Cuando aparecen `MQTT_CONNECTED` y `GET_RX`, la placa está en línea. La placa 1 no da alarmas mientras el MQ-2 se calienta (`GAS_READY` marca el final); la placa 2 ignora el PIR los primeros 30 s (`PIR_READY`).

| Entorno | Placa | Para qué |
|---|---|---|
| `vent` | 1 | Firmware real, conectado a AWS |
| `lights` | 2 | Firmware real, conectado a AWS |
| `vent_local_test` | 1 | Sin AWS: los `delta` se escriben en el monitor serie; el gas se puede simular |
| `lights_local_test` | 2 | Sin AWS: los `delta` se escriben en el monitor serie |

## 4. Cómo usarlo: frases para Alexa

En la [Alexa Developer Console](https://developer.amazon.com/alexa/console/ask), abre la skill → pestaña **Test** → **Development** → **Spanish (US)** y escribe las frases. **Empieza siempre con `abre monoambiente inteligente`**: sin abrir la skill, responde Alexa general.

| Para… | Escribe | Respuesta esperada |
|---|---|---|
| Vincular la casa | `vincula mi casa con el código siete tres nueve dos seis cuatro` | "Listo, tu casa con el código 739264 quedó vinculada." |
| Cambiar / desvincular | `cambia mi casa al código cinco uno ocho tres cero seis` · `desvincula mi casa` | Confirma el cambio o el borrado |
| Luces | `enciende la luz de la cocina` · `apaga la luz del baño` · `apaga todas las luces` | "Listo, la luz de la cocina quedó encendida." |
| Estado de una luz | `está encendida la luz de la sala` | "La luz de la sala está apagada." |
| Gas | `hay gas en la cocina` | Índice de gas, umbral y si hay alarma |
| Ventana (solo en manual) | `abre la ventana` · `cierra la ventana` · `cómo está la ventana` | En automático, explica que hay que pasar a manual |
| Modo | `activa el modo manual` · `activa el modo automático` · `en qué modo está la ventilación` | Confirma el modo |
| Umbrales | `cuáles son los umbrales de gas` · `cambia el umbral alto a veinte por ciento` | Valida 1–99 y bajo < alto |
| Presencia | `hay alguien en la puerta` | Según el PIR |
| Salir | `detener` | "Hasta luego." |

**Modos de la ventilación:**
- **Automático** (por defecto): la placa abre la ventana con `gas_pct ≥` umbral alto y la cierra con `gas_pct ≤` umbral bajo. La ventana no se maneja por voz.
- **Manual:** la ventana se abre y se cierra solo por voz; con alarma de gas no se puede cerrar. Si las alarmas se repiten (3 en 24 h), la Nube vuelve a automático.

## 5. Probar sin AWS (firmware en `*_local_test`)

Carga el firmware de prueba y escribe los `delta` en el monitor serie, una línea por orden:

```bash
pio run -e vent_local_test -t upload -t monitor
```

| Para… | Escribe | Qué debe pasar |
|---|---|---|
| Simular gas (solo `vent_local_test`) | `{"state":{"sim_gas_pct":45}}` | Termina el calentamiento; con 45 ≥ umbral alto: `GAS_ALARM_ON` y, en automático, la ventana se abre |
| Volver al sensor real | `{"state":{"sim_gas_pct":-1}}` | `GAS_SIMULATION active=0` |
| Modo manual | `{"state":{"mode":"manual","cmd_origin":"voice"}}` | `MODE_APPLIED mode=manual origin=voice` |
| Abrir la ventana (en manual) | `{"state":{"window":"open","cmd_origin":"voice"}}` | El servo se mueve y el reporte trae `"desired":{"window":null,"cmd_origin":null}` |
| Cambiar umbrales | `{"state":{"gas_high_pct":40,"gas_low_pct":25}}` | `THRESHOLDS_APPLIED` y se guardan en la NVS |
| Encender una luz (`lights_local_test`) | `{"state":{"light_kitchen":"on","cmd_origin":"voice"}}` | Se enciende el LED de la cocina y sale `light_changed` |

## 6. Pruebas automáticas y herramientas

Los scripts que hablan con la placa necesitan `pyserial`; el Python de PlatformIO ya lo trae (`%USERPROFILE%\.platformio\penv\Scripts\python.exe`).

**Firmware sin AWS (B02):** con el firmware `*_local_test` cargado y el monitor cerrado:

```bash
python tools/serial_check.py --board vent --port COM3 --log docs/evidencias_p4/B02/B02_vent_ESP32.log
```

```bash
python tools/serial_check.py --board lights --port COM4 --log docs/evidencias_p4/B02/B02_lights_ESP32.log
```

Agrega `--skip-heartbeat` para no esperar los 60 s del último caso.

**Grabar el log de una placa sin reiniciarla:**

```bash
python tools/serial_logger.py --port COM3 --out logs/A08_vent.log
```

**Medir los requisitos desde los logs** (una línea PASS/FAIL por requisito; con `--dynamo`, la integridad y la latencia del almacenamiento):

```bash
python tools/analyze_log.py logs/A08_vent.log logs/A08_lights.log --dynamo smartloft-data.csv -o analisis.txt
```

**Secretos en el repositorio:**

```bash
python tools/check_secrets.py
```

**Calibración del MQ-2:** programa aparte en [tools/mq2_probe/](tools/mq2_probe/), que imprime una lectura por segundo y marca con el botón BOOT los momentos en que se acerca y se retira el humo.

## 7. Estructura del repositorio

| Ruta | Contenido |
|---|---|
| [lib/SmartObjectCore/](lib/SmartObjectCore/) | Código común a las dos placas: conexión, Shadow, reporte, log y salud |
| [src/vent/](src/vent/) | Firmware de la placa 1: gas, ventana, lógica de ventilación y NVS |
| [src/lights/](src/lights/) | Firmware de la placa 2: luces por zona y PIR |
| [include/](include/) | `config_common.h`, `config_vent.h`, `config_lights.h` (todas las constantes) y las plantillas `secrets_*.example.h` |
| [lambda/](lambda/), [alexa/](alexa/), [aws/](aws/) | Nube: Lambdas, modelo de la skill y configuración exportada |
| [tools/](tools/) | Scripts de prueba, análisis y calibración |
| [docs/](docs/) | Evidencias de la P4 y de la P3, diagramas y fotos |

Para agregar un sensor o actuador, se implementa la interfaz `DeviceComponent` y se suma el objeto al arreglo `components[]` del `main.cpp` de su placa; el código del Shadow no cambia.

## 8. Eventos del log de las placas

Cada línea tiene el formato `[t_ms|UTC] EVENTO detalle`: `t_ms` es el tiempo desde el arranque y `UTC`, la hora NTP (o `-` antes de sincronizar).

| Evento | Significado |
|---|---|
| `BOOT`, `RESET_REASON`, `LINK_CODE` | Arranque, motivo del reinicio y código de vinculación |
| `WIFI_*`, `MQTT_*`, `TIME_SYNCED` | Estado de la conexión y del reloj |
| `GET_TX`, `GET_RX` | Pedido del Shadow completo al conectarse |
| `DELTA_RX version=N` | Orden recibida; `STALE_IGNORED` descarta versiones repetidas o viejas |
| `GAS_SAMPLE`, `GAS_READY` | Lectura del MQ-2 cada 1 s y fin del calentamiento |
| `GAS_ALARM_ON`, `GAS_ALARM_OFF`, `EDGE_ACTION` | Cambios de la alarma y movimientos de la regla automática |
| `ACTUATOR_START`, `ACTUATOR_DONE` | Movimiento del servo (con su origen) y su confirmación (400 ms) |
| `MODE_APPLIED`, `THRESHOLDS_APPLIED`, `COMMAND_REJECTED` | Órdenes de modo y umbrales aplicadas, u órdenes rechazadas y por qué |
| `SETTINGS_LOADED`, `SETTINGS_SAVED` | Modo y umbrales leídos o guardados en la NVS |
| `LIGHT_APPLIED` | Luz de una zona cambiada (con su origen) |
| `PIR_READY`, `PRESENCE_DETECTED`, `PRESENCE_CLEARED` | Fin del calentamiento del PIR y cambios de presencia |
| `REPORT_TX seq event origin`, `REPORT_TX_FAILED` | Reporte publicado, o perdido por falta de conexión |
| `HEALTH` | Cada 60 s: tiempo encendido, memoria, señal WiFi, caídas y `loop()` más largo |
| `INVALID_VALUE`, `JSON_ERROR`, `UPDATE_REJECTED` | Errores |
