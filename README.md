<p align="center"><img src="banner.svg" alt="SatFinder — Estación de Radio Móvil y Rastreador Satelital" width="100%"></p>

# 🛰️ SatFinder — ESP32 Satellite Tracker & Portable Ham Radio Station

[![Version](https://img.shields.io/badge/Version-v1.3.40-blue?style=for-the-badge)](main.cpp)
[![Platform](https://img.shields.io/badge/Platform-ESP32%20%7C%20Marauder%20v6.1-00979D?style=for-the-badge&logo=espressif&logoColor=white)](https://www.espressif.com/)
[![Framework](https://img.shields.io/badge/Framework-Arduino-00979D?style=for-the-badge&logo=arduino&logoColor=white)](https://www.arduino.cc/)
[![Language](https://img.shields.io/badge/Language-C++17-00599C?style=for-the-badge&logo=cplusplus&logoColor=white)](https://isocpp.org/)
[![Display](https://img.shields.io/badge/Display-ILI9341%20%7C%20XPT2046-FF6F00?style=for-the-badge)](https://cdn-shop.adafruit.com/datasheets/ILI9341.pdf)
[![License](https://img.shields.io/badge/License-MIT-green?style=for-the-badge)](LICENSE)

[Español](#-español) | [English](#-english)

---

## 🇲🇽 Español

**SatFinder** (`v1.3.40`) es un firmware de código abierto para **ESP32 / Marauder v6.1** diseñado como una **estación de radio móvil portátil** y monitor satelital. Combina rastreo orbital en tiempo real, bitácora de contactos (QSO) con exportación a microSD, calculadora de antenas, monitoreo **SOTA / Cluster DX / Solar HF**, clima **Open-Meteo** con alertas, vistas avanzadas de **GPS/GNSS**, y un asistente interactivo (**Nova**) con consultas a Wikipedia.

### ✨ Características Principales

* **Rastreo Orbital y Radar Satelital (`SAT`):**
  * Pantalla principal de seguimiento con actualización fluida mediante renderizado por bandas (*off-screen* en `ScreenBuffer` de 240×16 px con *hashing* por fila para evitar parpadeos).
  * Selector paginado de satélites (`SAT_PICK`) con modo automático (`autoSat`), vista de detalles técnicos y configuración de **Maidenhead Locator** (`SAT_GRID`).
  * Importación y actualización de elementos orbitales (TLE) desde **microSD** o mediante conexión Wi-Fi.
* **Estación de Radio Móvil (`HAM DESK`):**
  * **Bitácora QSO (`LOG`):** Registro persistente en memoria NVS (`Preferences`) para hasta **60 contactos** (`Call`, `MHz`, `Mode`: FM, SSB, CW, DIGI).
  * **Exportación CSV a microSD:** Guarda automáticamente la bitácora como `/QSO00.CSV` hasta `/QSO99.CSV` usando `SdFat` sobre el bus SPI compartido.
  * **Calculadora de Antenas (`CALC` / `RESULT`):** Calcula al instante (rango `0.1` a `30000 MHz`) longitud de onda, dipolo completo, cada brazo y vertical de 1/4 de onda en metros y pies.
* **Utilidades de Radio y Campo (`TOOLS`):**
  * **SOTA Spots:** Monitoreo de activaciones *Summits on the Air*.
  * **Cluster DX:** Spots de **SpottedHam** en tiempo real.
  * **Solar HF:** Índices solares y condiciones de propagación desde **HamQSL**.
  * **Clima y Alertas (`WEATHER` / `ALERTS`):** Pronóstico meteorológico mediante **Open-Meteo** con soporte de unidades métricas/imperiales, *locator* independiente (`WX_GRID`) y vista de alertas.
* **GPS / GNSS Avanzado (3 Vistas):**
  * **CIELO (`SKY`):** Mapa polar de constelaciones multi-GNSS (GPS, GLONASS, Galileo, BeiDou, QZSS, NavIC), *locator*, altitud, HDOP y estado `FIX 2D/3D`.
  * **SEÑAL (`SIGNAL`):** Gráfica de barras en tiempo real de intensidad `C/N0 [dB-Hz]` para los 12 satélites más fuertes.
  * **VIAJE (`TRIP`):** Velocímetro (`km/h` y `mph`), brújula de rumbo e historial gráfico de velocidad de los últimos 60 segundos.
* **Mascota Interactiva y Asistente Nova (`PET` / `NOVA_CHAT`):**
  * Compañero animado en la barra superior (`mascot_brain.h`) que reacciona al tacto y al estado del sistema.
  * **Nova Chat:** Asistente integrado con tarea asíncrona en FreeRTOS (`novaWebWorker`) que consulta resúmenes en **Wikipedia** (ES/EN/FR) usando `ArduinoJson`.
* **Sistema, Energía e Interfaz Multilingüe:**
  * **Monitor de Batería I2C:** Lectura en tiempo real del nivel (0–4) y estado de carga (`C`, `F`, `-`) desde el controlador en la dirección `0x75` (`Wire` en GPIO 33/22).
  * **Gestor Wi-Fi Completo (`WLAN` / `WLAN_KEY`):** Escaneo de redes 2.4 GHz, teclado completo en pantalla para contraseñas WPA2, guardado de perfil en NVS y reconexión automática.
  * **3 Idiomas:** Cambio instantáneo entre **Español**, **English** y **Français** (persistido en NVS).
  * **Calibración Táctil de 3 Puntos:** Guardada en NVS (`calPortrait`) con soporte automático para orientación.

### 🚀 Instalación y Primer Uso (ES)

1. **Clona el repositorio:**
   ```bash
   git clone https://github.com/tu-usuario/tu-repositorio.git
   cd tu-repositorio
   ```
2. **Compila y sube el firmware:**
   Flashea el proyecto en tu placa ESP32 / Marauder v6.1 usando PlatformIO o Arduino IDE (monitor serie a `115200` baudios).
3. **Calibración Táctil:**
   En el primer arranque, sigue las instrucciones tocando los **3 puntos de calibración** en la pantalla.
4. **Configuración Inicial:**
   * Desde el botón **Menu** (`TOOLS`), entra a **WiFi** para conectarte a tu red de 2.4 GHz.
   * Selecciona tu idioma (**ES / EN / FR**) en **Idioma**.
   * En **Equipo y SD (`INFO`)**, puedes comprobar la tarjeta microSD e importar archivos TLE.

---

## 🇺🇸 English

**SatFinder** (`v1.3.40`) is an open-source firmware for **ESP32 / Marauder v6.1** built as a **portable ham radio station** and satellite tracker. It combines real-time orbital tracking, a 60-entry QSO logbook with microSD CSV export, an antenna calculator, **SOTA / DX Cluster / HF Solar** monitoring, **Open-Meteo** weather with alerts, advanced **GPS/GNSS** views, and an interactive companion (**Nova**) with Wikipedia lookup.

### ✨ Key Features

* **Orbital Tracking & Satellite Radar (`SAT`):**
  * Flicker-free UI powered by a custom 240×16 px banded off-screen renderer (`ScreenBuffer`) with per-row hashing.
  * Paginated satellite picker (`SAT_PICK`) with auto-selection (`autoSat`), details view, and **Maidenhead Locator** setup (`SAT_GRID`).
  * TLE catalog import from **microSD** or automatic updates over Wi-Fi.
* **Portable Ham Radio Desk (`HAM DESK`):**
  * **QSO Logbook (`LOG`):** Persistent NVS storage (`Preferences`) for up to **60 contacts** (`Call`, `MHz`, `Mode`: FM, SSB, CW, DIGI).
  * **microSD CSV Export:** Automatically exports logs as `/QSO00.CSV` through `/QSO99.CSV` via `SdFat` on the shared SPI bus.
  * **Antenna Calculator (`CALC` / `RESULT`):** Instant calculation (`0.1` to `30000 MHz`) for wavelength, full dipole, each leg, and quarter-wave vertical lengths in meters and feet.
* **Radio & Field Utilities (`TOOLS`):**
  * **SOTA Spots:** Live *Summits on the Air* activations.
  * **DX Cluster:** Real-time **SpottedHam** DX spots.
  * **Solar HF:** Solar indices and HF band conditions from **HamQSL**.
  * **Weather & Alerts (`WEATHER` / `ALERTS`):** **Open-Meteo** forecast with metric/imperial toggle, custom locator (`WX_GRID`), and weather alerts view.
* **Advanced GPS / GNSS (3 Views):**
  * **SKY:** Multi-constellation polar sky plot (GPS, GLONASS, Galileo, BeiDou, QZSS, NavIC), locator, altitude, HDOP, and `FIX 2D/3D` status.
  * **SIGNAL:** Real-time `C/N0 [dB-Hz]` bar graph for the 12 strongest satellites.
  * **TRIP:** Speedometer (`km/h` and `mph`), heading compass, and 60-second speed history chart.
* **Interactive Pet & Nova Assistant (`PET` / `NOVA_CHAT`):**
  * Animated top-bar mascot (`mascot_brain.h`) that reacts to touch and system status.
  * **Nova Chat:** Built-in assistant using an asynchronous FreeRTOS worker (`novaWebWorker`) to fetch **Wikipedia** summaries (ES/EN/FR) via `ArduinoJson`.
* **System, Power & Multilingual UI:**
  * **I2C Battery Monitor:** Real-time charge level (0–4) and charging status (`C`, `F`, `-`) read from I2C address `0x75` (`Wire` on GPIO 33/22).
  * **Full Wi-Fi Manager (`WLAN` / `WLAN_KEY`):** 2.4 GHz network scanning, on-screen WPA2 keyboard, saved NVS credentials, and auto-reconnect.
  * **3 Languages:** Instant switching between **Español**, **English**, and **Français** (persisted in NVS).
  * **3-Point Touch Calibration:** Stored in NVS (`calPortrait`) with automatic axis-swap detection.

### 🚀 Installation & Setup (EN)

1. **Clone the repository:**
   ```bash
   git clone https://github.com/tu-usuario/tu-repositorio.git
   cd tu-repositorio
   ```
2. **Build and flash:**
   Upload the firmware to your ESP32 / Marauder v6.1 board using PlatformIO or Arduino IDE (serial monitor at `115200` baud).
3. **Touch Calibration:**
   On first boot, follow the on-screen prompt and tap the **3 calibration points**.
4. **Initial Setup:**
   * Open **Menu** (`TOOLS`) → **WiFi** to connect to your 2.4 GHz network.
   * Choose your preferred language (**ES / EN / FR**) under **Language**.
   * Visit **Device / SD (`INFO`)** to check your microSD card and import TLE files.

---

## 🛠️ Hardware & Pinout / Hardware y Conexiones

* **MCU:** ESP32 / Marauder v6.1 (dual-core Wi-Fi board).
* **Display:** **ILI9341** SPI TFT (240×320 px, 27 MHz SPI) with **XPT2046** resistive touch.
* **Storage:** microSD card slot (shared SPI bus).
* **Battery Monitor:** I2C Fuel Gauge / Charger at `0x75`.

| Component / Componente | Signal / Señal | ESP32 Pin | Notes / Notas |
| :--- | :--- | :---: | :--- |
| **Shared SPI Bus** | SCK / MISO / MOSI | `GPIO 18 / 19 / 23` | Shared by TFT, Touch, and SD |
| **ILI9341 Display** | CS / DC / RST / BL | `GPIO 17 / 16 / 5 / 32` | 27 MHz SPI |
| **XPT2046 Touch** | T_CS | `GPIO 21` | Touch Chip Select |
| **microSD Card** | SD_CS | `GPIO 14` | `SdFat` shared SPI (`4 MHz`) |
| **I2C Bus (Battery)** | SDA / SCL | `GPIO 33 / 22` | Address `0x75` (`20 ms` timeout) |
| **GPS / GNSS** | UART RX | `gps.h` | Multi-constellation NMEA |

---

## 📦 Libraries / Dependencias

* [`Adafruit GFX Library`](https://github.com/adafruit/Adafruit-GFX-Library)
* [`Adafruit ILI9341`](https://github.com/adafruit/Adafruit_ILI9341)
* [`XPT2046_Touchscreen`](https://github.com/PaulStoffregen/XPT2046_Touchscreen)
* [`TJpg_Decoder`](https://github.com/Bodmer/TJpg_Decoder)
* [`SdFat`](https://github.com/greiman/SdFat)
* [`ArduinoJson`](https://github.com/bblanchon/ArduinoJson)

---

## 📂 Project Structure / Estructura del Proyecto

```text
├── main.cpp          # App principal (v1.3.40): UI por bandas, QSO Log, Antenas, GPS, Wi-Fi y Nova
├── gps.h             # Parser GNSS multi-constelación y cálculo de Maidenhead Locator
├── labels.h          # Diccionario multilingüe (ES / EN / FR)
├── online.h          # Rastreo satelital, SOTA, DX Cluster (SpottedHam) y Solar HF (HamQSL)
├── weather.h         # Cliente Open-Meteo (métrico/imperial) y caché de clima
├── alerts.h          # Gestor de alertas meteorológicas
├── mascot_brain.h    # Lógica y estados de la mascota animada
├── nova_chat.h       # Interfaz de Nova Chat (búsqueda en Wikipedia)
└── banner.svg        # Banner del README
```

---

## 📄 License / Licencia

Distributed under the **MIT License**. See `LICENSE` for details.
