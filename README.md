# 🛰️ ESP32 Satellite Tracker & Ham Radio Station Monitor

[![Platform](https://img.shields.io/badge/Platform-ESP32-00979D?style=for-the-badge&logo=espressif&logoColor=white)](https://www.espressif.com/)
[![Framework](https://img.shields.io/badge/Framework-Arduino-00979D?style=for-the-badge&logo=arduino&logoColor=white)](https://www.arduino.cc/)
[![Language](https://img.shields.io/badge/Language-C++17-00599C?style=for-the-badge&logo=cplusplus&logoColor=white)](https://isocpp.org/)
[![RTOS](https://img.shields.io/badge/RTOS-FreeRTOS-2E8B57?style=for-the-badge&logo=linux&logoColor=white)](https://www.freertos.org/)
[![Display](https://img.shields.io/badge/Display-ILI9341%20%7C%20XPT2046-FF6F00?style=for-the-badge)](https://cdn-shop.adafruit.com/datasheets/ILI9341.pdf)
[![TLE Source](https://img.shields.io/badge/TLE%20Data-CelesTrak-1E88E5?style=for-the-badge)](https://celestrak.org/)
[![License](https://img.shields.io/badge/License-MIT-green?style=for-the-badge)](LICENSE)

[Español](#-español) | [English](#-english)

---

## 🇲🇽 Español

Firmware de código abierto para **ESP32** diseñado para radioaficionados y entusiastas del monitoreo satelital. Calcula órbitas en tiempo real mediante propagación **SGP4**, descarga elementos orbitales (TLE) desde **CelesTrak**, muestra la posición en un mapamundi y un radar de horizonte local con soporte **GPS**, e integra módulos de **clima** y **condiciones de propagación en HF / solar**.

### ✨ Características Principales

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

### 🚀 Instalación y Primer Uso (ES)

1. **Clona el repositorio:**
   ```bash
   git clone [https://github.com/tu-usuario/tu-repositorio.git](https://github.com/tu-usuario/tu-repositorio.git)
   cd tu-repositorio
   ```
2. **Configura tus parámetros iniciales:**
   Edita `config.h` para establecer tu ubicación fija de respaldo (`OBS_LAT`, `OBS_LON`), `OBSERVER_SET` y, si lo deseas, un ID NORAD adicional en `EXTRA_NORAD`.
3. **Compila y sube el firmware:**
   Flashea el código en tu placa ESP32 usando PlatformIO o Arduino IDE (velocidad de monitor serie: `115200` baudios).
4. **Calibración Táctil:**
   En el primer arranque, sigue las instrucciones en pantalla tocando los **4 puntos de calibración**. Los valores quedarán guardados en la memoria no volátil (`Preferences`).
5. **Conexión Wi-Fi:**
   Entra a la pestaña **WI-FI** en el menú superior para conectarte a tu red. Una vez sincronizada la hora por NTP, el equipo descargará automáticamente los datos orbitales y comenzará el rastreo.

---

## 🇺🇸 English

Open-source firmware for **ESP32** built for amateur radio operators and satellite monitoring enthusiasts. It computes real-time orbits via **SGP4** propagation, fetches Two-Line Element (TLE) orbital data from **CelesTrak**, plots live positions on a world map and local horizon radar with **GPS** support, and integrates **weather** and **HF / solar propagation** views.

### ✨ Key Features

* **Real-Time Orbital Tracking (SGP4):** Local computation of latitude, longitude, altitude, range, azimuth, and elevation from TLEs automatically refreshed every 6 hours from CelesTrak (with checksum verification and a 14-day freshness check).
* **Preloaded Satellite Catalog:** Includes nominal uplink/downlink frequencies and CTCSS tones for FM satellites, inverting linear transponders, and space stations:
  * **Stations & Telescopes:** ISS (25544), Tiangong (48274), Hubble (20580).
  * **FM Satellites / Repeaters:** SO-50, AO-91, AO-123, PO-101.
  * **Linear / Geostationary Transponders:** JO-97, FO-29, AO-73, RS-44, QO-100.
  * **Customizable:** Support for adding a custom satellite via NORAD catalog ID (`EXTRA_NORAD` in `config.h`).
* **Polar Horizon Radar & World Map:**
  * World map projection displaying the satellite icon and observer location.
  * Flicker-free off-screen rendered polar radar (`GFXcanvas16`) showing cardinal bearings (N/S/E/W) and elevation.
  * **Local Pass Alerts:** On-screen banner and serial console notification when a satellite rises above `10°` elevation locally (with `5°` reset hysteresis).
* **Smart GPS Support:** Automatic UART GPS detection with baud-rate auto-probing (`9600`, `38400`, and `115200` baud) and fallback to fixed observer coordinates defined in `config.h`.
* **Touch UI Modules:**
  * **ORBITA (Orbit):** Map, radar, telemetry, and radio frequencies.
  * **CLIMA (Weather):** Local weather forecast, 12h/24h clock toggle, and unit switching.
  * **RADIO (HF):** Solar indices and HF band propagation conditions.
  * **WI-FI:** Wi-Fi network manager and on-device touch screen recalibration.
* **Multithreaded Architecture (FreeRTOS):** HTTPS requests are serialized via a mutex (`httpsMutex`) inside a dedicated task (`orbitWorker`) to keep the UI responsive and protect ESP32 heap memory.

### 🚀 Installation & Setup (EN)

1. **Clone the repository:**
   ```bash
   git clone [https://github.com/your-username/your-repository.git](https://github.com/your-username/your-repository.git)
   cd your-repository
   ```
2. **Configure initial settings:**
   Edit `config.h` to set your fallback observer coordinates (`OBS_LAT`, `OBS_LON`), `OBSERVER_SET`, and optionally a custom NORAD ID in `EXTRA_NORAD`.
3. **Build and flash:**
   Upload the firmware to your ESP32 board using PlatformIO or Arduino IDE (serial monitor baud rate: `115200`).
4. **Touch Calibration:**
   On first boot, follow the on-screen prompt and tap the **4 calibration points**. Calibration data is persisted in non-volatile storage (`Preferences`).
5. **Wi-Fi Connection:**
   Open the **WI-FI** tab in the top navigation bar to connect to your network. Once NTP time sync completes, TLE data is fetched automatically and tracking begins.

---

## 🛠️ Hardware & Pinout / Hardware y Conexiones

* **MCU:** ESP32 (Wi-Fi enabled dual-core board).
* **Display:** **ILI9341** SPI TFT (240×320 px) with **XPT2046** resistive touch controller.
* **GPS Module (Optional):** UART NMEA receiver (e.g., NEO-6M / NEO-8M).

| Component / Componente | Signal / Señal | ESP32 Pin | Notes / Notas |
| :--- | :--- | :---: | :--- |
| **Shared SPI Bus** | SCK | `GPIO 18` | SPI Clock |
| | MISO | `GPIO 19` | TFT / Touch data in |
| | MOSI | `GPIO 23` | TFT / Touch data out |
| **ILI9341 Display** | CS | `GPIO 17` | TFT Chip Select |
| | DC | `GPIO 16` | Data / Command |
| | RST | `GPIO 5` | Display Reset |
| | LED / BL | `GPIO 32` | Backlight control / Retroiluminación |
| **XPT2046 Touch** | T_CS | `GPIO 21` | Touch Chip Select |
| **Aux CS** | Aux CS | `GPIO 14` | Held `HIGH` to prevent SPI bus contention |
| **GPS Module (UART2)** | GPS TX → ESP RX | `GPIO 4` | Auto-baud detection / Detección automática |

---

## 📦 Libraries / Dependencias

Built for **PlatformIO** or **Arduino IDE** with the Arduino-ESP32 framework:

* [`Adafruit GFX Library`](https://github.com/adafruit/Adafruit-GFX-Library)
* [`Adafruit ILI9341`](https://github.com/adafruit/Adafruit_ILI9341)
* [`XPT2046_Touchscreen`](https://github.com/PaulStoffregen/XPT2046_Touchscreen)
* [`TJpg_Decoder`](https://github.com/Bodmer/TJpg_Decoder)
* [`Sgp4`](https://github.com/Hopperpop/Sgp4-Library)
* [`TinyGPSPlus`](https://github.com/mikalhart/TinyGPSPlus)

---

## 📂 Project Structure / Estructura del Proyecto

```text
├── src/
│   ├── main.cpp        # Core app: UI, SGP4 math, FreeRTOS worker & GPS parser
│   ├── config.h        # Default observer coords, calibration & EXTRA_NORAD
│   ├── worldmap.h      # Embedded JPEG world map data
│   ├── network.h       # Wi-Fi manager, NVS preferences & touch calibration
│   ├── hf.h            # Solar & HF propagation module
│   └── weather.h       # Weather & clock module
└── platformio.ini      # Build & library configuration
```

---

## 📄 License / Licencia

Distributed under the **MIT License**. See `LICENSE` for details.
