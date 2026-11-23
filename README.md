<div align="center">

  <img src="https://raw.githubusercontent.com/arslansadiq87/circuit-studio/main/techpanda%20logo.png" alt="TechPanda Logo" width="150">

  <h1>Tech Panda Labs</h1>

  <p>
    Create 3D electronics wiring diagrams, connect components,<br>
    and generate animated wiring tutorials.
  </p>

  <p>
    <a href="https://circuit.techpandalabs.com">
      <img src="https://img.shields.io/badge/Launch-Circuit_Studio-2563EB?style=for-the-badge" alt="Launch Circuit Studio">
    </a>
    <a href="https://techpandalabs.com">
      <img src="https://img.shields.io/badge/Explore-TechPanda_Labs-374151?style=for-the-badge" alt="Explore TechPanda Labs">
    </a>
  </p>

</div>

# FM225 ESP32-S3 Access Dashboard

ESP32-S3 firmware for a browser-based access dashboard using:

- FM225 facial recognition module
- HLK-LD2410B radar presence sensor
- RDM6300 RFID reader

The dashboard serves a local web UI from the ESP32-S3 and exposes API endpoints for device status, face enrollment and verification, radar tuning, RFID reads, and event logs.

## Hardware

- Board: ESP32-S3 DevKitC-1
- FM225 UART: RX GPIO 38, TX GPIO 37, 115200 baud
- HLK-LD2410B UART: RX GPIO 40, TX GPIO 41, 256000 baud
- RDM6300 UART: RX GPIO 17, 9600 baud

## Build

```powershell
pio run
```

## Upload

```powershell
pio run -t upload
```

## Monitor

```powershell
pio device monitor -b 115200
```

## Wi-Fi Credentials

Wi-Fi credentials are not stored in this repository.

Create a local `secrets.ini` file for private credentials. It is ignored by Git.

```ini
[env:esp32-s3-devkitc-1]
build_flags =
  -DFM225_WIFI_SSID=\"your-wifi-ssid\"
  -DFM225_WIFI_PASSWORD=\"your-wifi-password\"
  -DFM225_AP_SSID=\"ESP32S3-Access-Dashboard\"
  -DFM225_AP_PASSWORD=\"your-ap-password\"
```

If no station SSID is configured, the firmware starts SoftAP mode.

## Documentation

See [SUPPORT.md](SUPPORT.md) for wiring, setup, dashboard features, API endpoints, troubleshooting, and security notes.
