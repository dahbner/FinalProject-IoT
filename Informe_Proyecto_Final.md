# Proyecto Final - SmartLoft: monoambiente inteligente con AWS IoT, Alexa y reportes

**Dos productos independientes (ventilación por gas y luces por zona) configurables por WiFi sin reprogramar, controlados por voz con Alexa, con lógica en el Edge y en la Nube, histórico en DynamoDB y un dashboard con indicadores para decidir**

|  |  |
| --- | --- |
| **Universidad** | Universidad Católica Boliviana “San Pablo” |
| **Carrera** | Ingeniería de Sistemas |
| **Asignatura** | SIS-234 Internet de las Cosas / 2-2026 |
| **Fecha de entrega** | 10 de diciembre de 2026 |
| **Repositorio** | [https://github.com/dahbner/FinalProject-IoT](https://github.com/dahbner/FinalProject-IoT) |
| **Grupo** | 1 |
| **Integrantes** | Ricardo Andres Andrade Vargas · Dabner Eliezer Orozco Veizaga |

> Este proyecto parte de la Práctica 4. Su informe se conserva sin cambios en [Informe_P4.md](Informe_P4.md) y el de la Práctica 3 en [Informe.md](Informe.md). Las evidencias de la P4 están en [docs/evidencias_p4/](docs/evidencias_p4/) y las del proyecto final en [docs/evidencias_pf/](docs/evidencias_pf/).

## Resumen ejecutivo

SmartLoft pasa de la Práctica 4 a dos productos que se vinculan por separado con Alexa: la ventilación por gas (placa 1) y las luces por zona con sensor de presencia (placa 2). Cada placa se conecta al WiFi desde un portal cautivo, sin reprogramarla; las luces se renombran por voz; la alarma de gas tiene buzzer; la entrada tiene un LED de presencia; y el histórico de DynamoDB se lee, sin escribir nada, en un dashboard con indicadores para decidir.

| Requisito | Declarado | Medido | Veredicto |
|---|---|---|---|
| Portal WiFi (RF16, RNF-PF2) | ≤ 120 s | 46.3 a 116.7 s (n = 10) | PASS |
| Renombrar luces por voz (F1) | Todas las frases y reglas | 9 casos; el nombre sobrevive a un reinicio | PASS |
| Productos separados (F2) | Respuesta correcta en cada combinación | 15/15 | PASS |
| Buzzer y LED de presencia (RNF-PF5) | ≤ 100 ms; buzzer nunca en `manual` | Máximo 22 ms y 1 ms; 0 en `manual` | PASS |
| C1 (O4) | ≤ 5000 ms | 476 a 4249 ms (n = 10) | PASS |
| Estabilidad (RNF-PF1) | ≥ 30 min, 0 reinicios | 30.7 y 30.9 min con las dos placas, 0 reinicios, 0 reportes fallidos | PASS |
| Orden pendiente al reconectar | Se aplica sola | 795 y 786 ms después de reconectar | PASS |
| Pruebas unitarias | 100 % | 135/135 | PASS |
| Actualidad de los reportes (RNF-PF3) | ≤ 120 s | No verificado: no se corrió la exportación con los datos del periodo de estabilidad antes de la entrega | No verificado |
| Gas sin Internet (RNF-PF6) | Hueco < 3 s | 4013 ms con hora válida; 14 243 ms al arrancar sin NTP (en la P4, 10 809 ms) | FAIL |

Las pruebas encontraron siete defectos, todos corregidos (§4.11). Quedan abiertos dos resultados negativos: sin Internet el gas queda hasta 4 s sin muestrear (objetivo < 3 s, §4.10), y una caída de MQTT con Internet lo dejó 18.5 s sin muestrear (§4.4).

---
## Contenido

1. [Caso de uso y requerimientos](#1-caso-de-uso-y-requerimientos)
   - [1.1 Caso de uso](#11-caso-de-uso) · [1.2 Cambios respecto a la P4](#12-cambios-respecto-a-la-práctica-4) · [1.3 Requerimientos funcionales](#13-requerimientos-funcionales) · [1.4 Requerimientos no funcionales](#14-requerimientos-no-funcionales)
2. [Análisis y diseño](#2-análisis-y-diseño)
   - [2.1 Arquitectura](#21-arquitectura-del-sistema) · [2.2 Circuito](#22-diagrama-de-circuito) · [2.3 Arranque y red](#23-diagrama-de-estados-de-arranque-y-red) · [2.4 Indicadores luminosos y sonoros](#24-indicadores-luminosos-y-sonoros) · [2.5 Shadow](#25-cambios-en-los-documentos-shadow) · [2.6 Productos separados y skill](#26-productos-separados-y-skill-de-alexa) · [2.7 Diseño de reportes](#27-diseño-de-reportes)
3. [Desarrollo e implementación](#3-desarrollo-e-implementación)
   - [3.1 Portal WiFi](#31-portal-wifi-con-wifimanager) · [3.2 Conexión MQTT sin bloqueos largos](#32-conexión-mqtt-sin-bloqueos-largos-d-08) · [3.3 Buzzer](#33-buzzer-de-alarma) · [3.4 Nombres de las luces](#34-nombres-de-las-luces) · [3.5 LED de presencia](#35-led-de-presencia) · [3.6 Reportes](#36-implementación-de-los-reportes) · [3.7 Nube y skill](#37-nube-y-skill) · [3.8 Credenciales y secretos](#38-credenciales-y-secretos) · [3.9 Compilación y carga](#39-compilación-y-carga)
4. [Pruebas y validaciones](#4-pruebas-y-validaciones)
5. [Resultados](#5-resultados)
6. [Observaciones de la revisión de la P4 (RF19)](#6-observaciones-de-la-revisión-de-la-p4-rf19)
7. [Conclusiones](#7-conclusiones)
8. [Recomendaciones](#8-recomendaciones)
- [Anexo A. Diseño completo actualizado](#anexo-a-diseño-completo-actualizado-p4-42--proyecto-final)
9. [Anexos](#9-anexos)

---
## 1. Caso de uso y requerimientos

### 1.1 Caso de uso

SmartLoft es la maqueta de un monoambiente con dos objetos inteligentes que ahora se tratan como **productos separados**, como si el grupo fuera un proveedor que los vende por separado:

- **Ventilación (placa 1, `smartloft-739264-vent`).** Un MQ-2 mide gas y humo en la cocina. En modo `auto`, si el índice supera `gas_high_pct`, un servo abre la ventana y un buzzer suena como alarma (2 s sonando y 2 s en silencio) mientras el LED de gas parpadea con él; al bajar de `gas_low_pct` la ventana se cierra, el buzzer se calla y el LED se apaga. En modo `manual` el buzzer y el LED de gas no se activan. La regla funciona en la placa, aun sin Internet.
- **Iluminación (placa 2, `smartloft-739264-lights`).** Cinco luces por zona (cocina, habitación, sala, baño y escritorio), con nombres que el usuario cambia por voz, y un PIR en la entrada que enciende un LED de presencia.

Una casa puede tener uno de los dos productos o ambos. Alexa es la única aplicación que los controla. Cada placa se conecta a la red del usuario desde un portal WiFi, sin reprogramarla.

### 1.2 Cambios respecto a la Práctica 4

| Pedido | Qué cambió | Dónde |
|---|---|---|
| F1: renombrar las luces por voz | La identidad de cada luz (clave del Shadow, pin, atributo de DynamoDB) no cambia; su nombre es un dato que se guarda en la NVS de la placa y se reporta en `light_names` | §3.4 |
| F2: productos separados | Vinculación de la casa y de cada producto por separado; mensaje propio si se pide algo de un producto no vinculado | §2.6 |
| F3: portal WiFi (RF16) | `tzapu/WiFiManager@2.0.17`; las credenciales del WiFi ya no están en el firmware | §3.1 |
| F4: buzzer de alarma | Módulo buzzer en la placa 1: durante la alarma de gas en `auto` suena 2 s y calla 2 s, y el LED de gas parpadea con el mismo ritmo | §3.3 |
| F5: hardware nuevo | Pines de las luces según el cableado de la maqueta (`light_dining` → `light_desk`), luces amarillas y LED blanco de estado en la placa 1 | §2.2 |
| F6: LED de presencia | LED de la puerta (GPIO32) de la placa 2, encendido mientras el PIR detecta a alguien | §3.5 |
| RF17, RF18: reportes implementados | Exportación de DynamoDB y dashboard HTML con filtros por *Thing* y fechas | §2.7, §3.6 |
| RF19: observaciones de la P4 | Tabla con la acción y la evidencia de cada una | §6 |

### 1.3 Requerimientos funcionales

RF1–RF14 son los de la P4 ([Informe_P4 §1.4](Informe_P4.md#14-requerimientos-funcionales)), ahora con las zonas nuevas y la vinculación por producto. RF15 (mockups) queda reemplazado por RF17.

| ID | Requisito | Criterio observable |
|---|---|---|
| RF16 | WiFi parametrizable con portal cautivo | Sin red guardada, o si no logra conectarse, la placa abre el AP `smartloft-739264-<placa>` con contraseña; las credenciales guardadas sobreviven a un reinicio; el portal se reabre manteniendo BOOT 3 s o tras 120 s sin la red guardada, sin reprogramar |
| RF17 | Reportes implementados con datos reales | [reports/dashboard.html](reports/dashboard.html) lee los ítems de `smartloft-data`, con filtros por *Thing* y por rango de fechas y ocho indicadores ligados a una decisión (§2.7) |
| RF18 | Flujo DynamoDB → reportes documentado y con frecuencia declarada | Exportación de solo lectura a `reports/data/data.js`; la página se recarga cada 60 s; actualidad declarada ≤ 120 s (§3.6) |
| RF19 | Observaciones de la revisión de la P4 | Una fila por observación con su acción y su evidencia (§6) |

Los dos pedidos del docente que cambian la skill:

| ID | Requisito | Criterio observable |
|---|---|---|
| F1 | Renombrar las luces por voz | "Cambia el nombre de la luz de la sala" → Alexa pide el nombre → "el nuevo nombre es salón" → la placa confirma en `reported.light_names` y Alexa responde "la luz de sala ahora se llama salón". Desde ahí "prende el salón" enciende `light_living`. Un nombre inválido (largo, caracteres, "todas") o repetido se rechaza con su explicación y sin escribir el Shadow |
| F2 | Productos separados | "Vincula mi casa con el código 739264" registra solo la casa; "vincula la iluminación" y "vincula la ventilación" agregan cada producto, y solo si su *Thing* existe. Un intent de un producto no vinculado responde "No tienes un dispositivo de … vinculado" sin tocar el Shadow. Se verifica en las cuatro combinaciones: nada, solo ventilación, solo iluminación y ambos |

### 1.4 Requerimientos no funcionales

RNF1–RNF12 son los de la P4 ([Informe_P4 §1.5](Informe_P4.md#15-requerimientos-no-funcionales)). Se agregan:

| ID | Atributo | Valor declarado | Cómo se mide | Prueba |
|---|---|---|---|---|
| RNF-PF1 | Estabilidad del sistema completo | ≥ 30 min continuos con 0 reinicios, integridad ≥ 99 % por `seq` y latencia de almacenamiento ≤ 5 s; el periodo se ve en el dashboard | `analyze_log.py` con `--dynamo` | PF-A07 |
| RNF-PF2 | Configuración de red | Configuración con el portal ≤ 120 s; con contraseña incorrecta el portal sigue abierto; E1 actúa con el portal abierto | Log (`WIFI_PORTAL_OPEN` → `WIFI_CONNECTED`) y cronómetro | PF-A01 |
| RNF-PF3 | Actualidad de los reportes | ≤ 120 s desde que el ítem se guarda (`storedTs`) hasta que aparece en el dashboard | Reloj de la PC contra `storedTs` | PF-A08 |
| RNF-PF4 | Costo ampliado | La exportación y el dashboard suman a B04 sin salir de la capa gratuita | Lecturas de DynamoDB de la exportación | PF-B03 |
| RNF-PF5 | Indicadores en el Edge | Alarma → buzzer y PIR → LED de presencia en ≤ 100 ms; el buzzer nunca suena en `manual` | `millis()` de la placa | PF-A02, PF-A03 |
| RNF-PF6 | Muestreo del gas sin Internet | Hueco máximo entre `GAS_SAMPLE` < 3 s mientras fallan los intentos de MQTT (en la P4: 10.8 s) | `millis()` de la placa 1 | PF-A10 |

---
## 2. Análisis y diseño

Los diagramas y especificaciones completos de la P4 (bloques, clases, secuencias, lógica de control, Shadow, DynamoDB, reglas SQL y skill), actualizados al proyecto final, están en el [Anexo A](#anexo-a-diseño-completo-actualizado-p4-42--proyecto-final). Esta sección describe solo lo nuevo.

### 2.1 Arquitectura del sistema

```text
Usuario → Alexa → Lambda de la skill → smartloft-user-thing (casa y productos vinculados)
                                     → Shadow -vent   ⇄ Placa 1 (MQTT/TLS) → MQ-2, servo, buzzer
                                     → Shadow -lights ⇄ Placa 2 (MQTT/TLS) → 5 luces, PIR, LED de presencia
Shadows → reglas de AWS IoT → Lambda de datos   → smartloft-data → exportación → reports/dashboard.html
                            → Lambda de control → Shadow -vent (C1: vuelve a automático)
Celular del usuario → AP de la placa (portal WiFi) → red de la casa
```

**Figura 2.1.** Arquitectura del proyecto final. Rojo: voz; verde: almacenamiento; naranja: C1; azul: reportes, que solo leen.

![Arquitectura del proyecto final](docs/img/arquitectura_pf.svg)

Respecto a la P4 cambian tres cosas: la tabla `smartloft-user-thing` guarda la casa y cada producto por separado (F2), el Shadow de las luces lleva sus nombres (F1), y aparece el camino de los reportes, que lee DynamoDB con un rol que no puede escribir ni en la tabla ni en los Shadows.

### 2.2 Diagrama de circuito

Esquemáticos: [placa 1](docs/img/esquematico_vent.svg) y [placa 2](docs/img/esquematico_lights.svg). Los pines son los de [config_vent.h](include/config_vent.h) y [config_lights.h](include/config_lights.h).

![Placa 1](docs/img/esquematico_vent.svg)

![Placa 2](docs/img/esquematico_lights.svg)

| Placa | Pin | Conexión | Cambio respecto a la P4 |
|---|---|---|---|
| 1 | D34 | MQ-2 AO por el divisor 10 kΩ / 15 kΩ y el filtro de 100 nF | — |
| 1 | D13 | Servo SG90 (señal) | — |
| 1 | D32 | LED de gas → 220 Ω → GND | — |
| 1 | D25 | Buzzer, entrada I/O (suena con LOW) | Antes reservado |
| 1 | D33 | VCC del buzzer, en HIGH fijo | Nuevo |
| 1 | D26 | LED blanco de estado → 220 Ω → GND | Nuevo |
| 2 | GPIO23 / 22 / 21 / 19 / 18 | Luces de cocina / habitación / sala / baño / escritorio | Cocina, habitación y escritorio cambiaron de pin; el comedor desapareció |
| 2 | GPIO26 | PIR AM312 OUT | — |
| 2 | GPIO32 | LED de presencia (en la puerta) → 220 Ω → GND | Antes era el LED de estado |
| 2 | GPIO33 | LED de estado (opcional) → 220 Ω → GND | Sin cablear en la maqueta |

**Buzzer.** Es un módulo activo de 3 pines que suena con LOW. Con su VCC a 5 V, un HIGH de 3.3 V en la entrada no alcanzaba para silenciarlo: sonaba apenas tenía energía. El pin 3V3 de la placa 1 queda tapado por la protoboard, así que el VCC del módulo sale de D33, que el firmware pone en HIGH al arrancar con la máxima capacidad de corriente (`GPIO_DRIVE_CAP_3`). El orden importa: primero se deja la entrada en el nivel de silencio y después se le da energía, para que el módulo nunca vea un nivel que lo haga sonar ([AlarmBuzzer.cpp](src/vent/AlarmBuzzer.cpp)). Por el mismo motivo, el LED de estado de la placa 1 quedó en D26 y no en D33, como decía el plan inicial.

**Corriente de las luces.** Las luces pasaron a LEDs amarillos: I ≈ (3.3 − 2.1) V / 220 Ω ≈ 5.5 mA con la Vf típica de 2.0 a 2.2 V, dentro de lo que entrega un GPIO.

La corriente no se midió: no se contó con un multímetro. Los valores son calculados con la Vf típica de cada color, y quedan entre 1 y 7 mA por LED, lejos de los 40 mA máximos de un GPIO del ESP32.


**Maqueta.** Planta del monoambiente, las cinco luces amarillas encendidas por zona y la ventana que mueve el servo de la placa 1:

| Planta | Luces encendidas | Luces de noche | Ventana del servo |
|---|---|---|---|
| ![Planta de la maqueta](docs/img/pf_maqueta_planta.jpg) | ![Luces de la maqueta encendidas](docs/img/pf_maqueta_luces.jpg) | ![Luces de la maqueta de noche](docs/img/pf_maqueta_luces_noche.jpg) | ![Ventana de la maqueta](docs/img/pf_ventana.jpg) |

### 2.3 Diagrama de estados de arranque y red

Las dos placas usan la misma clase de conexión ([WifiConnection](lib/SmartObjectCore/WifiConnection.cpp)) y el mismo cliente del Shadow ([ShadowClient](lib/SmartObjectCore/ShadowClient.cpp)). La lógica del Edge (E1–E3, buzzer, LEDs) corre en todos los estados, porque el bucle nunca espera a la red.

```mermaid
stateDiagram-v2
    [*] --> Arranque
    Arranque --> RedGuardada: hay red guardada
    Arranque --> Portal: sin red guardada
    RedGuardada --> WiFiConectado: conecta (≤ 10 s)
    RedGuardada --> Portal: no conecta
    Portal --> WiFiConectado: credenciales correctas
    Portal --> Portal: contraseña incorrecta
    Portal --> SinWiFi: 180 s sin guardar
    Portal --> WiFiConectado: vuelve la red guardada
    SinWiFi --> WiFiConectado: reintento cada 10 s
    SinWiFi --> Portal: 120 s sin la red guardada
    WiFiConectado --> SinWiFi: se pierde la red
    WiFiConectado --> Portal: BOOT 3 s

    state WiFiConectado {
        [*] --> ResolverDNS: sin IP guardada
        [*] --> ConectarTLS: IP guardada
        ResolverDNS --> ConectarTLS: IP obtenida
        ResolverDNS --> Espera: falla
        ConectarTLS --> EnLinea: TLS y MQTT CONNECT
        ConectarTLS --> Espera: falla
        Espera --> ConectarTLS: 5, 10, 20 y 30 s
        Espera --> ResolverDNS: sin IP, o 5 fallos seguidos con la IP
        EnLinea --> Espera: se pierde MQTT
    }
```

| Transición | Línea del log | Constante |
|---|---|---|
| Se abre el portal | `WIFI_PORTAL_OPEN ap=… reason=no_saved_network\|connect_failed\|network_unavailable\|button` | `portal::TIMEOUT_S = 180`, `portal::BUTTON_HOLD_MS = 3000`, `portal::REOPEN_AFTER_DISCONNECT_MS = 120000` |
| Se envía el formulario | `WIFI_CREDENTIALS_SUBMITTED`, luego `WIFI_CREDENTIALS_SAVED ssid=…` o `WIFI_CREDENTIALS_FAILED` | `portal::CONNECT_TIMEOUT_S = 10` |
| Se cierra el portal | `WIFI_PORTAL_CLOSED reason=connected\|timeout` | — |
| Reintento a la red guardada | `WIFI_CONNECTING ssid=…` | `network::WIFI_RETRY_INTERVAL_MS = 10000` |
| DNS del endpoint | `MQTT_DNS`, `MQTT_DNS_OK dns_ms=…` | `network::DNS_REFRESH_AFTER_FAILURES = 5` |
| Intento de MQTT | `MQTT_TIMING tls_ms=… mqtt_ms=… blocked_ms=…` o `MQTT_CONNECT_FAILED stage=dns\|tls\|mqtt … next_retry_ms=…` | `network::MQTT_RETRY_INTERVAL_MS = 5000`, `network::MQTT_RETRY_MAX_INTERVAL_MS = 30000`, `network::TLS_CONNECT_TIMEOUT_S = 3` |

Las constantes están en [config_common.h](include/config_common.h).

**Por qué el portal se cierra solo cuando vuelve la red guardada.** Si el portal se abrió porque la red desapareció (por ejemplo, el router se reinició), no tiene sentido obligar al usuario a configurarla de nuevo cuando vuelve. En cambio, si se abrió con el botón, el usuario quiere cambiar de red, y el portal sigue abierto hasta que guarde o pasen 180 s.

### 2.4 Indicadores luminosos y sonoros

| Indicador | Placa | Estado | Patrón |
|---|---|---|---|
| LED de estado (blanco) | 1 (D26) y 2 (GPIO33, opcional) | Portal abierto | Destello de 100 ms cada 1 s (tiene prioridad) |
| | | Sin WiFi | Parpadeo de 200 ms |
| | | WiFi sin MQTT | Parpadeo de 1000 ms |
| | | En línea | Fijo |
| LED de gas | 1 (D32) | Alarma de gas en `auto` | Parpadea con el buzzer: 2 s encendido, 2 s apagado |
| | | Aire normal, sensor calentando o modo `manual` | Apagado |
| Buzzer | 1 (D25) | Alarma de gas en `auto` | 2 s sonando, 2 s en silencio |
| LED de presencia | 2 (GPIO32, en la puerta) | El PIR detecta a alguien (`presence = true`) | Encendido fijo; se apaga 10 s después del último movimiento. Nunca parpadea |

El patrón del portal es un destello corto para distinguirlo de los otros dos parpadeos aun a la distancia. En la placa 2, el LED de la puerta (GPIO32), que antes mostraba la conexión con parpadeos, pasó a ser el LED de presencia, porque en la entrada es más útil ver que el PIR detectó a alguien. La lógica del LED de estado no cambió: en la placa 2 pasó a GPIO33, que no está cableado en la maqueta; basta conectar un LED con su resistencia de 220 Ω para volver a ver la conexión. Mientras tanto, la conexión de la placa 2 se ve en el log (`WIFI_*`, `MQTT_*`) y Alexa avisa cuando la casa está desconectada.

### 2.5 Cambios en los documentos Shadow

| Shadow | Clave | Antes (P4) | Ahora |
|---|---|---|---|
| `-lights` | `light_dining` | Luz del comedor (GPIO23) | Ya no existe |
| `-lights` | `light_desk` | — | Luz del escritorio (GPIO18), `"on"`/`"off"` |
| `-lights` | `light_names` | — | En `desired` y `reported`: `{"light_kitchen": "cocina", "light_bedroom": "habitación", "light_living": "sala", "light_bathroom": "baño", "light_desk": "escritorio"}` |
| `-lights` | `event` | — | Nuevo valor `light_names_changed` |
| `-vent` | `buzzer` | — | Solo en `reported`, `"on"`/`"off"` |

Las claves de las luces son semánticas y fijas: renombrar "sala" a "salón" cambia `light_names.light_living`, pero la luz sigue siendo `light_living` en el Shadow, en DynamoDB y en los reportes.

### 2.6 Productos separados y skill de Alexa

**Vinculación por producto (F2).** Primero se registra la casa y después cada producto que el usuario tenga:

| Frase | Intent | Qué hace la skill |
|---|---|---|
| "vincula mi casa con el código 739264" | `LinkThing` | Comprueba que exista al menos un *Thing* `smartloft-739264-*` (`DescribeThing`) y guarda el ítem `home`. Si el usuario ya tenía otra casa, desvincula los productos de esa casa |
| "vincula la iluminación" / "vincula la ventilación" | `LinkProduct` | Exige la casa registrada; comprueba que exista `smartloft-<código>-lights` o `-vent` y guarda el ítem del producto. Si la casa no tiene ese producto, lo dice y no guarda nada |
| "desvincula la iluminación" | `UnlinkProduct` | Borra solo ese producto |
| "desvincula mi casa" | `UnlinkThing` | Borra la casa y todos sus productos |
| "qué dispositivos tengo" | `ListDevices` | Lista los productos vinculados |

La tabla queda con un ítem `home` (el código) y un ítem por producto vinculado, con su `thingName` ([aws/dynamodb-tables.md](aws/dynamodb-tables.md)). Cada intent sabe a qué producto pertenece: las luces, sus nombres y la presencia, a la iluminación; la ventana, el gas, el modo y los umbrales, a la ventilación. Antes de leer o escribir un Shadow, la skill revisa la vinculación:

| Situación | Respuesta |
|---|---|
| Sin casa registrada | "Todavía no tienes una casa vinculada. Di: vincula mi casa con el código…" |
| Casa registrada, producto no vinculado | "No tienes un dispositivo de iluminación vinculado, así que no puedo manejar las luces. Si lo tienes, di: vincula la iluminación." (y lo equivalente con la ventilación) |
| Producto vinculado | El intent se atiende como en la P4 |

Las pruebas unitarias recorren las cuatro combinaciones (nada vinculado, solo ventilación, solo iluminación y ambos), más el caso de la casa registrada sin productos, con nueve intents de los dos productos ([test_skill_lambda.py](lambda/tests/test_skill_lambda.py), clase `ProductCombinationTests`). C1 no cambia: solo actúa sobre la ventilación.

**Renombrar luces (F1).** El nombre libre necesita el tipo `AMAZON.SearchQuery`, y Alexa no permite combinarlo con otro slot en la misma frase. Por eso el renombre tiene dos turnos:

1. "Cambia el nombre de la luz de la sala" (`RenameLight`, slot `zone`): la skill resuelve la luz, la guarda en los atributos de la sesión y pregunta el nombre.
2. "El nuevo nombre es salón" (`SetLightName`, slot `newName` de tipo `AMAZON.SearchQuery`): la skill valida el nombre con las mismas reglas de la placa (§3.4), revisa que no lo tenga otra luz y escribe solo ese nombre: `{"light_names": {"light_living": "salón"}, "cmd_origin": "voice"}`. Después espera, como con las luces, a que la placa lo confirme en `reported.light_names`.

"Vuelve a los nombres de fábrica" (`ResetLightNames`) escribe los cinco nombres por defecto.

**Cómo se reconoce "prende el salón".** El slot `zone` es de un tipo propio (`ZoneType`) con los nombres por defecto y sus sinónimos. Alexa también entrega en ese slot palabras que no están en la lista, así que "salón" llega como valor dicho. La skill lee los nombres vigentes del Shadow y resuelve en este orden:

1. "todas", "todas las luces" o "toda la casa": las cinco luces.
2. Un nombre vigente de `reported.light_names`, comparado sin mayúsculas ni tildes, igual que en la placa.
3. Un nombre por defecto o sinónimo (por ejemplo "dormitorio"), solo si esa luz conserva su nombre por defecto. Una luz renombrada ya no responde a su nombre anterior ni a sus sinónimos: si la sala pasó a llamarse "carlos", "prende la sala" responde con la lista de nombres.

Si no encuentra la luz, responde con los nombres vigentes: "No reconocí esa luz. Tus luces se llaman cocina, habitación, salón, baño y escritorio, o puedes decir todas." Las respuestas sobre el estado de las luces también usan los nombres vigentes. Las frases de esta sección se prueban en el simulador en PF-A04.

### 2.7 Diseño de reportes

**Por qué una página propia y no QuickSight ni Grafana.** QuickSight cobra por usuario y por sesión desde el primer lector y necesita un dataset intermedio (S3 o Athena); Grafana necesita un servidor o una cuenta en la nube y credenciales de AWS guardadas en ese servicio. La página propia ([reports/dashboard.html](reports/dashboard.html)) no tiene costo de alojamiento, no guarda claves en el navegador, se abre con doble clic (`file://`) y reutiliza los mockups de la P4. Los datos le llegan por [tools/export_dynamo.py](tools/export_dynamo.py), que solo hace `Query` sobre `smartloft-data`. El costo de esta decisión: la actualidad depende de que la exportación esté corriendo (`--watch 60`), por eso RNF-PF3 admite hasta 120 s.

Los mockups de la P4 ([docs/mockups/](docs/mockups/)) pasaron a un dashboard implementado. Cada indicador responde una pregunta y apoya una decisión:

| Indicador | Pregunta | Decisión que apoya | Cómo se calcula con los ítems de `smartloft-data` |
|---|---|---|---|
| Alarmas de gas por día y pico | ¿Hay una fuga recurrente? ¿Los umbrales están bien? | Revisar la instalación si se repiten o el pico pasa del 60 %; subir `gas_high_pct` si hay muchas alarmas cortas apenas sobre el umbral | Conteo de `gas_alarm_on` por día local y `max(gasPct)` del día |
| Últimas alarmas | ¿Cuánto duró cada una y quién abrió la ventana? | Ver si el modo `manual` deja alarmas sin ventilar | `gas_alarm_on` emparejado con el siguiente `gas_alarm_off` del mismo *Thing*; `origin` del primer `window_changed` a `open` entre los dos |
| Tiempo con la ventana abierta | ¿Cuánto se ventiló? | Contrastar con las alarmas | Suma de los intervalos con `window = open` |
| Tiempo en modo manual | ¿Cuánto tiempo estuvo desactivada la regla automática? | Si es alto, revisar por qué el usuario apaga el automático | Suma de los intervalos con `mode = manual` y su porcentaje del tiempo con datos |
| Intervenciones de la Nube (C1) | ¿Cuántas veces tuvo que intervenir la Nube? | Si son frecuentes, dejar la ventilación en `auto` | `mode_changed` con `origin = cloud` |
| Tiempo encendido por luz, con su nombre vigente | ¿Qué luces se quedan encendidas? | Apagar por voz las que acumulan horas | Suma de los intervalos con la luz en `on`; nombre de `lightNames` vigente al final del rango |
| Presencias por hora del día | ¿Cuándo se usa la entrada? | Cruzar con las luces encendidas sin presencia | `presence_detected` por hora local |
| Eventos por origen | ¿Quién cambia el estado: el usuario, la placa o la Nube? | Ver cuánto se usa la voz frente a la automatización | Conteo de eventos por `origin` (`voice`, `edge`, `cloud`, `boot`) |
| Última conexión por placa (O8) | ¿Alguna placa dejó de reportar? | Revisar la placa antes de confiar en sus datos | `max(storedTs)` por *Thing*; «sin conexión» si pasaron más de 150 s (2.5 heartbeats) antes de la exportación |

**Tiempo en un estado.** Cada reporte trae el estado completo de su placa, así que el estado de un ítem vale hasta el siguiente ítem del mismo *Thing*. Si entre dos ítems pasan más de 150 s, la placa no estaba reportando y el estado no se extiende a ese hueco: el tiempo sin datos no se cuenta como tiempo en ningún estado.

**Filtros.** *Thing* (una placa o las dos) y rango de fechas, con atajos de última hora, 24 h, 7 días y todo el periodo exportado. Con un solo producto vinculado, las tarjetas del otro muestran que no está en el filtro. Los filtros quedan en la URL, así que la recarga automática los conserva.

---
## 3. Desarrollo e implementación

### 3.1 Portal WiFi con WiFiManager

- **Librería.** `tzapu/WiFiManager@2.0.17`, fijada en [platformio.ini](platformio.ini). La clase propia de la P4 se llamaba `WifiManager` y chocaba con el header de la librería en sistemas de archivos que no distinguen mayúsculas, así que primero se renombró a `WifiConnection`, en un commit aparte (`0346685`).
- **No bloqueante.** `setConfigPortalBlocking(false)` y `process()` en cada vuelta del bucle; con el portal abierto, E1, el buzzer y los LEDs siguen funcionando. El único bloqueo es el intento de conexión al enviar el formulario, limitado a `portal::CONNECT_TIMEOUT_S = 10` s, por debajo del watchdog de 30 s. En PF-A01 ese bloqueo midió entre 5.6 y 12 s: los 10 s más el cierre del portal, que en WiFiManager tiene un `delay(1000)`.
- **Red perdida.** Si la red guardada se cae, la placa la reintenta cada 10 s (`WiFi.reconnect()`) durante 120 s y recién entonces abre el portal. Mientras el portal está abierto WiFiManager apaga la estación, así que la red guardada no se prueba hasta que el portal se cierra por tiempo (180 s sin uso); en ese momento recibe otros 120 s de reintentos antes de que el portal vuelva a abrirse. El enlace se evalúa con los bits de estado del núcleo y no solo con `WiFi.status()`, que puede quedar en `WL_CONNECTED` después de una caída (D-PF2, §4.6).
- **Menú reducido.** Solo "wifi", "info" y "exit": desde el portal no se puede borrar la placa ni cargar otro firmware.
- **Contraseña del AP.** `PORTAL_PASSWORD` en `secrets_*.h`, distinta por placa y fuera del repositorio. El nombre del AP es `smartloft-<LINK_CODE>-vent` o `-lights`, igual al *Thing*.
- **Contraseña incorrecta.** WiFiManager solo llama al callback de guardado si la red aceptó la contraseña. Para que el rechazo quede en el log, un callback previo marca el envío (`WIFI_CREDENTIALS_SUBMITTED`) y, si después de `process()` la placa no está conectada, se registra `WIFI_CREDENTIALS_FAILED`.

```cpp
if (portalActive_) {
  portal_.process();  // Tries a sent network synchronously, within this call.
  if (credentialsSubmitted_) {
    credentialsSubmitted_ = false;
    if (WiFi.status() != WL_CONNECTED) {
      // Wrong password or network out of reach: the portal stays open.
      EventLog::record("WIFI_CREDENTIALS_FAILED");
    }
  }
}
```

Archivos: [WifiConnection.h](lib/SmartObjectCore/WifiConnection.h), [WifiConnection.cpp](lib/SmartObjectCore/WifiConnection.cpp), [StatusLed.cpp](lib/SmartObjectCore/StatusLed.cpp) y el espacio de nombres `portal` de [config_common.h](include/config_common.h).

### 3.2 Conexión MQTT sin bloqueos largos (D-08)

En la P4, PubSubClient conectaba de forma sincrónica: sin Internet, cada intento bloqueaba el bucle unos 7 s y el gas quedó hasta 10.8 s sin muestrear (A09). Se recomendó corregirlo desde la P3. Los cambios ([ShadowClient.cpp](lib/SmartObjectCore/ShadowClient.cpp)):

1. **El DNS es una llamada aparte y su resultado se guarda.** La IP del endpoint se resuelve una vez y se reutiliza; la conexión TLS se hace contra esa IP, enviando igual el nombre del endpoint para SNI. Tras 5 fallos seguidos con la IP guardada se vuelve a resolver, por si cambió.
2. **Límite de TCP de 3 s** (antes 8 s). Con Internet, la conexión con AWS toma mucho menos.
3. **Espera creciente entre intentos:** 5, 10, 20 y luego 30 s. Vuelve a 5 s al conectar, y el primer intento después de recuperar el WiFi sale de inmediato.
4. **Tiempo de cada etapa en el log** (`dns_ms`, `tls_ms`, `mqtt_ms`, `blocked_ms`), que es lo que se mide en PF-A10.

La llamada más larga posible queda en 21 s (TCP 3 + TLS 8 + MQTT 10); el DNS va solo, con el límite de 14 s de lwIP. Las dos quedan por debajo del watchdog de 30 s.

**Limitación.** Si la placa arranca sin Internet, todavía no tiene la IP guardada y cada intento espera la respuesta del DNS. La solución completa es mover la conexión a una tarea de FreeRTOS (§8).

**Resultado (PF-A10, §4.10).** Sin Internet, cada intento de TLS se cortó a los 3012 ms (antes, unos 7 s) y el hueco máximo entre muestras de gas bajó de 10 809 ms a 4013 ms: el segundo de muestreo más el corte de 3 s. Mejoró 2.7 veces, pero no llega al objetivo de < 3 s.

### 3.3 Buzzer de alarma

[AlarmBuzzer](src/vent/AlarmBuzzer.cpp) es un `DeviceComponent` más de la placa 1. No decide nada por su cuenta: pregunta a `VentilationController` si debe sonar.

```cpp
bool buzzerShouldSound() const { return gasAlarm_ && settings_.mode == VentMode::kAuto; }
```

| Situación | Buzzer | Por qué |
|---|---|---|
| `auto` y alarma de gas | Suena | `gasAlarm_` y `auto` |
| `auto` y la alarma se apaga (≤ `gas_low_pct`) | Se calla | Ya no hay alarma |
| `manual`, con o sin alarma | No suena nunca | El usuario tomó el control |
| De `auto` a `manual` con la alarma activa | Se calla | Deja de ser `auto` |
| De `manual` a `auto` con la alarma activa (voz o C1) | Empieza a sonar | La condición vuelve a cumplirse |
| Calentamiento del sensor (E2) | No suena | No hay alarma durante el calentamiento |
| Sin Internet | Funciona igual | Es lógica del Edge |

El patrón es de alarma: `buzzer::ON_MS = 2000` y `buzzer::OFF_MS = 2000` ([config_vent.h](include/config_vent.h)), con `millis()` y sin `delay()`. Un pitido de 2 s con pausas de 2 s se reconoce como alarma y no como un aviso corto. El estado se reporta como `buzzer: "on"/"off"`, y los cambios quedan en el log como `BUZZER_ON` y `BUZZER_OFF`.

**LED de gas sincronizado.** Mientras el buzzer está activo, [GasIndicatorLed](src/vent/GasIndicatorLed.cpp) no lleva un reloj propio: copia la fase del buzzer (`AlarmBuzzer::isSounding()`), así la luz y el sonido empiezan y terminan juntos. Por eso el buzzer va antes que el LED en la lista de componentes de [main.cpp](src/vent/main.cpp). En `manual` el buzzer no suena y el LED tampoco se enciende: los dos indican la alarma que actúa en `auto`, y en `manual` el usuario tomó el control de la ventana. Como el LED solo copia al buzzer, ya no tiene constantes propias (en la P4 se encendía con cualquier alarma y parpadeaba durante el calentamiento).

### 3.4 Nombres de las luces

- **Validación en la placa** ([LightNames.cpp](src/lights/LightNames.cpp)), además de la que haga la skill: de 2 a 20 caracteres; letras (incluidas á, é, í, ó, ú, ü, ñ), dígitos, espacio y guion; no puede ser "todas"; único dentro del *Thing*, comparado sin mayúsculas ni tildes (la ñ se conserva). Los espacios sobrantes se recortan. Las constantes están en `config::light_names` de [config_lights.h](include/config_lights.h).
- **Atómico.** Si un nombre del documento no es válido, no se aplica ninguno: `COMMAND_REJECTED reason=… key=light_names light=…`. En los dos casos la clave `light_names` se borra de `desired`.
- **Persistencia.** [LightNameStore](src/lights/LightNameStore.cpp) guarda los nombres en la NVS, y solo escribe si cambiaron, como los umbrales de la P4 (E3). Al arrancar: `LIGHT_NAMES_LOADED stored=N`.
- **Reporte.** Cada reporte de la placa 2 trae los cinco nombres en `light_names`; un cambio se reporta con `event = light_names_changed` y su `origin`.

### 3.5 LED de presencia

[PresenceIndicatorLed](src/lights/PresenceIndicatorLed.cpp) sigue al estado de presencia del PIR (`PresenceSensor::isPresent()`), que ya incluye la retención de 10 s de la P4: se enciende con `presence_detected` y se apaga con `presence_cleared`. Log: `PRESENCE_LED_ON` y `PRESENCE_LED_OFF`. No es un actuador del Shadow: no se manda por voz ni se reporta aparte, porque `presence` ya está en `reported`. Usa el LED de la puerta (GPIO32), el que antes era el LED de estado de la placa 2; el LED de estado de esa placa pasó a GPIO33 (opcional, §2.4).

### 3.6 Implementación de los reportes

```text
smartloft-data ──(Query de solo lectura)──> tools/export_dynamo.py ──> reports/data/data.js ──> reports/dashboard.html
```

- **Datos.** `data.js` define `window.SMARTLOFT_DATA = {exportedAt, source, items}`, con los ítems tal como los guarda la Lambda de datos. Es un script y no un JSON para que la página también abra con doble clic (`file://`), donde el navegador bloquea `fetch()` de archivos locales. [tools/csv_to_data_js.py](tools/csv_to_data_js.py) genera el mismo archivo desde el CSV que descarga la consola de DynamoDB.
- **Página.** [dashboard.html](reports/dashboard.html), [dashboard.js](reports/dashboard.js) y [dashboard.css](reports/dashboard.css): HTML, CSS y SVG sin librerías externas ni claves; el diseño es el de los mockups de la P4. Detecta las luces por el nombre del atributo (`light*`), así que funciona con los datos viejos (`lightDining`) y los nuevos (`lightDesk`).
- **Frecuencia (RF18).** La página se recarga cada 60 s y vuelve a cargar `data.js` con un parámetro distinto en cada recarga, para no leer una copia vieja de la caché. Si la exportación tiene más de 2 minutos, el aviso de arriba se pone en rojo.

**Exportación ([tools/export_dynamo.py](tools/export_dynamo.py)).**

- **Solo lectura.** Hace una `Query` por *Thing* (`thingName = :t AND #ts BETWEEN :from AND :to`, con `#ts` porque `timestamp` es palabra reservada) y sigue las páginas con `LastEvaluatedKey`. No hace `Scan` ni escribe. Las pruebas usan una tabla falsa que falla ante cualquier llamada que no sea `Query` ([test_export_dynamo.py](lambda/tests/test_export_dynamo.py)).
- **Filtros.** Por defecto exporta los dos productos de la casa 739264 en los últimos 7 días; `--from` y `--to` toman días locales de Bolivia (UTC-4) y `--thing` elige *Things* sueltos.
- **Tipos.** Convierte los `Decimal` de DynamoDB a enteros o decimales de JSON y deja `lightNames` como objeto, así el dashboard recibe los ítems tal como los guarda la Lambda de datos.
- **Frecuencia.** `--watch 60` vuelve a exportar cada 60 s, el mismo periodo con que se recarga la página; el peor caso es de unos 120 s desde que el ítem se guarda (RNF-PF3). `data.js` se escribe en un archivo temporal y después se reemplaza, para que la recarga nunca lea un archivo a medias.
- **CSV.** `--csv` guarda los mismos ítems en el formato que leen [analyze_log.py](tools/analyze_log.py) `--dynamo` (PF-A07) y [csv_to_data_js.py](tools/csv_to_data_js.py).

**Permisos.** La exportación corre con la política [aws/report-reader-policy.json](aws/report-reader-policy.json): solo `dynamodb:Query` sobre `smartloft-data`, y una denegación explícita de `PutItem`, `UpdateItem`, `DeleteItem`, `BatchWriteItem`, `UpdateThingShadow` y `DeleteThingShadow`. La página no tiene claves ni llega a AWS: solo lee el `data.js` local.

**Credenciales usadas.** La exportación se probó con el perfil de Andrés, que tiene permisos amplios. La política mínima [aws/report-reader-policy.json](aws/report-reader-policy.json) está escrita pero no se adjuntó a un usuario propio, así que el `AccessDenied` de un `PutItem` con ese perfil no se verificó. Lo que sí está probado es que el script solo llama a `Query`: la prueba unitaria usa una tabla falsa que falla ante cualquier otra operación (PF-B01).

El [reports/data/data.js](reports/data/data.js) publicado viene del CSV de la P4 (A08, 230 ítems); en la demo se regenera con `python tools/export_dynamo.py --watch 60`. La actualidad del dashboard con los datos del proyecto final (PF-A08) no se midió.

- **Datos publicados.** El `reports/data/data.js` del repositorio se generó con `csv_to_data_js.py` a partir del CSV de la P4 (por eso aparece `lightDining`); en la demostración se regenera con `python tools/export_dynamo.py --watch 60` para mostrar los datos del momento.

### 3.7 Nube y skill

| Componente | Cambio | Archivo |
|---|---|---|
| Lambda de datos | Exige y guarda `light_desk` (`lightDesk`), `light_names` (`lightNames`, mapa con las mismas claves del Shadow) y `buzzer`; acepta el evento `light_names_changed`. Valida los nombres con las mismas reglas de la placa. Un reporte de la P4 con `light_dining` se descarta con el motivo `missing_light_desk` | [lambda/data](lambda/data/lambda_function.py) |
| Lambda de la skill | Vinculación por producto (F2), renombre en dos turnos y resolución contra los nombres vigentes (F1), zona `desk` (escritorio) en lugar de `dining` (comedor) | [lambda/skill](lambda/skill/lambda_function.py) |
| Lambda de control | Sin cambios: C1 sigue contando `gas_alarm_on` en `event-index` | [lambda/control](lambda/control/lambda_function.py) |
| Modelo de interacción | 25 intents. Nuevos: `LinkProduct`, `UnlinkProduct`, `ListDevices`, `RenameLight`, `SetLightName` y `ResetLightNames`. `ZoneType` sin "comedor" y con "escritorio"; tipo nuevo `ProductType` (iluminación, ventilación) | [alexa/interaction-model.es-US.json](alexa/interaction-model.es-US.json) |
| Pruebas unitarias | 135 pruebas: datos (48), control (13), skill (63, con las cuatro combinaciones de F2 y doce casos de renombre) y exportación (11) | [lambda/tests](lambda/tests/) |

**Políticas mínimas (O2): no aplicadas.** Están escritas en [aws/](aws/) (`lambda-*-policy.json`, `iot-policy.json`, `report-reader-policy.json`), pero los roles desplegados siguen con las políticas amplias de la P4: no hubo tiempo para volver a probar todo con permisos reducidos. Riesgo: una Lambda comprometida podría escribir en otras tablas o en otros Shadows. Lo desplegado coincide con el repositorio: la Lambda de la skill se subió desde el commit `14eeb9d` y el modelo de [alexa/](alexa/) es el que respondió en PF-A04 y PF-A05.

### 3.8 Credenciales y secretos

- `include/secrets_*.h` y los certificados están en `.gitignore`; el repositorio solo tiene las plantillas `secrets_*.example.h`. Las credenciales del WiFi ya no existen en el firmware: el único secreto nuevo es `PORTAL_PASSWORD`.
- [check_secrets.py](tools/check_secrets.py) busca claves privadas, certificados, claves de acceso de AWS, cuentas en ARNs, el endpoint de IoT y contraseñas del WiFi o del portal, en los archivos y en todo el historial.
- El endpoint que aparecía en tres logs de la P4 se reemplazó por `xxxxxxxx-ats.iot.us-east-2.amazonaws.com` (`20e4c15`). Sigue en el historial (§6, O3).

### 3.9 Compilación y carga

```powershell
pio run -e vent -t upload
pio run -e lights -t upload
```

Primer arranque: la placa abre su portal; conectarse al AP `smartloft-739264-vent` (o `-lights`) con la contraseña del portal y elegir la red. Para cambiar de red después, mantener BOOT 3 s. Los entornos `vent_local_test` y `lights_local_test` reemplazan AWS por el puerto serie y se usan en las pruebas automáticas (§4).

---
## 4. Pruebas y validaciones

Procedimiento completo de cada prueba: [docs/evidencias_pf/README.md](docs/evidencias_pf/README.md). Los logs se analizan con [analyze_log.py](tools/analyze_log.py), que imprime una línea por criterio con PASS, FAIL, NOT ENOUGH DATA o INFO.

| Prueba | Qué valida | Método | Repeticiones | Criterio |
|---|---|---|---|---|
| PF-A01 | Portal WiFi (RF16, RNF-PF2) | Log serie + cronómetro | 10 configuraciones | ≤ 120 s; contraseña mala: el portal sigue abierto; credenciales persistentes; E1 con el portal abierto |
| PF-A02 | Buzzer (F4, RNF-PF5) | `serial_check.py --board buzzer` con `vent_local_test`, luego gas real | 10 ciclos de las 7 situaciones | ≤ 100 ms; nunca suena en `manual` |
| PF-A03 | LED de presencia (F6, RNF-PF5) | Log serie + video | 10 pasadas | ≤ 100 ms al encender y al apagar |
| PF-A04 | Renombrar luces por voz (F1) | Simulador de Alexa + Shadow | Cada frase y cada regla | 100 % de las frases |
| PF-A05 | Productos separados (F2) | Simulador + pruebas unitarias | 4 combinaciones × intents | Mensaje correcto en cada una |
| PF-A06 | C1 (O4) | Log de la placa 1 + CloudWatch | 10 | ≤ 5000 ms; frías y calientes por separado |
| PF-A07 | Estabilidad del sistema completo (RNF-PF1) | `analyze_log.py --dynamo` | ≥ 30 min | 0 reinicios, integridad ≥ 99 %, latencia ≤ 5 s |
| PF-A08 | Actualidad de los reportes (RNF-PF3) | `storedTs` → aparición en el dashboard | 10 | ≤ 120 s |
| PF-A09 | Regresión (E1, voz, reconexión) | Como A03–A05 y A09 de la P4 | E1 ×10, reconexión ×3 | Criterios de la P4 |
| PF-A10 | Bloqueo sin Internet (O1, RNF-PF6) | Log de la placa 1, antes y después | ≥ 10 intentos | Hueco máximo < 3 s |
| PF-B01 | Pruebas unitarias de las Lambdas | `python -m unittest discover -s lambda/tests -v` | — | 100 % pasan |
| PF-B02 | Secretos (O3) | `check_secrets.py` después del último commit | — | 0 hallazgos en los archivos |
| PF-B03 | Costo ampliado (RNF-PF4) | B04 + lecturas de la exportación | — | Capa gratuita |

Las pruebas de la placa 2 y las de la placa 1 sin servo se hicieron el 10 de diciembre de 2026 por la mañana (hora de Bolivia, UTC-4), con el hotspot de un iPhone como red de la casa. Responsable de la ejecución: Dabner. Los logs de la placa tienen el endpoint reemplazado por `xxxxxxxx-ats.iot.<región>.amazonaws.com` antes de cada commit: el núcleo de Arduino lo escribe en sus líneas de error de DNS, fuera del `EventLog`.

### 4.1 PF-A01 — Portal WiFi (placa 2)

Firmware `22ee232`. Carpeta: [docs/evidencias_pf/PF-A01/](docs/evidencias_pf/PF-A01/).

| Medición | n | Mín. | Máx. | Promedio | Criterio | Veredicto |
|---|---|---|---|---|---|---|
| Portal abierto → `MQTT_CONNECTED` con la red guardada | 10 | 46.3 s | 116.7 s | 67.2 s | ≤ 120 s | PASS |
| Contraseña incorrecta: el portal sigue abierto (`WIFI_CREDENTIALS_FAILED`) | 1 | — | — | — | Sigue abierto | PASS |
| Reinicio con la red guardada: se conecta sin abrir el portal | 1 | — | — | — | Sin portal | PASS |
| Hotspot apagado y encendido: vuelve sola | 1 | — | — | — | Sin intervención | PASS (después de las correcciones D-PF1 a D-PF3) |

El tiempo se mide hasta `MQTT_CONNECTED` y no hasta `WIFI_CONNECTED`, porque recién ahí la placa reporta. Los tiempos salen del log, no del LED, así que siguen valiendo después de mover el LED de estado de la placa 2 de GPIO32 a GPIO33 (§2.4); en esta prueba ese LED estaba en GPIO32 y en ese momento quedaba fijo. Incluye lo que tarda la persona en entrar al portal y escribir la contraseña. Al enviar el formulario, el bucle queda bloqueado entre 5.6 y 12 s mientras WiFiManager prueba la red (§3.1). El paso con E1 y el portal abierto se hizo con la placa 1 (§4.2).

### 4.2 PF-A02 — Buzzer (placa 1)

Carpeta: [docs/evidencias_pf/PF-A02/](docs/evidencias_pf/PF-A02/).

**Automática** (`serial_check.py --board buzzer`, `vent_local_test`, firmware `5882233`): 10 ciclos de las 6 situaciones de §3.3 más el arranque y el reporte, **64/64 casos PASS**.

| Medición | n | Mín. | Máx. | Mediana | Criterio |
|---|---|---|---|---|---|
| Alarma o C1 → `BUZZER_ON` | 21 | 0 ms | 22 ms | 21 ms | ≤ 100 ms |
| Fin de la alarma o paso a `manual` → `BUZZER_OFF` | 20 | 11 ms | 22 ms | 16 ms | ≤ 100 ms |
| `BUZZER_ON` en `manual` | 10 ciclos | — | 0 | — | 0 |

El 0 ms de C1 es porque el cambio de modo y el buzzer se resuelven en la misma vuelta del bucle.

**Con gas real** (encendedor sin llama, firmware `23f370c`, [video](docs/evidencias_pf/PF-A02/PF-A02_gas_real_auto.mp4)):

- En `manual`, la alarma (31.0 %) no hizo sonar el buzzer. A los 4.4 s, la Lambda de control (C1) pasó la placa a `auto`: E1 abrió la ventana y el buzzer sonó 11 ms después del cambio de modo; se calló con el fin de la alarma.
- En `auto`, 5 alarmas de 17 a 74 %: buzzer en 11–12 ms al empezar y al terminar cada una.
- Las primeras tres pasadas de gas no llegaron al umbral del 15 % (picos de 6.6 a 10.3 %): el sensor llevaba menos de 10 minutos encendido. A los 16 minutos la misma prueba llegó al 31 %.

### 4.3 PF-A04 — Renombrar luces por voz

Simulador de Alexa (texto) y log de la placa 2.

| Caso | Resultado |
|---|---|
| Renombrar sala → salón y usarla (encender, estado, lista, apagar) | PASS |
| Nombre repetido ("baño") | Rechazado, PASS |
| Más de 20 caracteres | Rechazado, PASS |
| Nombre reservado "todas", y renombrar una luz llamada "todas" | Rechazado, PASS |
| Nombre desconocido ("garaje") | Responde con la lista de nombres, PASS |
| El mismo nombre que ya tiene | PASS |
| `SetLightName` sin un renombre antes | PASS |
| Volver a los nombres de fábrica (×2) | PASS |
| Renombrar escritorio → "estudio grande", reiniciar con EN y encenderla por ese nombre | `LIGHT_NAMES_LOADED stored=5`; enciende GPIO18, PASS |

Cada cambio dejó `LIGHT_NAMES_APPLIED … origin=voice` y `LIGHT_NAMES_SAVED`, sin reinicios. **Hallazgo:** Alexa normaliza el texto antes de llenar el slot `AMAZON.SearchQuery`: quita "@", cambia "x" por "por" y a una letra sola le agrega un punto. Por eso la regla de símbolos no se puede probar por voz; "s." y "b." sí se rechazaron por esa regla. La validación de la placa queda cubierta por las pruebas unitarias de la Lambda de datos y por [LightNames.cpp](src/lights/LightNames.cpp).

### 4.4 PF-A07 — Estabilidad de la placa 2

Firmware `22ee232`, 30.8 min de uso normal (voz y PIR). Log y análisis en [docs/evidencias_pf/PF-A07/](docs/evidencias_pf/PF-A07/).

| Criterio | Medido | Veredicto |
|---|---|---|
| Tiempo sin reinicios | 30.8 min, 0 reinicios | PASS |
| Caídas de WiFi y MQTT | 0 | PASS |
| Vuelta más larga del bucle | 129 ms (≤ 500) | PASS |
| Pérdida de memoria libre | −212 bytes (ganó memoria) | PASS |
| `seq` publicados / fallidos | 102 / 0 | PASS |
| Orden por voz → luz aplicada / reportada | n = 16; mediana 11 / 30 ms; máx. 41 / 83 ms | PASS (≤ 1500 ms) |
| `PRESENCE_DETECTED` → `PRESENCE_LED_ON` y `PRESENCE_CLEARED` → `PRESENCE_LED_OFF` | n = 37; máx. 1 ms | PASS (≤ 100 ms) |
| Separación mínima entre reportes | 954 ms (≥ 995) | FAIL → D-PF4 |

El log empezó con la placa ya encendida, así que las caídas se cuentan desde la primera línea `HEALTH` del log y no desde el arranque.

**Las dos placas a la vez** (firmware `23f370c`, desde el arranque, 11:16–11:48):

| Criterio | Placa 2 (luces) | Placa 1 (gas) |
|---|---|---|
| Tiempo sin reinicios | 30.7 min, 0 reinicios | 30.9 min, 0 reinicios |
| Caídas de MQTT | 0 | 2 (minutos 2 y 7), con reconexión sola en 5 y 16 s |
| `seq` publicados / fallidos | 46 / 0 | 36 / 0 |
| Separación entre reportes | 1550 ms a 60 001 ms | 999 ms a 60 002 ms (D-PF4 corregido) |
| Vuelta más larga del bucle | 49 ms | 10 005 ms, en la segunda caída |
| Memoria libre | sin pérdida | −1948 bytes (≤ 4096) |
| LED de presencia (firmware) | 11 ciclos, máx. 1 ms | — |

**Resultado negativo.** En la segunda caída de la placa 1, la lectura que detectó la caída esperó todo `MQTT_SOCKET_TIMEOUT_S` (10 s) y el intento de TLS siguiente falló a los 8.3 s: el gas quedó **18.5 s sin muestrear**. No se perdió ningún reporte y no hubo gas en ese momento, pero en ese lapso E1 no habría actuado. Es la misma limitación de §3.2 (la conexión MQTT sigue en el bucle principal); la corrección es la tarea de FreeRTOS de §8. La placa 2, en el mismo hotspot, no tuvo caídas. Las 37 mediciones del LED de presencia son tiempos del firmware; la prueba con el LED cableado y el video (PF-A03) sigue pendiente.

### 4.5 PF-A09 — Reconexión (placa 2)

Firmware `5882233`. Hotspot apagado unos 30 s y encendido de nuevo, tres veces.

| # | Sin red | `WIFI_CONNECTED` → `MQTT_CONNECTED` | → `GET_RX` | `seq` perdidos |
|---|---|---|---|---|
| 1 | 37.7 s | 2467 ms | 3416 ms | 0 |
| 2 | 35.5 s | 2104 ms | 2889 ms | 0 |
| 3 | 33.2 s | 2084 ms | 2998 ms | 0 |

La caída se detecta en el mismo instante y la red se retoma en el reintento siguiente (cada 10 s). Con menos de 2 minutos sin red, el portal no llega a abrirse. El primer intento, con el firmware anterior, no se reconectó solo: es el defecto D-PF2 ([log](docs/evidencias_pf/PF-A09/PF-A09_lights_ESP32_sin_reconexion.log)).

La placa 1 también se recuperó sola de un corte de 6 minutos: abrió el portal a los 2 minutos, lo cerró por tiempo a los 3, volvió a la red y resincronizó su estado, sin reiniciarse y sin dejar de muestrear el gas ([log](docs/evidencias_pf/PF-A02/PF-A02_vent_ESP32.log)).

**Orden pendiente al reconectar.** Firmware `bf28d32`, placa 2 con la cocina apagada ([log](docs/evidencias_pf/PF-A09/PF-A09_pendiente_lights_ESP32.log)). Se probaron dos cortes:

| Corte | Sin red | Respuesta de Alexa a "enciende la luz de la cocina" | `MQTT_CONNECTED` → `LIGHT_APPLIED zone=kitchen state=on` | Veredicto |
|---|---|---|---|---|
| Corto | 27 s | "Envié la orden, pero todavía no recibo la confirmación" ([captura](docs/evidencias_pf/PF-A09/PF-A09_pendiente_corte_corto.png)) | 795 ms | PASS |
| Largo | 5 min 4 s | "Envié la orden, pero tu casa está desconectada. Se aplicará apenas vuelva a conectarse" ([captura](docs/evidencias_pf/PF-A09/PF-A09_pendiente_desconectada.png)) | 786 ms | PASS |

La skill da la placa por desconectada recién cuando pasan 2.5 heartbeats sin reportes (unos 150 s); en el corte corto todavía la veía en línea y respondió que esperaba la confirmación. En los dos casos la orden quedó en `desired` y la placa la aplicó al leer su Shadow (`GET_RX`), menos de 1 s después de reconectarse. En el corte largo la placa abrió el portal a los 2 minutos sin red (13:06:02), lo cerró por tiempo a los 3 minutos y volvió a la red guardada en 3 s, sin reiniciarse.

**E1 con el servo** (firmware con apertura a 75°, gas real del encendedor sin llama, modo `auto`, [log](docs/evidencias_pf/PF-A09/PF-A09_E1_servo_vent_ESP32.log)): 5 ciclos. Alarma (picos de 17.6 a 64.6 %) → `ACTUATOR_DONE angle=75` en 400–401 ms, promedio 401 ms; fin de la alarma → `ACTUATOR_DONE angle=0` en 410–411 ms. El tiempo es casi todo `SETTLE_TIME_MS` (400 ms) del servo: la decisión se toma en la misma vuelta del bucle. Antes, por voz en `manual` y con el ángulo anterior de 90°, la ventana abrió y cerró en todas las órdenes; después de probarla montada, el grupo fijó la apertura en 75° (O7).

### 4.6 PF-A03 — LED de presencia (placa 2)

Firmware `bf28d32`: el LED de la puerta (GPIO32) como LED de presencia. 13 pasadas frente al PIR, alejándose después de cada una hasta que el LED se apagara. Carpeta: [docs/evidencias_pf/PF-A03/](docs/evidencias_pf/PF-A03/) ([log](docs/evidencias_pf/PF-A03/PF-A03_lights_ESP32.log), [análisis](docs/evidencias_pf/PF-A03/PF-A03_analisis.txt), [video](docs/evidencias_pf/PF-A03/PF-A03_video.mp4)).

| Medición | n | Mín. | Máx. | Promedio | Criterio | Veredicto |
|---|---|---|---|---|---|---|
| `PRESENCE_DETECTED` → `PRESENCE_LED_ON` | 14 | 0 ms | 1 ms | 0 ms | ≤ 100 ms | PASS |
| `PRESENCE_CLEARED` → `PRESENCE_LED_OFF` | 13 | 0 ms | 1 ms | 1 ms | ≤ 100 ms | PASS |
| Duración de cada presencia (LED encendido) | 13 | 12.8 s | 23.2 s | 14.1 s | ≥ 10 s de retención | PASS |
| Detecciones antes de `PIR_READY` (30 s) | — | — | — | — | 0 | PASS |

El LED queda encendido fijo durante toda la presencia, sin parpadeos, y se apaga con `presence_cleared`, 10 s después del último movimiento; por eso la duración mínima es 12.8 s (el paso frente al sensor más la retención). La pasada 14 quedó sin `PRESENCE_CLEARED` porque el log se cortó antes. Cada cambio se reportó al Shadow (`presence_detected` 14, `presence_cleared` 13, 30 reportes sin fallos).

### 4.7 PF-A06 — C1, la Nube pasa la ventilación a `auto` (placa 1)

Firmware `bf28d32`, MQ-2 encendido 56 min antes de empezar. Cada ciclo: "ventilación manual" en el simulador, gas del encendedor sin llama a 1 cm del MQ-2 durante unos 10 s, y espera hasta que el gas bajara del 8 %. Se mide en el log de la placa desde `GAS_ALARM_ON … mode=manual` hasta `DELTA_RX` con `"mode":"auto","cmd_origin":"cloud"`, lo que incluye la regla de IoT, la Lambda de control, la consulta a DynamoDB y la entrega del delta. Carpeta: [docs/evidencias_pf/PF-A06/](docs/evidencias_pf/PF-A06/) ([log](docs/evidencias_pf/PF-A06/PF-A06_vent_ESP32.log), [análisis](docs/evidencias_pf/PF-A06/PF-A06_analisis.txt)).

| Ciclo | Hora (Bolivia) | Gas al disparar | C1 |
|---|---|---|---|
| 1 | 12:52:50 | 71.9 % | 3947 ms |
| 2 | 12:54:04 | 80.2 % | 4249 ms |
| 3 | 12:56:27 | 16.4 % | 1816 ms |
| 4 | 12:56:57 | 20.7 % | 488 ms |
| 5 | 12:57:20 | 18.9 % | 543 ms |
| 6 | 12:57:48 | 20.6 % | 479 ms |
| 7 | 12:58:13 | 24.4 % | 487 ms |
| 8 | 12:58:39 | 31.6 % | 509 ms |
| 9 | 12:59:05 | 15.1 % | 476 ms |
| 10 | 12:59:44 | 28.9 % | 502 ms |

| Medición | n | Mín. | Máx. | Promedio | Criterio | Veredicto |
|---|---|---|---|---|---|---|
| `GAS_ALARM_ON` (manual) → `DELTA_RX` de C1 | 10 | 476 ms | 4249 ms | 1350 ms | ≤ 5000 ms | PASS |
| Ciclos 4 a 10 (Lambda en uso continuo) | 7 | 476 ms | 543 ms | 498 ms | ≤ 5000 ms | PASS |
| C1 → `BUZZER_ON` | 10 | — | 26 ms | — | ≤ 100 ms | PASS |

Los tres primeros ciclos tardaron entre 1.8 y 4.2 s y los siete siguientes, con menos de 40 s entre uno y otro, se mantuvieron en unos 0.5 s. CloudWatch lo confirma: los ciclos 1 y 2 fueron arranques en frío de la Lambda de control (`INIT_START`, y 3353 y 3431 ms de ejecución), aunque entre ellos pasó poco más de un minuto, porque AWS creó un contenedor nuevo; desde el ciclo 3 la Lambda ya estaba caliente y tardó entre 115 y 335 ms ([ciclo 1](docs/evidencias_pf/PF-A06/PF-A06_cloudwatch_ciclo1_frio.png), [ciclo 2](docs/evidencias_pf/PF-A06/PF-A06_cloudwatch_ciclo2_frio.png), [ciclo 3](docs/evidencias_pf/PF-A06/PF-A06_cloudwatch_ciclo3_caliente.png)). El resto de C1 es la regla de IoT, la entrega del delta y la red. Aun el caso más lento quedó 0.75 s por debajo del criterio. Sin reinicios ni caídas de WiFi o MQTT durante los 8.9 min del log. Con este resultado, C1 pasa de dos mediciones en la P4 a diez (O4).

### 4.8 PF-B01 — Pruebas unitarias de las Lambdas

Commit `bf28d32`, Python 3.13.7: `python -m unittest discover -s lambda/tests -v` ([salida](docs/evidencias_pf/PF-B01/PF-B01_unittest.txt)).

| Suite | Pruebas | Pasan |
|---|---|---|
| Lambda de datos (validación, descartes, `buzzer`, `light_names`) | 48 | 48 |
| Skill (F1, F2 con las cuatro combinaciones y las órdenes de voz) | 63 | 63 |
| Lambda de control (C1) | 13 | 13 |
| Exportación a DynamoDB (solo `Query`) | 11 | 11 |
| **Total** | **135** | **135 (100 %)** |

Las pruebas no usan AWS: reemplazan DynamoDB, IoT Data y la Lambda con objetos falsos, y la de exportación falla si se llama a cualquier operación que no sea `Query`.

### 4.9 PF-A05 — Productos separados (F2)

Skill desplegada con el commit `14eeb9d`, simulador de Alexa en español. En cada combinación se dijeron las mismas tres frases: "prende la luz de la cocina", "pon la ventilación en manual" y "qué productos tengo". Capturas en [docs/evidencias_pf/PF-A05/](docs/evidencias_pf/PF-A05/).

| # | Combinación | Cómo se llegó | Luces | Ventilación | "Qué productos tengo" | Captura |
|---|---|---|---|---|---|---|
| 1 | Sin casa | "desvincula mi casa" | Pide vincular la casa con el código | Pide vincular la casa | Pide vincular la casa | [1](docs/evidencias_pf/PF-A05/PF-A05_bloque1.png) |
| 2 | Casa sin productos | "vincula mi casa con el código 739264" | "No tienes un dispositivo de iluminación vinculado…" | "No tienes un dispositivo de ventilación vinculado…" | "Tu casa 739264 no tiene productos vinculados" | [2](docs/evidencias_pf/PF-A05/PF-A05_bloque2.png) |
| 3 | Solo iluminación | "vincula la iluminación" | Actúa ("ya está encendida") | "No tienes un dispositivo de ventilación vinculado…" | "Tienes la iluminación" | [3](docs/evidencias_pf/PF-A05/PF-A05_bloque3.png) |
| 4 | Solo ventilación | "desvincula la iluminación", "vincula la ventilación" | "No tienes un dispositivo de iluminación vinculado…" | Actúa ("ya está en modo manual") | "Tienes la ventilación" | [4](docs/evidencias_pf/PF-A05/PF-A05_bloque4.png) |
| 5 | Los dos | "vincula la iluminación" | Actúa | Actúa | "Tienes la iluminación y la ventilación" | [5](docs/evidencias_pf/PF-A05/PF-A05_bloque5.png) |

15 de 15 respuestas correctas: cada orden llega solo al producto vinculado, y para el que falta la skill explica cuál es y cómo vincularlo. Vincular la casa no vincula productos por sí solo, y "desvincula mi casa" quita la casa y sus productos. Al terminar quedaron vinculados los dos productos. El segundo usuario con otra cuenta de Alexa (O5) no se probó: el grupo no tiene una segunda cuenta; el aislamiento entre usuarios queda cubierto por las pruebas unitarias, donde cada `userId` solo ve sus propios vínculos.

### 4.10 PF-A10 — Muestreo del gas sin Internet (placa 1)

Firmware `6da2411` (sin cambios en la placa desde `bf28d32`), placa 1 en un hotspot Android que sigue encendido con los datos móviles apagados. Datos apagados de 13:41:38 a 13:44:28 (2.9 min); la placa siguió conectada al WiFi todo el tiempo. Carpeta: [docs/evidencias_pf/PF-A10/](docs/evidencias_pf/PF-A10/) ([log](docs/evidencias_pf/PF-A10/PF-A10_vent_ESP32.log), [análisis](docs/evidencias_pf/PF-A10/PF-A10_analisis.txt)).

| Medición | P4 (antes, log A09) | Proyecto final (después) | Criterio | Veredicto |
|---|---|---|---|---|
| Bloqueo por intento de TLS sin Internet | ~7 s | 3011–3012 ms (n = 5) | — | Mejora |
| Intentos con el DNS ya fallando | — | 19 ms (n = 2) | — | — |
| Hueco máximo entre `GAS_SAMPLE` | 10 809 ms | 4013 ms | < 3000 ms | FAIL |
| Muestras de gas durante el corte | — | 164 | — | — |
| Reconexión al volver los datos | — | `MQTT_CONNECTED` en 1942 ms de bloqueo | Sola | PASS |

**Resultado negativo.** El límite de 3 s del TCP y TLS (D-08) funciona y cada intento se corta a los 3012 ms, pero como el gas se muestrea cada 1 s, el hueco entre muestras llega a 4013 ms. La espera entre intentos crece hasta 30 s, así que en estos 2.9 min hubo solo 7 intentos y 5 huecos de unos 4 s; el resto del tiempo el muestreo fue normal. Para bajar de 3 s, la conexión tiene que salir del bucle principal (§8). Antes de empezar, con el hotspot recién configurado y sin hora de NTP, el TLS falló a los 8.2 s por intento: sin hora válida el certificado no se puede validar y el límite de 3 s no aplica a ese caso. Por eso el análisis del log completo da un hueco de 14 243 ms: es el arranque (guardar la red en el portal más ese primer TLS), no el corte de datos.

### 4.11 Correcciones hechas durante las pruebas

| ID | Síntoma | Causa | Corrección | Commit |
|---|---|---|---|---|
| D-PF1 | Reinicio (*Guru Meditation*, `LoadProhibited`) justo después de guardar una red desde el portal | WiFiManager ya había cerrado el portal y `stopConfigPortal()` lo cerraba otra vez | Solo se cierra si `getConfigPortalActive()` sigue en verdadero | `22ee232` |
| D-PF2 | Con el hotspot del iPhone apagado, `WIFI_LOST` llegaba unos 2 minutos tarde y la placa no se reconectaba sola | Ante una desconexión con motivo `AUTH_EXPIRE`, el núcleo de Arduino deja `WiFi.status()` en `WL_CONNECTED`, y `WiFi.begin()` no intenta nada en ese estado | El enlace se evalúa con los bits `STA_CONNECTED_BIT` y `STA_HAS_IP_BIT`, que sí se borran; los reintentos usan `WiFi.reconnect()` | `22ee232`, `5882233` |
| D-PF3 | Con el portal abierto, la placa no volvía a la red guardada aunque esta reapareciera | WiFiManager apaga la estación mientras el portal está abierto, y cada visita al portal alarga su tiempo | Al cerrarse el portal por tiempo, la red guardada recibe otro periodo completo de reintentos antes de reabrirlo. Un escaneo en segundo plano con el portal abierto falla siempre (`-2`), así que se descartó | `22ee232` |
| D-PF4 | Dos reportes a 954 ms (RNF4 pide 1 s) | El intervalo se medía desde el `nowMs` del inicio de la vuelta, y los componentes anteriores de esa vuelta tardan decenas de ms | El intervalo se mide con `millis()` en el momento de publicar. Placa 1 después del cambio: mínimo 999 ms | `b7baf25` |
| D-PF5 | La placa 1 pedía su Shadow cada 5 s y nunca recibía respuesta | La respuesta de `/get/accepted` superaba los 2048 bytes del búfer MQTT, y PubSubClient descarta esos mensajes sin aviso | `MQTT_BUFFER_SIZE = 4096` | `23f370c` |
| D-PF6 | Las frases escritas sin tilde ("que luces estan encendidas") no se entendían | El modelo solo tenía muestras con tilde | 31 muestras y 4 sinónimos sin tilde | `65c82a5` |
| D-PF7 | Después de renombrar la sala a "carlos", "enciende sala" seguía encendiendo esa luz | Si el nombre dicho no era un nombre vigente, la skill probaba con el nombre por defecto de cada luz, aunque esa luz ya tuviera otro nombre | El nombre por defecto y sus sinónimos solo valen para una luz que conserva su nombre por defecto (§2.6); dos pruebas unitarias nuevas | `14eeb9d` |

### 4.12 PF-B02 y PF-B03 — Secretos y costo

**PF-B02** ([salida](docs/evidencias_pf/PF-B02/PF-B02_check_secrets.txt)): `check_secrets.py` encontró **0 secretos en los archivos versionados** y los 9 archivos de secretos ignorados por Git. En el historial siguen los 3 hallazgos del endpoint de la P4, que no se reescribió (O3, §6).

**PF-B03** (estimado con los precios de lista de B04 y 0.125 USD por millón de lecturas on-demand): cada ítem de `smartloft-data` ocupa ≈ 0.4 KB (230 ítems en 93 KB en `data.js`). Una exportación de los últimos 7 días de las dos placas lee ≈ 2 × 7 × 1 500 = 21 000 ítems ≈ 8.4 MB ≈ 1 050 RRU con lectura eventual. Con `--watch 60`, una hora de dashboard son ≈ 63 000 RRU ≈ 0.008 USD; una hora por día durante un mes, ≈ 1.9 millones de RRU ≈ 0.24 USD. La página es un archivo local y no cuesta nada. RNF-PF4 pedía no salir de la capa gratuita: como la tabla es on-demand, que no tiene capa gratuita, el costo no es 0 aunque sea marginal. Bajaría exportando solo el día actual (`--from`) o con capacidad provisionada.

No se ejecutaron: PF-A08 (actualidad del dashboard) y la captura del dashboard con los datos del proyecto final; se reportan como "No verificado" en §5.

---
## 5. Resultados

### 5.1 Declarado frente a medido

| ID | Declarado | Medido | Prueba | Veredicto |
|---|---|---|---|---|
| RNF-PF1 | ≥ 30 min con 0 reinicios, integridad ≥ 99 % por `seq`, almacenamiento ≤ 5 s | Placa 2 sola: 30.8 min, 0 reinicios, 102 `seq` publicados y 0 fallidos. Las dos placas a la vez: 30.7 y 30.9 min, 0 reinicios, 46/0 y 36/0 `seq`; la placa 1 tuvo 2 caídas de MQTT y se reconectó sola | PF-A07 | PASS en las placas; integridad y latencia en DynamoDB no verificadas (no se corrió `--dynamo`) |
| RNF-PF2 | Portal ≤ 120 s; contraseña incorrecta: el portal sigue abierto; E1 con el portal abierto | 10 configuraciones de 46.3 a 116.7 s (promedio 67.2 s); la contraseña incorrecta dejó el portal abierto; con el portal abierto, 11 de 11 alarmas de gas simulado (`vent_local_test`) movieron la ventana, en 430 ms como máximo | PF-A01, PF-A02 | PASS |
| RNF-PF3 | ≤ 120 s de `storedTs` al dashboard | No verificado: no se corrió la exportación con los datos del periodo de estabilidad antes de la entrega | PF-A08 | No verificado |
| RNF-PF4 | La exportación y el dashboard no salen de la capa gratuita | Estimado (PF-B03, §4.12): una exportación de 7 días lee ≈ 21 000 ítems ≈ 1 050 RRU; con `--watch 60`, ≈ 63 000 RRU por hora de dashboard ≈ 0.008 USD. DynamoDB on-demand no tiene capa gratuita, así que no es 0: ≈ 0.24 USD/mes con una hora diaria de dashboard, más los ≈ 0.10 USD/mes de B04. La página no tiene costo | PF-B03 | FAIL como está declarado (costo marginal, sin factura medida) |
| RNF-PF5 | Alarma → buzzer y PIR → LED de presencia ≤ 100 ms; el buzzer nunca suena en `manual` | Buzzer: 0 a 22 ms al encender (n = 21) y 11 a 22 ms al apagar (n = 20); con gas real, 11 a 12 ms; 0 `BUZZER_ON` en `manual` en 10 ciclos. LED de presencia: 1 ms como máximo (n = 27 en PF-A03 y 37 en PF-A07) | PF-A02, PF-A03, PF-A07 | PASS |
| RNF-PF6 | Hueco máximo entre `GAS_SAMPLE` < 3 s mientras fallan los intentos de MQTT | 4013 ms sin Internet (en la P4, 10 809 ms); cada intento de TLS se corta a los 3012 ms. En PF-A07, con Internet, una caída de MQTT dejó el gas 18.5 s sin muestrear (§4.4) | PF-A10, PF-A07 | FAIL (mejoró 2.7 veces) |

**Regresión de la P4** (mismos criterios que en la P4):

| Requisito | Criterio | Medido | Prueba | Veredicto |
|---|---|---|---|---|
| C1: la Nube pasa la ventilación a `auto` | ≤ 5000 ms | n = 10: 476 a 4249 ms; 498 ms de promedio en los siete ciclos seguidos | PF-A06 | PASS |
| Voz → luz aplicada | ≤ 1500 ms | n = 16: 41 ms como máximo para aplicarla y 83 ms para reportarla | PF-A07 | PASS |
| Reconexión | Vuelve sola y sin perder reportes | 3 cortes de 33 a 38 s: MQTT a los 2.1–2.5 s de volver el WiFi, 0 `seq` perdidos | PF-A09 | PASS |
| Orden pendiente | Se aplica al reconectarse | Cortes de 27 s y de 5 min: aplicada a los 795 y 786 ms de `MQTT_CONNECTED` | PF-A09 | PASS |
| Separación entre reportes (RNF4) | ≥ 1 s | 954 ms en la primera medición; 999 ms después de corregir D-PF4 | PF-A07 | PASS después de la corrección |
| E1 con el servo | La ventana se abre y se cierra sola | n = 5 con gas real y la ventana a 75°: alarma → ventana abierta en 400–401 ms (promedio 401 ms); fin de la alarma → ventana cerrada en 410–411 ms. Todas las alarmas movieron la ventana | PF-A09 | PASS (5 de 10 ciclos) |

### 5.2 Requerimientos funcionales

| ID | Resultado | Evidencia | Veredicto |
|---|---|---|---|
| F1: renombrar las luces por voz | 9 casos en el simulador, incluido un reinicio que conservó el nombre; después de D-PF7, una luz renombrada ya no responde a su nombre anterior | PF-A04, D-PF7, PF-B01 | PASS |
| F2: productos separados | 15 de 15 respuestas correctas en cinco estados de vinculación | PF-A05 | PASS |
| RF16 (F3): portal WiFi | Ver RNF-PF2; las credenciales sobrevivieron al reinicio y la placa volvió sola a la red guardada después de D-PF1 a D-PF3 | PF-A01 | PASS |
| F4: buzzer de alarma | 64 de 64 casos automáticos y gas real en `auto` y en `manual` | PF-A02 | PASS |
| F6: LED de presencia | 14 detecciones, LED fijo durante toda la presencia, sin parpadeos | PF-A03 | PASS |
| RF17: reportes con datos reales | Dashboard con filtros por *Thing* y fechas y nueve indicadores (§2.7), probado con los datos reales de la P4; no se capturó con los datos del proyecto final | §3.6 | PASS parcial |
| RF18: flujo DynamoDB → reportes | Exportación solo con `Query` (11 de 11 pruebas unitarias; cualquier otra operación falla); recarga cada 60 s ; actualidad y `AccessDenied` no verificados (§3.6) | PF-B01 | PASS parcial |
| RF19: observaciones de la P4 | Atendidas O1, O3, O4, O6, O7 y O8; parcialmente O5 y O9; no atendida O2 | §6 | — |

### 5.3 Análisis crítico

- **Las pruebas encontraron siete defectos que no aparecían en las pruebas unitarias ni en la compilación** (§4.11): un reinicio al guardar la red, una reconexión que no ocurría con el hotspot del iPhone, la respuesta del Shadow perdida por el tamaño del búfer y una luz renombrada que seguía respondiendo a su nombre anterior, entre otros. Todos quedaron corregidos y con su commit; cinco de ellos (D-PF1 a D-PF5) aparecieron recién en las placas con la red real.
- **C1 cumple con margen, pero depende del estado de la Lambda.** Los tres primeros ciclos tardaron entre 1.8 y 4.2 s y los siguientes, unos 0.5 s. El peor caso quedó a 0.75 s del límite: una cadena más larga en la Nube (otra consulta, otra Lambda) lo podría pasar.
- **El muestreo del gas sigue dependiendo de la conexión MQTT.** D-08 mejoró el caso sin Internet, pero una caída de MQTT con Internet dejó el gas 18.5 s sin muestrear (§4.4). Mientras la conexión siga en el bucle principal, E1 puede quedar ciego unos segundos.
- **La skill distingue un corte corto de uno largo.** Con menos de 150 s sin reportes no avisa que la casa está desconectada, aunque la orden se aplica igual al reconectarse (PF-A09). Es el diseño de la P3, pero el usuario puede no entender por qué no recibe confirmación.
- **Pruebas que dependen de una sola persona o equipo.** El segundo usuario (O5) quedó cubierto solo con pruebas unitarias, y PF-A10 necesita un hotspot Android.

---
## 6. Observaciones de la revisión de la P4 (RF19)

| # | Observación | Acción | Evidencia |
|---|---|---|---|
| O1 | Sin Internet, la conexión MQTT bloqueaba el bucle unos 7 s y el gas quedó hasta 10.8 s sin muestrear (D-08) | DNS en una llamada aparte con la IP guardada, límite de TCP de 3 s, espera creciente entre intentos y tiempo de cada etapa en el log (§3.2) | Commit `008d7f8`; PF-A10: hueco de 10 809 → 4013 ms, sin llegar al objetivo de 3 s (§4.10) |
| O2 | Políticas mínimas escritas pero no aplicadas | No atendida: las políticas siguen escritas en `aws/` y sin aplicar, por falta de tiempo para volver a probar todo con permisos reducidos (§3.7) | [aws/](aws/) |
| O3 | `check_secrets` se corrió antes de subir tres logs que contenían el endpoint | Se reemplazó el endpoint en los tres logs (61 líneas) y se volvió a correr `check_secrets` después del último commit. El endpoint sigue en dos commits de la P4 (`467c6a3`, `93cea4f`) y en las líneas borradas del commit que lo reemplazó (`20e4c15`): no se reescribió el historial porque eso cambia los hashes y borra la evidencia de autoría. Según la revisión, el endpoint no es una credencial: sin el certificado y la clave de una placa no da acceso `check_secrets` lo sigue reportando en el historial (3 coincidencias, en `467c6a3`, `93cea4f` y `20e4c15`); no se reescribió el historial para no romper los commits de los dos integrantes. | Commit `20e4c15`; salida de `check_secrets` en PF-B02 (0 hallazgos en los archivos, 3 en el historial, con esta causa) |
| O4 | C1 medido solo dos veces | Diez ciclos con gas real en `manual`: C1 entre 476 y 4249 ms, todos ≤ 5000 ms; los siete ciclos seguidos, unos 0.5 s (§4.7) | PF-A06 |
| O5 | Segundo usuario probado sin otra cuenta de Alexa | No se atendió del todo: el grupo no consiguió una segunda cuenta de Alexa. Las cuatro combinaciones de productos se probaron en el simulador (15/15), y el aislamiento entre usuarios con un segundo `userId` en las pruebas unitarias | PF-A05 (§4.9), PF-B01 |
| O6 | Los comentarios del código citaban una "technical guide" que no está en el repositorio | Se quitaron las citas en 12 archivos de `include/`, `lib/`, `src/`, `lambda/` y `tools/` | Commit `9ec1d9f` |
| O7 | Ángulo del servo no medido | Se ajustó sobre la ventana montada en la maqueta y se fijó la apertura en 75° y el cierre en 0° (`OPEN_ANGLE_DEG`, `CLOSED_ANGLE_DEG`); E1 la abrió y la cerró en todos los ciclos | PF-A09 (§4.5), [foto de la ventana](docs/img/pf_ventana.jpg) |
| O8 | Una placa que dejaba de reportar solo se notaba al preguntar | Indicador "última conexión por placa" en el dashboard: «sin conexión» si no reportó en los 150 s previos a la exportación (§2.7) | Commit `86410ec`; captura del dashboard en PF-A07 |
| O9 | Trabajo concentrado en las últimas horas | Un commit por tarea, del integrante que la hizo, desde el inicio del proyecto final. No se atendió del todo: el proyecto se hizo con un día de plazo efectivo | Historial de commits |

---
## 7. Conclusiones

- **Los dos pedidos del docente funcionan de punta a punta.** Renombrar una luz pasa por la skill, el Shadow, la NVS de la placa y vuelve en `reported.light_names`; un renombre sobrevive a un reinicio (PF-A04). Los productos se vinculan por separado, y cada orden llega solo al producto vinculado: 15 de 15 respuestas correctas (PF-A05).
- **La placa ya no necesita reprogramarse para cambiar de red.** El portal configuró la red en 67.2 s de promedio y nunca pasó de 120 s (PF-A01), y con el portal abierto la ventilación siguió reaccionando a las alarmas (gas simulado) en 430 ms como máximo.
- **La lógica en el Edge es rápida y no depende de la Nube.** Buzzer en 22 ms y LED de presencia en 1 ms como máximo (PF-A02, PF-A03); la orden pendiente se aplicó en menos de 1 s al volver la red, aun después de 5 minutos sin Internet (PF-A09).
- **C1 cumple, pero con poco margen en frío.** Diez mediciones entre 476 y 4249 ms (PF-A06): en uso continuo, unos 0.5 s; con la Lambda en frío (confirmado en CloudWatch), hasta 4.2 s.
- **Probar en las placas fue lo que más encontró.** De siete defectos, cinco aparecieron recién con las placas y la red real (§4.11); las pruebas unitarias (135/135) cubren la lógica de la Nube, no el WiFi ni el MQTT.
- **El punto débil sigue siendo la conexión MQTT en el bucle principal**: una caída dejó el gas 18.5 s sin muestrear (§4.4), y sin Internet el hueco bajó de 10.8 s a 4.0 s, sin llegar a los 3 s (§4.10).

## 8. Recomendaciones

- Mover la conexión MQTT a una tarea de FreeRTOS, para que ni el primer DNS sin Internet bloquee el bucle (§3.2).
- Probar la red enviada desde el portal sin bloquear el bucle: hoy se detiene entre 5.6 y 12 s al guardar (§4.1).
- Registrar en el log cuando PubSubClient descarta un mensaje por tamaño, o validar el tamaño del Shadow en la nube: D-PF5 pasó sin ningún error visible.
- Calentar el MQ-2 al menos 15 minutos antes de una demostración con gas real: con menos tiempo, el mismo gas dio la mitad de la lectura (§4.2).
- Reducir el arranque en frío de la Lambda de control (los clientes de AWS ya se crean una vez por contenedor; faltaría concurrencia aprovisionada o una invocación periódica que la mantenga caliente): los dos C1 en frío tardaron 3.9 y 4.2 s, a 0.75 s del límite (§4.7).
- Avisar al usuario cuando la placa no confirma una orden aunque todavía no se la considere desconectada: con un corte de 27 s, Alexa solo dijo que no recibía la confirmación (§4.5).
- Conseguir una segunda cuenta de Alexa para probar el aislamiento entre usuarios con la voz y no solo con las pruebas unitarias (O5).
- Usar en las pruebas sin Internet un hotspot que siga encendido sin datos móviles: el del iPhone se apaga al cortar los datos.

## Anexo A. Diseño completo actualizado (P4 §4.2 → proyecto final)

Diagramas y especificaciones de la Práctica 4 actualizados al proyecto final: zona `desk` (escritorio) en lugar de `dining` (comedor), `light_names` (F1), `buzzer` (F4), LED de presencia (F6), vinculación por producto (F2, §2.6) y la secuencia nueva de renombre (A.4.7). El circuito está en §2.2, el arranque y la red en §2.3 y los reportes en §2.7.

### A.1 Diagrama de bloques del objeto inteligente

```mermaid
flowchart LR
    subgraph P1["Placa 1 — ventilación (ESP32 DOIT, 30 pines)"]
        MQ["MQ-2<br/>AO 0–5 V"] -->|"divisor 10k/15k<br/>+ 100 nF"| ADC["GPIO34<br/>ADC1, 11 dB"]
        ADC --> GS["GasSensor"]
        GS --> VC["VentilationController<br/>E1 · E2 · E3"]
        VC --> WA["WindowActuator"]
        WA -->|"PWM 50 Hz"| SV["Servo SG90<br/>GPIO13"]
        VC <--> NVS[("NVS<br/>modo y umbrales")]
        VC --> BZ["AlarmBuzzer"] --> BU["Buzzer<br/>D25"]
        BZ --> GL["GasIndicatorLed"] --> LG["LED de gas<br/>D32"]
        ST1["StatusLed"] --> LS1["LED de conexión<br/>D26"]
    end
    subgraph P2["Placa 2 — luces y entrada (ESP32-DevKitC, 38 pines)"]
        PIR["PIR AM312<br/>GPIO26"] --> PS["PresenceSensor"]
        ZL["ZoneLight ×5"] --> LED["5 LEDs<br/>GPIO 22/21/23/19/18"]
        PS --> PL["PresenceIndicatorLed"] --> LP["LED de presencia<br/>GPIO32 (puerta)"]
        ST["StatusLed"] -.-> LS["LED de conexión opcional<br/>GPIO33, sin cablear"]
    end
    FUENTE["Fuente 5 V / 2 A"] --> MQ
    FUENTE --> SV
    P1 <-->|"MQTT/TLS 8883<br/>Shadow -vent"| AWS["AWS IoT Core"]
    P2 <-->|"MQTT/TLS 8883<br/>Shadow -lights"| AWS
```

Las placas **no se comunican entre sí ni comparten GND**: todo pasa por sus Shadows. Las dos ESP32 se alimentan por USB. El servo y el MQ-2 se alimentan de una fuente externa de 5 V / 2 A, con GND común con la placa 1; ningún pin de la ESP32 (VIN, 3V3 ni GPIO) va a la línea de 5 V. Se eligió la fuente externa en lugar de VIN porque en la P4 se suma el calefactor del MQ-2 (unos 150 mA permanentes) y así el sensor se calibra con la misma alimentación que usa al final.

**Indicadores** (detalle en §2.4). En la placa 1, el LED de D32 parpadea con el buzzer (2 s / 2 s) durante una alarma en `auto` y queda apagado en los demás casos; el LED blanco de D26 muestra la conexión. En la placa 2, el LED de la puerta (GPIO32) se enciende mientras el PIR detecta a alguien; el LED de conexión de esa placa quedó en GPIO33, opcional y sin cablear.

### A.2 Diagrama de arquitectura del sistema

```mermaid
flowchart TB
    U(["Usuario"])
    AX["Skill de Alexa<br/>monoambiente inteligente<br/>(simulador)"]
    LSK["smartloft_skill_lambda"]
    DBU[("DynamoDB<br/>smartloft-user-thing")]
    subgraph IOT["AWS IoT Core (us-east-2)"]
        SHV[("Shadow<br/>smartloft-739264-vent")]
        SHL[("Shadow<br/>smartloft-739264-lights")]
        RD{{"smartloft_data_rule"}}
        RC{{"smartloft_control_rule"}}
    end
    LD["smartloft_data_lambda"]
    LC["smartloft_control_lambda"]
    DBD[("DynamoDB<br/>smartloft-data<br/>+ event-index")]
    P1["Placa 1 ventilación<br/>MQ-2 + servo + LED de gas<br/>Lógica Edge E1–E3"]
    P2["Placa 2 luces y entrada<br/>5 LEDs + PIR"]

    U -->|"texto en el simulador"| AX
    AX -->|"intent + slots + userId"| LSK
    LSK -->|"Query / PutItem / DeleteItem"| DBU
    LSK -->|"Get / UpdateThingShadow<br/>desired + cmd_origin = voice"| SHV
    LSK -->|"Get / UpdateThingShadow"| SHL
    P1 <-->|"MQTT/TLS 8883: reported / delta"| SHV
    P2 <-->|"MQTT/TLS 8883: reported / delta"| SHL
    SHV -->|"update/accepted"| RD
    SHL -->|"update/accepted"| RD
    RD --> LD
    LD -->|"PutItem"| DBD
    SHV -->|"update/accepted<br/>solo event = gas_alarm_on"| RC
    RC --> LC
    LC -->|"Query event-index"| DBD
    LC -->|"UpdateThingShadow<br/>desired.mode = auto, cmd_origin = cloud"| SHV
```

Tres flujos, como en el ejemplo del docente:

| Flujo | Recorrido |
|---|---|
| **Voz** | Usuario → skill → `smartloft_skill_lambda` resuelve los *Things* del `userId` en `smartloft-user-thing` → lee `reported` o escribe `desired` en el Shadow → `delta` a la placa → la placa aplica y reporta → la Lambda ve la confirmación y responde |
| **Almacenamiento** | Cada reporte aceptado por el Shadow → `smartloft_data_rule` → `smartloft_data_lambda` valida, enriquece y guarda en `smartloft-data` |
| **Control en la Nube (C1)** | El reporte del inicio de una alarma → `smartloft_control_rule` → `smartloft_control_lambda` cuenta las alarmas de 24 h en `event-index` → si son ≥ 3 y el modo es `manual`, escribe `desired.mode = auto` → la placa lo aplica y E1 abre la ventana si el gas sigue alto |

**Alexa y la Nube nunca hablan con las placas:** todo pasa por los Shadows. Las placas no se comunican entre sí.

**Por qué esta arquitectura:**
- **Lo urgente en el Edge, lo que necesita historia en la Nube.** Gas → ventana se decide en la placa en ≈ 0.4 s y funciona sin Internet (A05). Contar alarmas del día necesita el histórico de DynamoDB, que la placa no tiene.
- **Dos reglas y dos Lambdas, no una.** La de datos se dispara con cada reporte (~1 por minuto por placa) y solo necesita `dynamodb:PutItem`; la de control se dispara pocas veces al día y necesita `dynamodb:Query` e `iot:UpdateThingShadow`. Juntas, la función que guarda cada heartbeat tendría permiso para mover la ventana y la lógica de C1 correría con cada mensaje (más costo y más riesgo).
- **Un *Thing* por placa.** Cada placa tiene su certificado y su Shadow; un usuario tiene dos *Things*, uno por `place`.

### A.3 Diagramas de clases

#### A.3.1 Firmware de los objetos inteligentes (ESP32)

```mermaid
classDiagram
    direction LR
    class SmartObjectApp {
      +begin()
      +update(nowMs)
      -applyDesired(desired, source)
    }
    class DeviceComponent {
      <<abstract>>
      +begin()*
      +update(nowMs)*
      +fillReported(reported)*
      +applyDesired(desired, source)
      +consumeReportRequest(request) bool
      +fillConsumedDesired(desired)
      #requestReport(event, priority, origin)
      #requestConfirmation()
      #markDesiredConsumed(key)
      #commandOrigin(desired, source)$
    }
    class ReportQueue {
      +add(request)
      +popHighest(request) bool
    }
    class ShadowReporter {
      +update(nowMs)
      +requestReport()
      -publish(nowMs) bool
    }
    class ShadowTransport {
      <<abstract>>
      +publishReported(payload)*
      #handleDelta()
      #handleGetAccepted()
    }
    class ShadowClient
    class SerialShadowClient
    class WifiConnection
    class TimeSync
    class HealthMonitor
    class StatusLed
    class GasSensor {
      +gasPct() float
      +isWarmingUp() bool
    }
    class WindowActuator {
      +moveTo(open, origin) bool
    }
    class VentilationController {
      -updateAlarm()
      -enforceEdgeRule()
      -applyMode()
      -applyThresholds()
      -applyWindow()
    }
    class SettingsStore {
      +load(settings) bool
      +save(settings)
    }
    class GasIndicatorLed
    class ZoneLight
    class PresenceSensor
    class AlarmBuzzer
    class PresenceIndicatorLed
    class LightNameStore {
      +load(names) bool
      +save(names)
    }

    SmartObjectApp *-- WifiConnection
    SmartObjectApp *-- TimeSync
    SmartObjectApp *-- HealthMonitor
    SmartObjectApp *-- StatusLed
    SmartObjectApp *-- ShadowReporter
    SmartObjectApp *-- ShadowTransport
    SmartObjectApp o-- DeviceComponent : componentes de la placa
    ShadowTransport <|-- ShadowClient
    ShadowTransport <|-- SerialShadowClient
    ShadowReporter --> ShadowTransport
    ShadowReporter *-- ReportQueue
    DeviceComponent *-- ReportQueue
    DeviceComponent <|-- GasSensor
    DeviceComponent <|-- WindowActuator
    DeviceComponent <|-- VentilationController
    DeviceComponent <|-- ZoneLight
    DeviceComponent <|-- PresenceSensor
    DeviceComponent <|-- GasIndicatorLed
    DeviceComponent <|-- AlarmBuzzer
    DeviceComponent <|-- PresenceIndicatorLed
    AlarmBuzzer --> VentilationController
    PresenceIndicatorLed --> PresenceSensor
    ZoneLight --> LightNameStore : nombres en NVS
    GasIndicatorLed --> AlarmBuzzer
    VentilationController --> GasSensor
    VentilationController --> WindowActuator
    VentilationController --> SettingsStore
```

- **[lib/SmartObjectCore/](lib/SmartObjectCore/)** contiene el código común a las dos placas, sin duplicar: conexión, Shadow, reporte, log y salud. `SmartObjectApp` escribe una sola vez la secuencia de `setup()` y `loop()`; cada `main.cpp` solo declara sus componentes y sus credenciales. La librería no lee archivos de secretos: las credenciales se le pasan desde `main.cpp`.
- **[src/vent/](src/vent/)** y **[src/lights/](src/lights/)** tienen los componentes de cada placa. Agregar un sensor o actuador es escribir una clase `DeviceComponent` y sumarla al arreglo `components[]` de su `main.cpp`.
- `VentilationController` es el único que decide quién mueve la ventana (voz en `manual`, E1 en `auto`); `WindowActuator` solo obedece y confirma.
- En los entornos `*_local_test`, `SerialShadowClient` reemplaza a AWS: el mismo código se prueba por el puerto serie (B02).

#### A.3.2 Funciones Lambda

Cada Lambda separa la lógica (clases y funciones puras) de los clientes de AWS, que se crean una vez por contenedor y se inyectan; así las pruebas unitarias (B01) reemplazan DynamoDB, AWS IoT y el reloj por dobles.

```mermaid
classDiagram
    direction LR
    class ReportValidator {
      +validate(payload)
      -_check_common()
      -_check_vent()
      -_check_lights()
    }
    class ItemBuilder {
      +build(thing_parts, timestamp, reported, stored_ms) item
    }
    class DataRecorder {
      +record(payload)
    }
    DataRecorder --> ReportValidator
    DataRecorder --> ItemBuilder

    class AlarmCounter {
      +stored_alarms(thing, from_ms, to_ms)
    }
    class ShadowWriter {
      +force_auto(thing)
    }
    class GasControl {
      +handle(payload)
      -_decide(fields, action, reason)
    }
    GasControl --> AlarmCounter
    GasControl --> ShadowWriter

    class LinkRepository {
      +find_things(user_id)
      +save(user_id, code)
      +delete(user_id)
    }
    class ThingGateway {
      +exists(name)
      +get_state(name) ShadowState
      +set_desired(name, attributes)
      +wait_for(name, expected)
    }
    class ShadowState {
      +reported
      +desired
      +online
      +wanted(key)
      +offline_note()
    }
    class LinkedHandler {
      <<abstract>>
      +handle(handler_input)
      +handle_thing(handler_input, name, record)*
    }
    LinkedHandler --> LinkRepository
    LinkedHandler --> ThingGateway
    ThingGateway --> ShadowState
    LinkedHandler <|-- LightCommandHandler
    LinkedHandler <|-- WindowCommandHandler
    LinkedHandler <|-- GetGasLevelHandler
    LinkedHandler <|-- SetModeHandler
    LinkedHandler <|-- SetThresholdHandler
    LinkedHandler <|-- GetPresenceHandler
```

| Lambda | Clase | Responsabilidad |
|---|---|---|
| [data](lambda/data/lambda_function.py) | `ReportValidator` | Tipos y rangos de cada atributo según la placa; lanza `InvalidReport` con el motivo |
| | `ItemBuilder` | Clasifica (`reading` / `event`), arma `eventKey` solo en eventos, calcula `expiresAt` (TTL) |
| | `DataRecorder` | Coordina: valida, arma, `PutItem` y una línea `DATA_STORED` o `DATA_DISCARDED` |
| [control](lambda/control/lambda_function.py) | `AlarmCounter` | `Query` en `event-index` de las `gas_alarm_on` de la ventana de tiempo |
| | `ShadowWriter` | `UpdateThingShadow` con `{"desired": {"mode": "auto", "cmd_origin": "cloud"}}` |
| | `GasControl` | Decide C1 y escribe una línea `CONTROL_DECISION` |
| [skill](lambda/skill/lambda_function.py) | `LinkRepository` | Los dos ítems del usuario en `smartloft-user-thing` |
| | `ThingGateway`, `ShadowState` | `DescribeThing`, `GetThingShadow`, `UpdateThingShadow`; lectura del documento, antigüedad del último reporte y orden pendiente |
| | `LinkedHandler` y un handler por intent | Resuelve los *Things* del usuario antes de cada consulta o comando; un handler por intent |
| | `RequestTimer`, `RequestLogger` | Una línea `SKILL_REQUEST` por solicitud, con el `userId` reducido a un hash |

### A.4 Diagramas de secuencia

#### A.4.1 Consulta del sensor: "¿hay gas en la cocina?"

```mermaid
sequenceDiagram
    actor U as Usuario
    participant AX as Alexa
    participant SK as smartloft_skill_lambda
    participant DB as smartloft-user-thing
    participant SH as Shadow -vent

    U->>AX: "hay gas en la cocina"
    AX->>SK: GetGasLevel + userId
    SK->>DB: Query userId
    DB-->>SK: {vent: smartloft-739264-vent, lights: …}
    SK->>SH: GetThingShadow
    SH-->>SK: reported (gas_pct, gas_alarm, warming_up) + metadata
    alt warming_up = true
        SK-->>AX: "El sensor se está calentando…"
    else último reporte hace > 150 s
        SK-->>AX: valor + aviso de que la casa no reporta
    else
        SK-->>AX: "El índice de gas es N por ciento, sin alarma / con alarma"
    end
    AX-->>U: respuesta
```

#### A.4.2 Comando sobre un actuador: "enciende la luz de la cocina"

```mermaid
sequenceDiagram
    actor U as Usuario
    participant SK as smartloft_skill_lambda
    participant SH as Shadow -lights
    participant P2 as Placa 2
    participant R as smartloft_data_rule
    participant LD as smartloft_data_lambda
    participant DD as smartloft-data

    U->>SK: TurnOnLight(zone = kitchen)
    SK->>SH: UpdateThingShadow desired {light_kitchen: on, cmd_origin: voice}
    SH-->>P2: delta (MQTT)
    P2->>P2: LIGHT_APPLIED zone=kitchen origin=voice
    P2->>SH: reported {…, light_kitchen: on, event: light_changed, origin: voice}<br/>+ desired {cmd_origin: null}
    loop cada 0.25 s, hasta 3 s
        SK->>SH: GetThingShadow
    end
    SK-->>U: "Listo, la luz de la cocina está encendida"
    SH->>R: update/accepted
    R->>LD: thingName, timestamp, reported
    LD->>DD: PutItem (event light_changed, origin voice)
```

#### A.4.3 Almacenamiento de un dato

```mermaid
sequenceDiagram
    participant P as Placa
    participant SH as Shadow
    participant R as smartloft_data_rule
    participant LD as smartloft_data_lambda
    participant DD as smartloft-data
    participant CW as CloudWatch

    P->>SH: shadow/update con state.reported completo (seq, device_ts)
    SH->>R: update/accepted (solo si trae state.reported)
    R->>LD: thingName, timestamp (AWS), thingType, serialNumber, place, reported
    LD->>LD: ReportValidator.validate()
    alt reporte inválido o incompleto
        LD->>CW: DATA_DISCARDED reason=…
    else válido
        LD->>LD: ItemBuilder.build(): recordType, eventKey, storedTs, expiresAt
        LD->>DD: PutItem
        LD->>CW: DATA_STORED
    end
```

#### A.4.4 Regla C1: alarmas repetidas en modo manual

```mermaid
sequenceDiagram
    participant P1 as Placa 1
    participant SH as Shadow -vent
    participant RC as smartloft_control_rule
    participant LC as smartloft_control_lambda
    participant IX as event-index

    P1->>SH: reported {event: gas_alarm_on, mode: manual, seq, device_ts}
    SH->>RC: update/accepted, event = gas_alarm_on
    RC->>LC: thingName, timestamp, reported
    alt mode ≠ manual
        LC->>LC: CONTROL_DECISION action=none reason=auto_mode
    else
        LC->>IX: Query eventKey = thingName#gas_alarm_on, últimas 24 h
        IX-->>LC: alarmas guardadas (seq, deviceTs)
        LC->>LC: excluye la actual y la suma una vez
        alt total ≥ 3
            LC->>SH: UpdateThingShadow desired {mode: auto, cmd_origin: cloud}
            SH-->>P1: delta
            P1->>P1: MODE_APPLIED origin=cloud → E1 abre la ventana si el gas sigue alto
            P1->>SH: reported {event: mode_changed, origin: cloud}, luego {event: window_changed, origin: edge}
        else
            LC->>LC: CONTROL_DECISION action=none count=N
        end
    end
```

El reporte que produce la orden de la Nube trae `event = mode_changed`, que no pasa el filtro de la regla de control: no hay bucle.

Las dos secuencias siguientes ocurren dentro del objeto.

#### A.4.5 Regla E1: gas en modo automático (Edge)

```mermaid
sequenceDiagram
    participant MQ as MQ-2
    participant GS as GasSensor
    participant VC as VentilationController
    participant WA as WindowActuator
    participant SR as ShadowReporter
    participant SH as Shadow -vent

    MQ->>GS: AO sube (humo)
    GS->>GS: promedio de 1 s → gas_pct ≥ gas_high_pct
    VC->>VC: GAS_ALARM_ON (t0, millis)
    VC->>WA: moveTo(open, edge) → EDGE_ACTION
    WA-->>WA: ACTUATOR_DONE tras 400 ms (t1)
    Note over VC,WA: Respuesta Edge = t1 − t0 (A05), sin pasar por Internet
    SR->>SH: reported {event: gas_alarm_on, origin: edge, gas_alarm: true, …}
    SR->>SH: 1 s después: reported {event: window_changed, window: open, …}
    Note over SH: Las reglas de datos y de control reciben ambos reportes; en modo auto C1 no actúa
```

#### A.4.6 Operación sin conexión y reconexión

```mermaid
sequenceDiagram
    participant U as Usuario (Alexa)
    participant SH as Shadow -vent
    participant P1 as Placa 1

    Note over P1: Hotspot apagado
    P1->>P1: humo → GAS_ALARM_ON → abre la ventana (E1 sigue funcionando)
    P1--xSH: REPORT_TX_FAILED seq=n (se pierde; no hay buffer)
    U->>SH: "cambia el umbral alto a 40" → desired.gas_high_pct = 40
    Note over P1: Vuelve el hotspot
    P1->>SH: MQTT_CONNECTED → /get
    SH-->>P1: GET_RX con desired pendiente (cmd_origin = voice)
    P1->>P1: THRESHOLDS_APPLIED origin=voice y guarda en la NVS (E3)
    P1->>SH: reported completo, seq = n+k (los huecos de seq miden lo perdido)
```

#### A.4.7 Renombrar una luz (F1, nuevo)

```mermaid
sequenceDiagram
    actor U as Usuario
    participant A as Alexa
    participant S as Lambda de la skill
    participant D as DynamoDB (smartloft-user-thing)
    participant SH as Shadow (lights)
    participant P as Placa 2
    U->>A: "cambia el nombre de la luz de la sala"
    A->>S: RenameLight(zone)
    S->>D: GetItem(userId) → Thing de iluminación
    S-->>A: "¿Qué nombre le pongo?"
    U->>A: "carlos"
    A->>S: SetLightName(newName)
    S->>S: valida el nombre (largo, repetidos)
    S->>SH: UpdateThingShadow desired.light_names
    SH->>P: delta light_names
    P->>P: guarda en NVS (LightNameStore)
    P->>SH: reported.light_names + evento light_names_changed
    S-->>A: "Listo, la luz de la sala ahora se llama carlos"
```

### A.5 Lógica de control: modos, reglas y ubicación

**Modos de la ventilación:**
- **`auto`** (por defecto): la placa abre y cierra la ventana según el gas. La voz no mueve la ventana; la skill lo rechaza con una explicación.
- **`manual`**: la ventana se mueve solo por voz. Sirve cuando el usuario conoce la causa (por ejemplo, está cocinando) y no quiere que la ventana se mueva. El gas se sigue midiendo y la alarma se sigue reportando y guardando, y no se permite cerrar la ventana mientras haya alarma.

| ID | Regla | Ubicación | Justificación |
|---|---|---|---|
| E1 | En `auto`: `gas_alarm` se enciende con `gas_pct ≥ gas_high_pct` y se apaga con `gas_pct ≤ gas_low_pct` (histéresis); la ventana sigue a la alarma, con origen `edge` | Edge (placa 1) | Respuesta inmediata (≈ 400 ms del servo); sigue funcionando sin Internet; depende solo del dato local |
| E2 | Durante el calentamiento del MQ-2 (`WARMUP_MS` = 60 000 ms) no hay alarma ni acción automática | Edge | Solo la placa sabe cuándo arrancó el sensor. En A10 un arranque en frío tras 15 min apagado no mostró transitorio; los 60 s quedan como margen |
| E3 | El modo y los umbrales se guardan en la NVS al aplicarlos | Edge | Si la placa se reinicia sin Internet, E1 sigue con los últimos valores y no con los de compilación |
| C1 | Al empezar una alarma en `manual`: si hubo ≥ 3 en 24 h, volver a `auto` | Nube (Lambda de control) | Necesita el histórico de DynamoDB, que la placa no tiene; el límite se cambia sin reprogramar. Detalle: **Ricardo** |

**Descartado:** encender luces por presencia (el PIR es solo informativo); "gas → encender luces" (accionar interruptores durante una fuga es justo lo que se recomienda no hacer); detectar placas que dejaron de reportar con una Lambda programada (queda como recomendación, §8).

```mermaid
stateDiagram-v2
    [*] --> Calentando : arranque (E2)
    Calentando --> Auto : WARMUP_MS cumplido y modo guardado = auto
    Calentando --> Manual : WARMUP_MS cumplido y modo guardado = manual

    state Auto {
        [*] --> A_SinAlarma
        A_SinAlarma --> A_Alarma : gas_pct ≥ alto / abrir ventana (edge)
        A_Alarma --> A_SinAlarma : gas_pct ≤ bajo / cerrar ventana (edge)
    }
    state Manual {
        [*] --> M_SinAlarma
        M_SinAlarma --> M_Alarma : gas_pct ≥ alto / solo reporta gas_alarm_on
        M_Alarma --> M_SinAlarma : gas_pct ≤ bajo / reporta gas_alarm_off
    }

    Auto --> Manual : desired.mode = manual (voz)
    Manual --> Auto : desired.mode = auto (voz o Nube C1) / borra desired.window y aplica E1 al instante
```

**Convivencia de la voz con la lógica automática.** La skill aplica estas reglas con una respuesta explicativa (§2.12); la placa las vuelve a aplicar como **defensa en profundidad**, de modo que tampoco un `desired` publicado a mano desde el MQTT test client puede saltárselas:

| Situación | Qué hace la placa | Log |
|---|---|---|
| `window` en `auto` | Rechaza y borra `desired.window` | `COMMAND_REJECTED reason=auto_mode` |
| `window = closed` con alarma (en `manual`) | Rechaza y borra `desired.window` | `COMMAND_REJECTED reason=gas_alarm` |
| Umbrales fuera de 1–99, bajo ≥ alto o no enteros | Rechaza | `COMMAND_REJECTED reason=invalid_thresholds` |
| `mode` o `window` con un valor desconocido | Rechaza | `INVALID_VALUE` |
| `window` en `manual` sin alarma | Mueve, confirma y borra `desired.window` y `cmd_origin` | `ACTUATOR_START origin=voice` → `ACTUATOR_DONE` |
| `mode = auto` | Aplica, borra `desired.window` y E1 decide la ventana en el mismo ciclo | `MODE_APPLIED`, luego `EDGE_ACTION` si corresponde |

**C1 se vuelve a disparar a propósito.** Si después de que la Nube pone `auto` el usuario vuelve a `manual`, la siguiente alarma dentro de las mismas 24 h encuentra otra vez ≥ 3 alarmas y la Nube devuelve la ventilación a `auto`. Mientras el gas se siga repitiendo, el modo `manual` no se sostiene; es el comportamiento buscado.

### A.6 Especificación de los documentos Shadow

**Placa 1 — `smartloft-739264-vent`:**

| Atributo | Sección | Tipo | Valores válidos | Escribe |
|---|---|---|---|---|
| `gas_pct` | reported | number (1 decimal) | 0.0–100.0, índice relativo (no ppm) | Placa |
| `gas_mv` | reported | int | 0–5000 mV en AO | Placa |
| `gas_alarm` | reported | bool | Histéresis E1, en los dos modos | Placa |
| `warming_up` | reported | bool | `true` durante E2 | Placa |
| `window` | desired / reported | string | `open`, `closed`; en `desired` solo en `manual` y hasta que la placa lo aplica | Skill / placa |
| `servo_angle` | reported | int | `CLOSED_ANGLE_DEG` = 0, `OPEN_ANGLE_DEG` = 75 (medidos sobre la ventana de la maqueta, O7) | Placa |
| `mode` | desired / reported | string | `auto`, `manual` | Skill o Lambda de control / placa |
| `gas_high_pct`, `gas_low_pct` | desired / reported | int | 1–99, bajo < alto; por defecto 15 / 8 (calibración A10) | Skill / placa |
| `cmd_origin` | desired | string | `voice` (skill) o `cloud` (Lambda de control); la placa lo borra al aplicar la orden | Skill / Lambda de control |
| `event` | reported | string | `boot`, `heartbeat`, `gas_changed`, `gas_alarm_on`, `gas_alarm_off`, `window_changed`, `mode_changed`, `thresholds_changed` | Placa |
| `origin` | reported | string | Quién causó el último cambio: `boot`, `voice`, `cloud`, `edge` | Placa |
| `seq` | reported | int | Contador de reportes desde el arranque; sube en cada intento de publicar, aunque falle | Placa |
| `device_ts` | reported | int | Epoch UTC en ms (NTP); 0 mientras no hay hora | Placa |
| `buzzer` (nuevo, F4) | reported | string | `on`, `off`; solo suena en `auto` con alarma | Placa |

```json
{
  "state": {
    "desired": { "mode": "auto", "gas_high_pct": 30, "gas_low_pct": 20 },
    "reported": {
      "gas_pct": 8.4, "gas_mv": 420, "gas_alarm": false, "warming_up": false,
      "window": "closed", "servo_angle": 0,
      "mode": "auto", "gas_high_pct": 30, "gas_low_pct": 20,
      "event": "heartbeat", "origin": "boot", "seq": 1532, "device_ts": 1795862400123
    }
  }
}
```

**Placa 2 — `smartloft-739264-lights`:**

| Atributo | Sección | Tipo | Valores válidos | Escribe |
|---|---|---|---|---|
| `light_kitchen`, `light_living`, `light_desk`, `light_bathroom`, `light_bedroom` | desired / reported | string | `on`, `off` | Skill / placa |
| `presence` | reported | bool | `true` desde un movimiento hasta 10 s después del último | Placa |
| `light_names` (nuevo, F1) | desired / reported | objeto | Mismas claves que las luces; nombre de 2 a 20 caracteres, sin repetidos ni "todas" | Skill / placa (guardado en NVS) |
| `event` | reported | string | `boot`, `heartbeat`, `light_changed`, `light_names_changed`, `presence_detected`, `presence_cleared` | Placa |
| `origin`, `seq`, `device_ts`, `cmd_origin` | | | Como en la placa 1 | |

**Uso de `desired`, `reported` y `delta`:**
- La placa solo publica `reported`, con **todos** sus atributos en cada mensaje: la Lambda de datos descarta un reporte incompleto.
- **Excepción documentada:** al aplicar una orden, la placa publica en el mismo mensaje `"desired": {"window": null, "cmd_origin": null}`, solo con las claves que consumió. Así no queda un `delta` viejo que deshaga lo que hizo E1. `mode`, los umbrales y `light_*` **se quedan** en `desired`: son la configuración del usuario y la placa los recupera con `/get` después de reiniciarse.
- Cada `delta` trae `version`; uno repetido o anterior se descarta (`STALE_IGNORED`), como en la P3.
- **Cómo se evitan los bucles:** la placa nunca reporta un cambio que no ocurrió; el reporte que produce una orden de la Nube trae `event = mode_changed`, que no pasa el filtro de la regla de control (`event = gas_alarm_on`).

### A.7 Frecuencia de reporte y consumo de mensajes

| Placa | Por evento | Heartbeat | Mínimo entre mensajes |
|---|---|---|---|
| 1 | Cambio de alarma, ventana, modo o umbrales; `gas_pct` varía ≥ 3 puntos (`gas_changed`) | 60 s | 1 s |
| 2 | Cambio de una luz; `presence_detected`; `presence_cleared` | 60 s | 1 s |

- **Eventos simultáneos.** Los eventos distintos que ocurren dentro del mismo segundo se encolan y salen uno por segundo, primero el de mayor prioridad (alarma > ventana > modo > umbrales > `gas_changed`). Cuando la Nube pone `auto` y E1 abre la ventana, salen `mode_changed` (origen `cloud`) y, un segundo después, `window_changed` (origen `edge`): la Lambda de datos guarda los dos (§4.4, D-01).
- **El mismo evento repetido se agrupa:** "apaga todas las luces" produce un solo `light_changed`.
- **Muestreo del MQ-2:** cada 50 ms, promedio de 1 s (20 muestras); la histéresis usa el promedio.
- **Justificación:** el gas cambia en segundos y un umbral de 3 puntos filtra el ruido del sensor (en aire limpio, 720 muestras planas en 4.4 %, A10) sin perder una subida real; las luces y el PIR solo cambian por acciones de personas.
- **Volumen en reposo:** 1 mensaje por minuto por placa ≈ 2 × 1440 = 2880 mensajes por día. El volumen real, con eventos, sale de A08 y alimenta el cálculo de costo (B04).

### A.8 Modelo de datos de DynamoDB

Región `us-east-2`, capacidad **on-demand**. Definición completa en [aws/dynamodb-tables.md](aws/dynamodb-tables.md).

**`smartloft-user-thing`** — qué *Things* tiene cada usuario de Alexa:

| Atributo | Tipo | Clave | Ejemplo |
|---|---|---|---|
| `userId` | S | Partición | `amzn1.ask.account.…` |
| `place` | S | Ordenamiento | `home` / `vent` / `lights` |
| `thingName` | S | | `smartloft-739264-vent` |
| `homeCode` | S | | `739264` |
| `linkedAt` | S | | `2026-11-24T05:57:12+00:00` |

**`smartloft-data`** — lecturas y eventos de las placas:

| Atributo | Tipo | Clave / nota |
|---|---|---|
| `thingName` | S | **Partición**: distingue los datos por *Thing* |
| `timestamp` | N | **Ordenamiento**: `timestamp()` de la regla, ms, reloj de AWS |
| `thingType`, `serialNumber`, `place` | S | Del tema MQTT |
| `recordType` | S | `reading` (`heartbeat`, `gas_changed`) o `event` |
| `event`, `origin` | S | Qué pasó y quién lo causó (RF12) |
| `eventKey` | S | `<thingName>#<event>`, **solo en eventos** → índice disperso |
| `gasPct`, `gasMv`, `gasAlarm`, `warmingUp`, `window`, `servoAngle`, `mode`, `gasHighPct`, `gasLowPct` | N / BOOL / S | Ítems de `vent` |
| `lightKitchen`, `lightLiving`, `lightDesk`, `lightBathroom`, `lightBedroom`, `presence` | S / BOOL | Ítems de `lights` |
| `lightNames` (nuevo) | M | Ítems de `lights`; evento `light_names_changed` |
| `buzzer` (nuevo) | S | Ítems de `vent` |
| `seq`, `deviceTs`, `storedTs` | N | Integridad y latencia (A08) |
| `expiresAt` | N | **TTL** (epoch en s): lecturas 30 días, eventos 365 días |

**Índice secundario global `event-index`:** partición `eventKey`, ordenamiento `timestamp`, proyección ALL. Como solo los eventos tienen `eventKey`, el índice no carga los heartbeats.

| # | Patrón de acceso | Consulta | Lo usa |
|---|---|---|---|
| P1 | Registros de un *Thing* en un rango | `thingName = :t AND #ts BETWEEN :a AND :b` | Mockups (curva de gas, uso de luces), A08 |
| P2 | Eventos de un tipo en un rango | `event-index`: `eventKey = :k AND #ts BETWEEN :a AND :b` | **C1** (alarmas de 24 h), mockups de alarmas y presencia |
| P3 | Últimos N registros de un *Thing* | `thingName = :t`, `ScanIndexForward = false`, `Limit = N` | Demo, depuración |
| P4 | *Things* de un usuario | `smartloft-user-thing`: `userId = :u` | Skill |

**Decisiones:**
- **Por qué `thingName` + `timestamp`:** todas las consultas son "un *Thing* en un rango de tiempo"; las placas reportan como mucho uno por segundo, así que la clave no se repite.
- **Por qué un índice disperso:** C1 y los mockups preguntan por **eventos** de un tipo (alarmas, cambios de luz); con `eventKey` solo en eventos, esa consulta no recorre las ~1440 lecturas diarias de cada placa.
- **Por qué TTL distinto:** las lecturas sirven para la curva reciente (30 días); los eventos alimentan los reportes de tendencia (365 días). Limita el volumen almacenado.
- `timestamp` es palabra reservada de DynamoDB: en expresiones escritas a mano se usa `#ts`. Ninguna Lambda hace `Scan`.

### A.9 Reglas de AWS IoT y funciones Lambda

SQL versión 2016-03-23. Las dos reglas escuchan `update/accepted`: solo los reportes que el servicio del Shadow ya aceptó. Exportadas en [aws/iot-rules.md](aws/iot-rules.md).

**`smartloft_data_rule` → `smartloft_data_lambda`**

```sql
SELECT topic(3) AS thingName,
       timestamp() AS timestamp,
       substring(topic(3), 0, 9) AS thingType,
       substring(topic(3), 10, 16) AS serialNumber,
       substring(topic(3), 17) AS place,
       state.reported AS reported
FROM '$aws/things/+/shadow/update/accepted'
WHERE substring(topic(3), 0, 9) = 'smartloft'
  AND NOT isUndefined(state.reported)
```

**`smartloft_control_rule` → `smartloft_control_lambda`**

```sql
SELECT topic(3) AS thingName,
       timestamp() AS timestamp,
       state.reported AS reported
FROM '$aws/things/+/shadow/update/accepted'
WHERE substring(topic(3), 0, 9) = 'smartloft'
  AND NOT isUndefined(state.reported)
  AND state.reported.event = 'gas_alarm_on'
```

| Función | Disparador | Responsabilidad | Recursos | Permisos mínimos |
|---|---|---|---|---|
| `smartloft_data_lambda` | `smartloft_data_rule` (cada reporte) | Validar, descartar, clasificar, enriquecer y guardar (RF11, RF12) | `smartloft-data` | `dynamodb:PutItem` |
| `smartloft_control_lambda` | `smartloft_control_rule` (solo `gas_alarm_on`) | C1 (RF13) | `event-index`; Shadow `-vent` | `dynamodb:Query` en el índice; `iot:UpdateThingShadow` en `thing/smartloft-*-vent` |
| `smartloft_skill_lambda` | Alexa Skills Kit (Skill ID verificado) | Vinculación, consultas, comandos, modo, umbrales, convivencia | `smartloft-user-thing`; Shadows `smartloft-*` | `dynamodb:Query/PutItem/DeleteItem`; `iot:DescribeThing/GetThingShadow/UpdateThingShadow` |

**Validación de la Lambda de datos.** Todos los atributos de la placa tienen que estar presentes (contrato V1) con su tipo y rango: `seq` y `device_ts` enteros ≥ 0; `event` y `origin` de su lista; `gas_pct` 0–100; `gas_mv` 0–5000; `window`, `mode`, luces de sus valores; umbrales 1–99 con bajo < alto; `presence` y `gas_alarm` booleanos. Si algo falla, el reporte no se guarda y se registra `DATA_DISCARDED` con el motivo.

**Cómo se evitan los bucles:**

| Trampa | Cómo se evita |
|---|---|
| La Lambda de control escribe `desired` → AWS publica otro `update/accepted` | Las dos reglas exigen `NOT isUndefined(state.reported)`: un mensaje solo con `desired` no pasa |
| Los heartbeats repiten `gas_alarm = true` mientras dura la alarma | La regla de control filtra por **evento** (`gas_alarm_on`), que aparece una sola vez por alarma, y no por estado |
| La placa reporta el cambio que pidió la Nube | Ese reporte trae `event = mode_changed`, que no pasa el filtro |
| Un `desired.window` viejo deshace lo que hizo E1 | La placa borra `desired.window` al aplicarlo y al pasar a `auto` (§2.7) |

**Carrera entre reglas.** Las dos reglas se disparan en paralelo con el mismo mensaje, así que cuando corre la Lambda de control la alarma actual puede estar guardada o no. Cuenta las alarmas guardadas por su par (`seq`, `deviceTs`), excluye la actual y la suma una vez.

**Configuración** (`GAS_EVENTS_LIMIT = 3`, `GAS_EVENTS_WINDOW_H = 24`, nombres de tablas e índice, endpoint) en variables de entorno: el límite de C1 se cambia sin reprogramar nada.

### A.10 Vinculación usuario ↔ Things

Las dos placas imprimen `LINK_CODE 739264` al arrancar y su *Thing* se llama `smartloft-<código>-vent` o `smartloft-<código>-lights` ([config_common.h](include/config_common.h), [config_vent.h](include/config_vent.h), [config_lights.h](include/config_lights.h)).

| Operación | Qué hace la skill |
|---|---|
| Vincular la casa ("vincula mi casa con el código 739264") | Valida 6 dígitos sin 0 inicial y guarda solo el ítem `place = home` (F2, §2.6); quita los productos de otra casa |
| Vincular un producto ("vincula la iluminación") | Comprueba con `DescribeThing` que exista su *Thing* y guarda el ítem `place = lights` o `place = vent` |
| Desvincular un producto / la casa | Borra ese ítem / todos los ítems del usuario |
| Cualquier consulta o comando | `LinkedHandler` busca los *Things* del `userId`; sin vinculación, responde cómo vincular |

Un mismo usuario solo actúa sobre sus *Things*; dos usuarios con códigos distintos no se mezclan (A01, con los *Things* de prueba `smartloft-518306-*`). El `userId` completo no se escribe en los logs: se registra un hash de 10 caracteres.

### A.11 Diseño de la skill de Alexa

- **Nombre de invocación:** `monoambiente inteligente` (Spanish US). Modelo exportado en [alexa/interaction-model.es-US.json](alexa/interaction-model.es-US.json).
- **Endpoint:** ARN de `smartloft_skill_lambda`, en la cuenta de AWS del grupo (no Alexa-hosted).
- **Sin cambios en las reglas SQL** respecto a la P4: `state.reported` completo ya incluye `light_names` y `buzzer`, que la Lambda de datos valida y guarda.

| Intent | Slots | Frases de ejemplo |
|---|---|---|
| `LinkThing` | `code` (AMAZON.NUMBER) | "vincula mi casa con el código {code}", "cambia mi casa al código {code}" |
| `UnlinkThing` | — | "desvincula mi casa" |
| `TurnOnLight` / `TurnOffLight` | `zone` (`ZoneType`) | "enciende la luz de la {zone}", "apaga la luz del {zone}", "apaga todas las luces" |
| `GetLightState` | `zone` (`ZoneType`) | "está encendida la luz de la {zone}", "cómo está la luz de la {zone}" |
| `OpenWindow` / `CloseWindow` | — | "abre la ventana", "cierra la ventana" |
| `GetWindowState` | — | "cómo está la ventana", "está abierta la ventana" |
| `GetGasLevel` | — | "hay gas en la cocina", "hay humo en la cocina" |
| `SetMode` | `mode` (`ModeType`) | "activa el modo {mode}", "pon la ventilación en {mode}" |
| `GetMode` | — | "en qué modo está la ventilación" |
| `SetThreshold` | `level` (`LevelType`), `value` (AMAZON.NUMBER) | "cambia el umbral {level} a {value} por ciento" |
| `GetThresholds` | — | "cuáles son los umbrales de gas" |
| `GetPresence` | — | "hay alguien en la puerta", "hay alguien en la entrada" |
| `LinkProduct` / `UnlinkProduct` (nuevos, F2) | `product` (`ProductType`) | "vincula la iluminación", "desvincula la ventilación" |
| `ListDevices` (nuevo, F2) | — | "qué dispositivos tengo" |
| `RenameLight` → `SetLightName` (nuevos, F1) | `zone` (`ZoneType`) → `newName` (AMAZON.SearchQuery) | "cambia el nombre de la luz de la {zone}" → "el nuevo nombre es {newName}" |
| `ResetLightNames` (nuevo, F1) | — | "vuelve a los nombres de fábrica" |
| Ayuda, Cancelar, Detener, Fallback, NavigateHome | — | — |

| Tipo de slot | Valores (id → frases) |
|---|---|
| `ZoneType` | `kitchen` → cocina; `living` → sala, sala de estar, living; `desk` → escritorio; `bathroom` → baño; `bedroom` → habitación, dormitorio, cuarto; `all` → todas, toda la casa |
| `ModeType` | `auto` → automático; `manual` → manual |
| `ProductType` (nuevo) | `lights` → iluminación, luces; `vent` → ventilación, ventana, sensor de gas |
| `LevelType` | `high` → alto, de alarma; `low` → bajo, de cierre |

**Convivencia y respuestas** (la placa repite las mismas reglas, §2.6):

| Situación | Respuesta | ¿Escribe `desired`? |
|---|---|---|
| "abre/cierra la ventana" en `auto` | "La ventilación está en modo automático. Si quieres manejar la ventana, di: activa el modo manual." | No |
| "cierra la ventana" con alarma | "No puedo cerrarla: el índice de gas es N por ciento, por encima del umbral de M." | No |
| Ventana en `manual`, sin alarma | Escribe y espera la confirmación en `reported` (hasta 3 s): "Listo, la ventana está abierta." | Sí |
| Umbral fuera de 1–99, o bajo ≥ alto | "El umbral tiene que ser un número entero entre 1 y 99 por ciento." / "El umbral bajo tiene que ser menor que el alto…" | No |
| "¿hay gas?" durante el calentamiento | "El sensor se está calentando; todavía no hay lecturas confiables." | — |
| Placa sin reportar > 150 s | Avisa que la casa no se reporta y que la orden se aplicará al reconectar | Sí |
| Sin confirmación en 3 s | "Envié la orden, pero todavía no recibo la confirmación. Pregúntame en unos segundos." | Sí |

### A.12 Diseño de reportes (mockups)

Cuatro reportes para la toma de decisiones, construidos solo con los datos de `smartloft-data`. Cada elemento del mockup indica, en un recuadro punteado, la consulta que lo alimenta. En la P4 los números eran ilustrativos; en el proyecto final los reportes se implementaron en el dashboard (§2.7, §3.6). Fuentes en [docs/mockups/](docs/mockups/README.md).

| Mockup | Decisión que apoya | Datos (patrones de §2.9) |
|---|---|---|
| **Seguridad de gas** (7 días): alarmas por día, duración de cada apertura, pico de `gasPct`, origen de cada apertura | ¿Hay una fuga recurrente? ¿Revisar la instalación? ¿Los umbrales están bien? | P2 `gas_alarm_on/off`, `window_changed`, `mode_changed`; P1 pico de `gasPct` |
| **Uso de luces por zona** (horas encendidas por día) | Qué zona queda encendida sin uso (ahorro) | P2 `light_changed`, sumando intervalos on → off |
| **Actividad en la entrada** (detecciones por día × franja horaria) | Horarios de ocupación; movimiento cuando la casa debería estar vacía | P2 `presence_detected`; P3 última detección |
| **Modo de la ventilación** (tiempo en `manual` vs `auto`; veces que la Nube volvió a `auto`) | ¿La ventilación queda en manual demasiado tiempo? ¿Cuántas veces intervino C1? | P2 `mode_changed` con su `origin` |

![Seguridad de gas](docs/mockups/01_seguridad_gas.png)

![Uso de luces por zona](docs/mockups/02_uso_luces.png)

![Actividad en la entrada](docs/mockups/03_actividad_entrada.png)

![Modo de la ventilación](docs/mockups/04_modo_ventilacion.png)

---

## 9. Anexos

- Evidencias del proyecto final: [docs/evidencias_pf/](docs/evidencias_pf/)
- Esquemáticos: [docs/img/esquematico_vent.svg](docs/img/esquematico_vent.svg), [docs/img/esquematico_lights.svg](docs/img/esquematico_lights.svg)
- Mockups de la P4: [docs/mockups/](docs/mockups/)
- Dashboard: [reports/dashboard.html](reports/dashboard.html)
