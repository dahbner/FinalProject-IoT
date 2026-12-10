# Tablas de DynamoDB

Región `us-east-2`, capacidad **on-demand** (se paga por solicitud; a este volumen son centavos al mes).

## `smartloft-user-thing`: qué casa y qué productos vinculó cada usuario de Alexa

| Propiedad | Valor |
|---|---|
| Clave de partición | `userId` (String): el `context.System.user.userId` que envía Alexa |
| Clave de ordenamiento | `place` (String): `home`, `lights` o `vent` |
| Otros atributos | `homeCode` (S), `linkedAt` (S, ISO 8601 en UTC); `thingName` (S) solo en los productos |

Iluminación y ventilación son **productos separados** (F2). Primero se registra la casa ("vincula mi casa con el código 739264") y después cada producto que el usuario tenga ("vincula la iluminación", "vincula la ventilación"). Un producto aparece en la tabla solo después de vincularlo, y solo si su Thing existe en IoT Core:

```json
{ "userId": "amzn1.ask.account.…", "place": "home",   "homeCode": "739264", "linkedAt": "2026-12-10T12:00:00+00:00" }
{ "userId": "amzn1.ask.account.…", "place": "lights", "thingName": "smartloft-739264-lights", "homeCode": "739264", "linkedAt": "2026-12-10T12:01:00+00:00" }
```

| Operación | Cuándo | Método |
|---|---|---|
| `Query userId = :u` | En cada intent: casa registrada y productos vinculados (patrón P4) | `LinkRepository.find_links()` |
| `PutItem` | Al registrar la casa, o al vincular un producto | `save_home()`, `save_product()` |
| `DeleteItem` | Al desvincular un producto, al cambiar de casa (productos de la casa anterior) o al desvincular todo | `delete()`, `delete_all()` |

Los nombres de las luces **no** se guardan en esta tabla: viven en el Shadow `-lights` (`light_names`), la placa los guarda en NVS y la Lambda de datos los copia en cada ítem de `smartloft-data` (`lightNames`).

## `smartloft-data`: lecturas y eventos de las placas

| Propiedad | Valor |
|---|---|
| Clave de partición | `thingName` (String) |
| Clave de ordenamiento | `timestamp` (Number): `timestamp()` de la regla, ms, reloj de AWS |
| Índice secundario global | `event-index`: PK `eventKey` (String), SK `timestamp` (Number), proyección ALL |
| TTL | Atributo `expiresAt` (epoch en segundos): lecturas 30 días, eventos 365 días |

| Atributo | Tipo | Notas |
|---|---|---|
| `thingType`, `serialNumber`, `place` | S | Del tema MQTT (`smartloft`, `739264`, `vent`) |
| `recordType` | S | `reading` (`heartbeat`, `gas_changed`) o `event` (el resto) |
| `event`, `origin` | S | `origin` = quién causó el último cambio: `voice`, `cloud`, `edge`, `boot` (RF12) |
| `eventKey` | S | `<thingName>#<event>`, **solo en eventos**: el índice es disperso y no carga las lecturas |
| `gasPct` (N), `gasMv` (N), `gasAlarm` (BOOL), `warmingUp` (BOOL), `window` (S), `servoAngle` (N), `mode` (S), `gasHighPct` (N), `gasLowPct` (N), `buzzer` (S: `on`/`off`) | | Ítems de `vent` |
| `lightKitchen`, `lightBedroom`, `lightLiving`, `lightBathroom`, `lightDesk` (S), `presence` (BOOL), `lightNames` (M: clave del Shadow de cada luz → nombre vigente) | | Ítems de `lights`. Los ítems de la P4 conservan `lightDining`, sin `lightDesk` ni `lightNames` |
| `seq`, `deviceTs`, `storedTs` | N | Integridad (`seq`) y latencia (`storedTs − timestamp`, `storedTs − deviceTs`) |

`timestamp` es palabra reservada de DynamoDB: en expresiones escritas a mano se usa `#ts` con `ExpressionAttributeNames`.

### Patrones de acceso

| # | Patrón | Consulta | Lo usa |
|---|---|---|---|
| P1 | Registros de un Thing en un rango | `thingName = :t AND #ts BETWEEN :a AND :b` | Mockups (curva de gas, uso de luces), prueba A08 |
| P2 | Eventos de un tipo en un rango | `event-index`: `eventKey = :k AND #ts BETWEEN :a AND :b` | C1 (alarmas de 24 h), mockups de alarmas y presencia |
| P3 | Últimos N registros de un Thing | `thingName = :t`, `ScanIndexForward = false`, `Limit = N` | Demo y depuración |
| P4 | Things de un usuario | `smartloft-user-thing`: `userId = :u` | Skill |

Ninguna Lambda hace `Scan`.
