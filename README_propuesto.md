# Mini Sistema Domótico Inteligente — ESP32

Proyecto de Ingeniería Electrónica · Universidad Nacional de Colombia · Emerson Camilo Ruiz Yela.

## Descripción
Automatización de iluminación, ventilación, acceso y alarma mediante ESP32, con pantalla OLED, monitor serial y panel HTTP local con datos JSON.

## Documentación y demostración
- [Informe técnico del firmware](docs/Informe_Firmware_ESP32.pdf)
- [Presentación PDF](docs/Sustentacion_Sistema_Domotico.pdf)
- [Presentación interactiva](docs/Sustentacion_Interactiva.pptx)
- [Video del prototipo](media/Demostracion_Prototipo.mp4)
- [Simulador HTML](simulacion/index.html) (descargar y abrir en el navegador).

## Firmware
El código de aplicación utiliza Arduino sobre ESP-IDF/FreeRTOS, con `setup()`, `loop()`, temporización mediante `millis()` e interrupción PIR. Las tareas explícitas y deadlines del informe son una propuesta, no mediciones verificadas. El simulador es un modelo teórico.

| Periférico | GPIO |
|---|---|
| DHT11 | 4 |
| LDR | 34 |
| PIR | 13 |
| Reed | 14 |
| LED | 25 |
| Ventilador | 26 |
| Buzzer | 27 |
| Servo | 18 |
| OLED I2C | 21 / 22 |

## Compilación
Abrir la carpeta del repositorio en VS Code con PlatformIO. Revisar `platformio.ini` y las dependencias instaladas.

```sh
pio run
pio run -t upload
pio device monitor
```

No publicar credenciales Wi-Fi. El panel HTTP no tiene autenticación; usar únicamente una red de laboratorio. Las cargas de 12 V requieren etapa de potencia y tierra común.
