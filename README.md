# 🛰️ SatFinder — ESP32 Satellite Tracker & Ham Radio Station Monitor

[![Platform](https://img.shields.io/badge/Platform-ESP32%20%7C%20Marauder%20v6.1-00979D?style=for-the-badge&logo=espressif&logoColor=white)](https://www.espressif.com/)
[![Framework](https://img.shields.io/badge/Framework-Arduino-00979D?style=for-the-badge&logo=arduino&logoColor=white)](https://www.arduino.cc/)
[![Language](https://img.shields.io/badge/Language-C++17-00599C?style=for-the-badge&logo=cplusplus&logoColor=white)](https://isocpp.org/)
[![RTOS](https://img.shields.io/badge/RTOS-FreeRTOS-2E8B57?style=for-the-badge&logo=linux&logoColor=white)](https://www.freertos.org/)
[![Display](https://img.shields.io/badge/Display-ILI9341%20%7C%20XPT2046-FF6F00?style=for-the-badge)](https://cdn-shop.adafruit.com/datasheets/ILI9341.pdf)
[![TLE Source](https://img.shields.io/badge/TLE%20Data-CelesTrak%20%7C%20SatNOGS-1E88E5?style=for-the-badge)](https://celestrak.org/)
[![Author](https://img.shields.io/badge/Author-KALIMAN%2FKO6EAI-8E24AA?style=for-the-badge)](https://www.qrz.com/db/KO6EAI)
[![License](https://img.shields.io/badge/License-MIT-green?style=for-the-badge)](LICENSE)

[Español](#-español) | [English](#-english)

---

## 🇲🇽 Español

**SatFinder** es un firmware de código abierto para **ESP32 / Marauder v6.1** creado por **KALIMAN/KO6EAI**, diseñado para radioaficionados y entusiastas del monitoreo satelital. Calcula órbitas en tiempo real mediante propagación **SGP4**, descarga elementos orbitales (TLE) desde **CelesTrak** con respaldo automático en **SatNOGS**, muestra la posición en un mapamundi y un radar de horizonte local con soporte **GPS/GNSS**, e integra monitoreo **sísmico**, **propagación en HF / POTA / DX** y una interfaz **multilingüe** con asistente animado.

### ✨ Características Principales

* **Rastreo Orbital en Tiempo Real (SGP4) y Respaldo Dual:** Cálculo local de latitud, longitud, altitud, distancia, azimut y elevación usando elementos TLE descargados desde **CelesTrak** con conmutación automática a **SatNOGS** ante errores de servidor (`HTTP 5xx`). Incluye caché en memoria NVS, actualización cada 6 horas, validación de checksum, protección contra *rate-limit* y verificación de frescura de hasta 14 días.
* **Catálogo Orbital Paginado (`SATS`) y Ficha Técnica:** Incluye frecuencias nominales de subida/bajada y subtonos CTCSS para satélites FM, lineales inversores, estaciones espaciales y constelaciones (tocando el nombre del satélite en la pantalla principal se abre su vista de detalles):
  * **Estaciones, Telescopios y Constelaciones:** ISS (25544), Tiangong (48274), Hubble (20580), STARLINK-1007 (44713).
  * **Satélites FM / Repetidores:** SO-50, AO-91, AO-123, PO-101.
  * **Transpondedores Lineales / Geoestacionarios:** JO-97, FO-29, AO-73, RS-44, QO-100.
  * **Personalizable:** Soporte para agregar un satélite extra mediante ID NORAD (`EXTRA_NORAD` en `config.h`).
* **Radar Polar con Trayectoria Predicha y Mapamundi:**
  * Proyección en mapa mundial (`TJpg_Decoder`) con ícono satelital y ubicación del observador.
  * Radar polar de horizonte sin parpadeo (renderizado *off-screen* con `GFXcanvas16` sobre un búfer estático compartido) que traza la **trayectoria animada del próximo pase**, puntos cardinales (`N/S/E/O`), elevación y **cuenta regresiva (`HH:MM:SS`)** hasta el próximo pase.
  * **Alertas de Pase Local:** Notificación visual en pantalla y salida por puerto serie cuando un satélite supera los `10°` de elevación sobre el horizonte local (con histéresis de reinicio a `5°`).
* **Soporte GPS / GNSS Inteligente y Reloj Autónomo:** Detección automática de módulo GPS UART (`RX GPIO 4`) con auto-ajuste de velocidad (`9600`, `38400` y `115200` baudios), soporte multi-constelación (`GPGSA`, `GNGSA`, `GLGSA`, `GAGSA`, `GBGSA`, `BDGSA`), sincronización de hora UTC directamente desde los satélites GNSS sin depender de Internet, y respaldo por coordenadas fijas en `config.h`.
* **Monitor Sísmico Integrado:** Consulta periódica de actividad sísmica en segundo plano con notificaciones emergentes (*bubbles*) y reacciones contextuales en la barra de estado.
* **Interfaz Multilingüe (4 Idiomas):** Cambio instantáneo en pantalla desde la pestaña **INFO** entre **Español**, **English**, **Português** y **Français** (guardado en NVS).
* **Asistente Animado (*Clip Buddy*):** Mascota interactiva en barra inferior que reacciona con distintas expresiones (`Calm`, `Joy`, `Focus`, `Curious`, `Worried`, `Sleepy`, `Cold`, `Wink`, `Startled`) según el estado del sistema, alertas de pase o eventos sísmicos.
* **Barra Inferior de Navegación Táctil (5 Módulos):**
  * **SATS:** Catálogo orbital paginado, vista de frecuencias detalladas y selector rápido (`<` / `>`).
  * **RADIO:** Monitoreo de índices solares, POTA, DX y condiciones de propagación en bandas de HF.
  * **GPS:** Vistas dedicadas de estado GNSS, constelaciones y coordenadas del receptor.
  * **WI-FI:** Gestor de redes inalámbricas y recalibración de pantalla táctil desde la interfaz.
  * **INFO:** Información del firmware (`SATFINDER_VERSION`), créditos (`KALIMAN/KO6EAI`) y selector de idioma.
* **Arquitectura Multitarea (FreeRTOS):** Descargas HTTPS serializadas mediante semáforos (`httpsMutex`) en una tarea dedicada (`orbitWorker` con 8 KB de stack) para evitar colisiones con las consultas HF/sísmicas, mantener fluida la interfaz gráfica y proteger la memoria heap del ESP32.

### 🚀 Instalación y Primer Uso (ES)

1. **Clona el repositorio:**
   ```bash
   git clone https://github.com/tu-usuario/tu-repositorio.git
   cd tu-repositorio
   ```
2. **Configura tus parámetros iniciales:**
   Edita `config.h` para establecer tu ubicación fija de respaldo (`OBS_LAT`, `OBS_LON`), `OBSERVER_SET` y, si lo deseas, un ID NORAD adicional en `EXTRA_NORAD`.
3. **Compila y sube el firmware:**
   Flashea el código en tu placa ESP32 usando PlatformIO o Arduino IDE (velocidad de monitor serie: `115200` baudios).
4. **Calibración Táctil:**
   En el primer arranque (tras la pantalla de inicio de *SatFinder*), sigue las instrucciones en pantalla tocando los **4 puntos de calibración**. Los valores quedarán guardados en la memoria no volátil (`Preferences`).
5. **Conexión Wi-Fi e Idioma:**
   Toca el botón **WI-FI** en la barra inferior para conectarte a tu red, y selecciona tu idioma preferido en **INFO**. Una vez sincronizada la hora (vía NTP o GPS), el equipo descargará automáticamente los datos orbitales y comenzará el rastreo.

---

## 🇺🇸 English

**SatFinder** is an open-source firmware for **ESP32 / Marauder v6.1** created by **KALIMAN/KO6EAI**, built for amateur radio operators and satellite monitoring enthusiasts. It computes real-time orbits via **SGP4** propagation, fetches Two-Line Element (TLE) orbital data from **CelesTrak** with automatic **SatNOGS** failover, plots live positions and predicted pass trajectories on a world map and local horizon radar with **GPS/GNSS** support, and integrates **earthquake alerts**, **HF / POTA / DX propagation**, and a **4-language** touch UI with an animated companion.

### ✨ Key Features

* **Real-Time Orbital Tracking (SGP4) & Dual TLE Source:** Local computation of latitude, longitude, altitude, range, azimuth, and elevation from TLEs downloaded from **CelesTrak** with automatic failover to **SatNOGS** on `HTTP 5xx` errors. Includes NVS caching, 6-hour auto-refresh, checksum verification, rate-limit backoff, and a 14-day freshness check.
* **Paginated Orbital Catalog (`SATS`) & Details View:** Includes nominal uplink/downlink frequencies and CTCSS tones for FM satellites, inverting linear transponders, space stations, and constellations (tapping the satellite name on the main screen opens its frequency details):
  * **Stations, Telescopes & Constellations:** ISS (25544), Tiangong (48274), Hubble (20580), STARLINK-1007 (44713).
  * **FM Satellites / Repeaters:** SO-50, AO-91, AO-123, PO-101.
  * **Linear / Geostationary Transponders:** JO-97, FO-29, AO-73, RS-44, QO-100.
  * **Customizable:** Support for adding a custom satellite via NORAD catalog ID (`EXTRA_NORAD` in `config.h`).
* **Polar Horizon Radar with Predicted Sky Track & World Map:**
  * World map projection (`TJpg_Decoder`) displaying the satellite icon and observer location.
  * Flicker-free off-screen rendered polar radar (`GFXcanvas16` backed by a shared static raster buffer) drawing an **animated predicted pass arc**, cardinal bearings (`N/S/E/W`), elevation, and a **next-pass countdown timer (`HH:MM:SS`)**.
  * **Local Pass Alerts:** On-screen banner and serial console notification when a satellite rises above `10°` elevation locally (with `5°` reset hysteresis).
* **Smart GPS / GNSS Support & Offline UTC Sync:** Automatic UART GPS detection (`RX GPIO 4`) with baud-rate auto-probing (`9600`, `38400`, and `115200` baud), multi-constellation NMEA GSA parsing (`GPGSA`, `GNGSA`, `GLGSA`, `GAGSA`, `GBGSA`, `BDGSA`), standalone UTC clock synchronization from GNSS sentences when offline, and fallback to fixed observer coordinates defined in `config.h`.
* **Integrated Earthquake Monitor:** Background seismic event polling with on-screen status bubbles and companion reactions.
* **Multilingual UI (4 Languages):** Instant on-screen switching from the **ABOUT (`INFO`)** tab between **Español**, **English**, **Português**, and **Français** (persisted in NVS).
* **Animated Companion (*Clip Buddy*):** Interactive status-bar mascot with context-aware expressions (`Calm`, `Joy`, `Focus`, `Curious`, `Worried`, `Sleepy`, `Cold`, `Wink`, `Startled`) reacting to system states, pass alerts, and seismic activity.
* **Bottom Dock Touch Navigation (5 Modules):**
  * **SATS:** Paginated satellite catalog, detailed frequency view, and quick `<` / `>` selector.
  * **RADIO:** Solar indices, POTA, DX spots, and HF band propagation conditions.
  * **GPS:** Dedicated GNSS status, constellation view, and receiver coordinates.
  * **WI-FI:** Wi-Fi network manager and on-device touch screen recalibration.
  * **ABOUT (`INFO`):** Firmware version (`SATFINDER_VERSION`), creator credits (`KALIMAN/KO6EAI`), and language selector.
* **Multithreaded Architecture (FreeRTOS):** HTTPS requests are serialized via a mutex (`httpsMutex`) inside a dedicated task (`orbitWorker`, 8 KB stack) to coordinate with HF/earthquake polling, keep the UI responsive, and prevent ESP32 heap fragmentation.

### 🚀 Installation & Setup (EN)

1. **Clone the repository:**
   ```bash
   git clone https://github.com/your-username/your-repository.git
   cd your-repository
   ```
2. **Configure initial settings:**
   Edit `config.h` to set your fallback observer coordinates (`OBS_LAT`, `OBS_LON`), `OBSERVER_SET`, and optionally a custom NORAD ID in `EXTRA_NORAD`.
3. **Build and flash:**
   Upload the firmware to your ESP32 board using PlatformIO or Arduino IDE (serial monitor baud rate: `115200`).
4. **Touch Calibration:**
   On first boot (after the *SatFinder* splash screen), follow the on-screen prompt and tap the **4 calibration points**. Calibration data is persisted in non-volatile storage (`Preferences`).
5. **Wi-Fi Connection & Language:**
   Tap the **WI-FI** button in the bottom dock to connect to your network, and pick your preferred language in **ABOUT**. Once UTC time sync completes (via NTP or GPS), TLE data is fetched automatically and tracking begins.

---

## 🛠️ Hardware & Pinout / Hardware y Conexiones

* **MCU:** ESP32 / Marauder v6.1 (Wi-Fi enabled dual-core board).
* **Display:** **ILI9341** SPI TFT (240×320 px, 26 MHz SPI) with **XPT2046** resistive touch controller.
* **GPS / GNSS Module (Optional):** UART NMEA receiver (e.g., NEO-6M / NEO-8M / multi-GNSS).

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
| **GPS Module (UART2)** | GPS TX → ESP RX | `GPIO 4` | 4096 B RX buffer, auto-baud (`9600`/`38400`/`115200`) |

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
│   ├── main.cpp        # Core app: UI, SGP4 math, sky-track predictor, FreeRTOS worker & GPS parser
│   ├── app_version.h   # Firmware version definition (SATFINDER_VERSION)
│   ├── config.h        # Default observer coords, calibration & EXTRA_NORAD
│   ├── worldmap.h      # Embedded JPEG world map data
│   ├── buddy.h         # Clip Buddy animated status rail & reactions
│   ├── console_ui.h    # Shared UI cards, headers & styled buttons
│   ├── gps_views.h     # Dedicated GNSS/GPS views & satellite constellation screens
│   ├── network.h       # Wi-Fi manager, NVS preferences & touch calibration
│   ├── hf.h            # Solar, POTA, DX & HF propagation module
│   └── quakes.h        # Earthquake polling & status bubble alerts
└── platformio.ini      # Build & library configuration
```

---

## 📄 License / Licencia

Distributed under the **MIT License**. See `LICENSE` for details.
