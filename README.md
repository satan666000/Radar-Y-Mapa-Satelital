# 🛰️ ESP32 Satellite Tracker & Ham Radio Station Monitor

[![Platform](https://img.shields.io/badge/Platform-ESP32-00979D?style=for-the-badge&logo=espressif&logoColor=white)](https://www.espressif.com/)
[![Framework](https://img.shields.io/badge/Framework-Arduino-00979D?style=for-the-badge&logo=arduino&logoColor=white)](https://www.arduino.cc/)
[![Language](https://img.shields.io/badge/Language-C++17-00599C?style=for-the-badge&logo=cplusplus&logoColor=white)](https://isocpp.org/)
[![RTOS](https://img.shields.io/badge/RTOS-FreeRTOS-2E8B57?style=for-the-badge&logo=linux&logoColor=white)](https://www.freertos.org/)
[![Display](https://img.shields.io/badge/Display-ILI9341%20%7C%20XPT2046-FF6F00?style=for-the-badge)](https://cdn-shop.adafruit.com/datasheets/ILI9341.pdf)
[![TLE Source](https://img.shields.io/badge/TLE%20Data-CelesTrak-1E88E5?style=for-the-badge)](https://celestrak.org/)
[![License](https://img.shields.io/badge/License-MIT-green?style=for-the-badge)](LICENSE)

Firmware de código abierto para **ESP32** diseñado para radioaficionados y entusiastas del monitoreo satelital. Calcula órbitas en tiempo real mediante propagación **SGP4**, descarga elementos orbitales (TLE) desde **CelesTrak**, muestra la posición en un mapamundi y un radar de horizonte local con soporte **GPS**, e integra módulos de **clima** y **condiciones de propagación en HF / solar**.

---

## ✨ Características Principales

* **Rastreo Orbital en Tiempo Real (SGP4):** Cálculo local de latitud, longitud, altitud, distancia, azimut y elevación usando elementos TLE actualizados automáticamente cada 6 horas desde CelesTrak (con validación de checksum y frescura de hasta 14 días).
* **Catálogo de Satélites Preconfigurado:** Incluye datos nominales de frecuencias de subida/bajada y subtonos CTCSS para satélites FM, lineales inversores y estaciones espaciales:
  * **Estaciones y Telescopios:** ISS (25544), Tiangong (48274), Hubble (20580).
  * **Satélites FM / Repetidores:** SO-50, AO-91, AO-123, PO-101.
  * **Transpondedores Lineales / Geoestacionarios:** JO-97, FO-29, AO-73, RS-44, QO-100.
  * **Personalizable:** Soporte para agregar un satélite extra mediante ID NORAD (`EXTRA_NORAD` en `config.h`).
* **Radar Polar y Mapamundi:**
  * Proyección en mapa mundial con ícono satelital y ubicación del observador.
  * Radar polar de horizonte sin parpadeo (renderizado *off-screen* con `GFXcanvas16`) que muestra dirección (N/S/E/O) y elevación.
  * **Alertas de Pase Local:** Notificación visual en pantalla y salida por puerto serie cuando un satélite supera los `10°` de elevación sobre el horizonte local (con histéresis de reinicio a `5°`).
* **Soporte GPS Inteligente:** Detección automática de módulo GPS UART con auto-ajuste de velocidad (`9600`, `38400` y `115200` baudios) y respaldo por coordenadas fijas configuradas en `config.h`.
* **Módulos Integrados en Interfaz Táctil:**
  * **ORBITA:** Mapa, radar, telemetría y frecuencias de operación.
  * **CLIMA:** Pronóstico meteorológico local, reloj configurable (12h/24h) y cambio de unidades.
  * **RADIO (HF):** Monitoreo de índices solares y condiciones de propagación en bandas de HF.
  * **WI-FI:** Gestor de redes inalámbricas y recalibración de pantalla táctil desde la interfaz.
* **Arquitectura Multitarea (FreeRTOS):** Descargas HTTPS serializadas mediante semáforos (`httpsMutex`) en una tarea dedicada (`orbitWorker`) para evitar bloqueos en la interfaz gráfica y proteger la memoria heap del ESP32.

---

## 🛠️ Hardware Requerido

* **Microcontrolador:** ESP32 (con soporte Wi-Fi y doble núcleo).
* **Pantalla:** TFT SPI **ILI9341** (240×320 píxeles) con controlador táctil resistivo **XPT2046**.
* **Módulo GPS (Opcional):** Receptor UART NMEA (ej. NEO-6M / NEO-8M).

### 📌 Mapa de Pines (Pinout)

| Componente | Señal | Pin ESP32 (GPIO) | Notas |
| :--- | :--- | :---: | :--- |
| **Bus SPI (Compartido)** | SCK | `GPIO 18` | Reloj SPI |
| | MISO | `GPIO 19` | Lectura táctil / TFT |
| | MOSI | `GPIO 23` | Datos hacia TFT / Táctil |
| **Pantalla ILI9341** | CS | `GPIO 17` | Chip Select TFT |
| | DC | `GPIO 16` | Data / Command |
| | RST | `GPIO 5` | Reset de pantalla |
| | LED / BL | `GPIO 32` | Control de retroiluminación (Backlight) |
| **Touch XPT2046** | T_CS | `GPIO 21` | Chip Select Táctil |
| **Periférico Extra** | CS Aux | `GPIO 14` | Inicializado en `HIGH` para evitar conflictos SPI |
| **Módulo GPS (UART2)** | GPS TX → ESP RX | `GPIO 4` | Detección automática de baudios |

---

## 📦 Dependencias y Librerías

Este proyecto está desarrollado para **PlatformIO** o **Arduino IDE** utilizando el framework de Arduino para ESP32. Asegúrate de instalar las siguientes librerías:

* [`Adafruit GFX Library`](https://github.com/adafruit/Adafruit-GFX-Library)
* [`Adafruit ILI9341`](https://github.com/adafruit/Adafruit-ILI9341)
* [`XPT2046_Touchscreen`](https://github.com/PaulStoffregen/XPT2046_Touchscreen)
* [`TJpg_Decoder`](https://github.com/Bodmer/TJpg_Decoder)
* [`Sgp4`](https://github.com/Hopperpop/Sgp4-Library)
* [`TinyGPSPlus`](https://github.com/mikalhart/TinyGPSPlus)

---

## 📂 Estructura del Proyecto

```text
├── src/
│   ├── main.cpp        # Núcleo principal: UI, cálculo SGP4, tareas FreeRTOS y GPS
│   ├── config.h        # Coordenadas por defecto, calibración y NORAD extra
│   ├── worldmap.h      # Mapa mundial embebido en formato JPEG
│   ├── network.h       # Gestión de Wi-Fi, preferencias (NVS) y calibración táctil
│   ├── hf.h            # Datos solares y condiciones de propagación HF
│   └── weather.h       # Módulo de clima y reloj local
└── platformio.ini      # Configuración de compilación y dependencias
