# HIRIDUST 1 - Firmware SDS026-F

Firmware para una estación estática de monitoreo ambiental basada en ESP32. Integra dos sensores de material particulado, almacenamiento en tarjeta SD, pantalla OLED, telemetría celular mediante SIM7600 y administración local de archivos por WiFi.

## Estado del firmware

- Plataforma: **ESP32 Dev Module**
- Sketch principal: `HIRI_PR0_FINAL_V01_SDS026_ESTATIC.ino`
- Versión: **Pro V0.1.27R**
- Dispositivo: **HIRIDUST 1**
- `DEVICE_ID_STR`: `1`
- Prefijo de archivos: `/HIRIPDUST`
- Red WiFi local: `HIRIDUST_1`
- Clave WiFi predeterminada: `12345678`
- APN celular: `flolive.net`
- API: `http://api-sensores.cmasccp.cl/insertarMedicion`

La inserción se realiza por **HTTP normal**, no por HTTPS.

## Sensores

### Plantower PMS5003

El Plantower se conecta por puerto serie a 9600 baudios y entrega:

- PM1.0
- PM2.5
- PM10
- Temperatura y humedad, cuando el modelo instalado incluye estos datos

El Plantower no entrega PM100 en este firmware.

### SDS026-F

El SDS026-F se conecta a `Serial2` a 9600 baudios. El firmware lo consulta cada segundo mediante Modbus RTU, usando la dirección de esclavo `1`.

Entrega tres mediciones independientes:

- PM2.5
- PM10
- PM100

Los valores del SDS026-F no reemplazan las variables del Plantower. Ambos sensores se registran y muestran por separado.

### Otros sensores y módulos

- DFRobot MultiGas I2C para concentración de gas/SO2
- SHT4x, con soporte alternativo para SHT31, para temperatura y humedad
- RTC para fecha y hora
- SIM7600 para red celular y GNSS
- Lectura de voltaje de batería
- ENS160 deshabilitado en esta variante; TVOC y eCO2 se envían como datos no disponibles

## Pantalla OLED

El menú principal contiene:

1. `PM2.5`: pantalla del Plantower con PM1.0, PM2.5 y PM10.
2. `SDS026`: pantalla con PM2.5, PM10 y PM100 del SDS026-F.
3. `TEMPERATURA`
4. `HUMEDAD`
5. `EMPEZAR MUESTREO`
6. `OPCIONES`

El modo debug también mantiene separados los datos del Plantower y del SDS026-F.

Durante el arranque se revisan I2C, OLED, SD, RTC, SHT4x, SHT31, SDS026 y sensor de gas. El estado de cada componente se muestra como `OK` o `FAIL`.

## Conexiones principales

```text
SIM7600 TX:        GPIO27
SIM7600 RX:        GPIO26
SIM7600 PWRKEY:    GPIO4
SIM7600 DTR:       GPIO32
SIM7600 FLIGHT:    GPIO25

Plantower RX ESP32: GPIO18
Plantower TX ESP32: GPIO5

SDS026 TX -> ESP32 RX2: GPIO23
SDS026 RX -> ESP32 TX2: GPIO19

Batería ADC:       GPIO35
Power:             GPIO33
NeoPixel:          GPIO12
Botón 1:           GPIO39
Botón 2:           deshabilitado (-1)
Alimentación I2C:  GPIO0

SD HSPI SCLK:      GPIO14
SD HSPI MISO:      GPIO2
SD HSPI MOSI:      GPIO15
SD HSPI CS:        GPIO13
```

El botón en GPIO39 es activo en nivel bajo y requiere la resistencia externa correspondiente a la placa.

## Configuración predeterminada

```text
Guardado en SD:          cada 180 s
Envío HTTP:              cada 300 s
Timeout HTTP:            15 s
OLED auto-off:           desactivado
NeoPixel:                activado, brillo 50 %
Inicio automático:       activado
Modo debug automático:   activado
GNSS:                    desactivado
Reinicio programado:     cada 3 horas
```

La configuración se guarda en la memoria no volátil del ESP32 mediante `Preferences`.

## Telemetría HTTP

Para HIRIDUST 1 se utiliza este mapeo:

```text
idsSensores=1135,1136,1136,1137,1137,1137,1137,1137,1138,1139,1139,1139,1139,1139,1141,1141,1199,1199,1199
idsVariables=53,54,55,11,12,15,45,46,4,3,6,7,8,9,3,6,8,9,56
```

El parámetro `valores` contiene exactamente 19 posiciones:

