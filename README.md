# ServosC firmware

Firmware de la app **ServosC** para controlar un brazo de 4 servos.

| Carpeta | Placa | Conexión |
|---|---|---|
| `servosc_arduino` | Arduino Uno / Nano | Bluetooth HC-05 / HC-06 (D10/D11, 9600 baudios) |
| `servosc_esp32` | ESP32 / ESP32-S3 | WiFi propio `GarraRobotica` → http://192.168.4.1 (sin librerías externas: PWM LEDC) |

Los pines de los servos se cambian desde la app sin volver a subir el código
(se guardan en la EEPROM o en la memoria NVS).

## Releases

Al publicar una etiqueta `v*`, GitHub Actions compila con `arduino-cli` y sube al release:

- `servosc_avr.hex`: Arduino Uno / Nano
- `servosc_esp32.bin`, `servosc_esp32s3.bin`: imagen completa desde la dirección 0x0
- `modules.json`: catálogo con tamaño y SHA-256 de cada archivo

La app lee `releases/latest/download/modules.json`, descarga el módulo que necesita
y lo sube a la placa por USB OTG.