| Posición | Dato | Sensor asociado |
|---:|---|---:|
| 1 | SO2/gas (ppm) | 1135 |
| 2 | TVOC (ppb) | 1136 |
| 3 | eCO2 (ppm) | 1136 |
| 4 | Latitud | 1137 |
| 5 | Longitud | 1137 |
| 6 | Intensidad de señal | 1137 |
| 7 | Velocidad (km/h) | 1137 |
| 8 | Satélites | 1137 |
| 9 | Voltaje de batería (V) | 1138 |
| 10 | Temperatura Plantower (°C) | 1139 |
| 11 | Humedad Plantower (%) | 1139 |
| 12 | Plantower PM1.0 (µg/m³) | 1139 |
| 13 | Plantower PM2.5 (µg/m³) | 1139 |
| 14 | Plantower PM10 (µg/m³) | 1139 |
| 15 | Temperatura SHT (°C) | 1141 |
| 16 | Humedad SHT (%) | 1141 |
| 17 | SDS026 PM2.5 (µg/m³) | 1199 |
| 18 | SDS026 PM10 (µg/m³) | 1199 |
| 19 | SDS026 PM100 (µg/m³) | 1199 |

Los valores no disponibles se representan con `-1`. Por ejemplo, TVOC y eCO2 permanecen en `-1` porque el ENS160 está deshabilitado. Las tres últimas posiciones siempre están reservadas para el SDS026-F.

Ejemplo de la parte final de un envío:

```text
...,33,59,69,-1,-1,44,85,167
```

En este ejemplo, `33,59,69` son PM1.0, PM2.5 y PM10 del Plantower; `44,85,167` son PM2.5, PM10 y PM100 del SDS026-F.

## Registro en tarjeta SD

El archivo diario se genera con el formato:

```text
/hiripro1_DD_MM_YYYY.csv
```

Cabecera CSV:

```text
ts_ms,time,gpsDate,lat,lon,alt,spd_kmh,pm1,pm25,pm10,pmsTempC,pmsHum,rtcTempC,batV,csq,sats,hdop,xtra_ok,sht4xTempC,sht4xHum,resetReason,pm100,gasPpm,tvoc,eco2,aqi,notas
```

La columna `pm100` corresponde al SDS026-F. Los datos PM2.5 y PM10 del SDS026-F se transmiten por HTTP, pero la estructura CSV actual solo agrega su PM100.

Archivos auxiliares:

- `/errors_h1.csv`: errores del sistema.
- `/failed_h1.csv`: transmisiones HTTP fallidas.

## WiFi SD

El modo WiFi SD crea la red `HIRIDUST_1` y habilita un gestor web local para:

- listar archivos;
- descargar y subir archivos;
- renombrar archivos;
- eliminar archivos.

También incluye un portal cautivo DNS para facilitar el acceso desde un computador.

## Archivos principales

- `HIRI_PR0_FINAL_V01_SDS026_ESTATIC.ino`: estados globales, inicialización, sensores, módem y tareas periódicas.
- `PMSandSensorEXTRA.ino`: lectura del Plantower y consulta Modbus del SDS026-F.
- `ui.ino`: pantallas OLED, menús, modo debug y botones.
- `http.ino`: envío HTTP mediante comandos AT del SIM7600.
- `sd_card.ino`: CSV, errores y transmisiones fallidas.
- `config.h` y `config.ino`: pines y configuración persistente.
- `gps.ino`: GNSS y procesamiento NMEA.
- `wifi.ino`: punto de acceso y gestor de archivos SD.
- `rtc.ino`: reloj y sincronización.
- `serial_commands.ino`: consola de configuración.
- `helpers.ino`: utilidades compartidas.
- `animacion.ino`: animación de inicio.

## Compilación y carga

Desde la raíz del proyecto:

```bash
arduino-cli compile --fqbn esp32:esp32:esp32 .
arduino-cli upload -p COM5 --fqbn esp32:esp32:esp32 .
```

Se debe reemplazar `COM5` por el puerto del ESP32.


## Licenciamiento propuesto — en revisión

El esquema descrito en
[`LICENCIAMIENTO_PROPUESTO.md`](LICENCIAMIENTO_PROPUESTO.md) es una **propuesta
en revisión**. Todavía no constituye una política institucional aprobada ni una
concesión definitiva de licencia. Debe ser validado por las unidades jurídica
y de transferencia tecnológica de la Universidad del Desarrollo antes de su
adopción.

El archivo [`LICENSE`](LICENSE) existente (CC BY-NC 4.0) no se modifica y sigue
vigente mientras la revisión no concluya.

Mientras esa revisión no termine, no debe asumirse que los logos, marcas,
código, documentación o datos de este repositorio pueden reutilizarse bajo las
licencias propuestas.

**Aviso de uso:** los diseños, prototipos, software y firmware de este proyecto
se proporcionan tal como están y sin garantía, conforme a la licencia
aplicable. Su publicación no constituye certificación de seguridad,
rendimiento ni idoneidad para un uso particular. Quien fabrique, modifique,
integre u opere estos materiales fuera de una actividad expresamente
supervisada por C+/UDD debe realizar su propia evaluación técnica, de
seguridad y regulatoria. Este aviso no agrega restricciones a los derechos
concedidos por la licencia abierta.
