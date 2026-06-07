# FM225 ESP32-S3 Access Dashboard Support Guide

This project runs an ESP32-S3 web dashboard for an FM225 facial recognition module, an HLK-LD2410B radar module, and an RDM6300 RFID reader.

## Hardware

- Board: ESP32-S3 DevKitC-1
- Framework: Arduino through PlatformIO
- FM225 facial recognition UART: RX GPIO 38, TX GPIO 37, 115200 baud
- HLK-LD2410B radar UART: RX GPIO 40, TX GPIO 41, 256000 baud
- RDM6300 RFID UART: RX GPIO 17, 9600 baud
- Serial monitor: 115200 baud

Connect each module TX pin to the ESP32-S3 RX pin listed above, and each module RX pin to the ESP32-S3 TX pin listed above. Share ground between the ESP32-S3 and all modules. Confirm voltage requirements for each module before powering the hardware.

## Software Requirements

- PlatformIO
- ESP32 PlatformIO platform (`espressif32`)
- Arduino framework
- Library dependency: `plerup/EspSoftwareSerial`

Install dependencies and build with:

```powershell
pio run
```

Upload firmware with:

```powershell
pio run -t upload
```

Open the serial monitor with:

```powershell
pio device monitor -b 115200
```

## Network Configuration

No Wi-Fi credentials are committed to this repository. By default the firmware does not try to join a station network. It starts a SoftAP named `ESP32S3-Access-Dashboard`.

For local credentials, create `secrets.ini` in the project root. This file is ignored by Git.

```ini
[env:esp32-s3-devkitc-1]
build_flags =
  -DFM225_WIFI_SSID=\"your-wifi-ssid\"
  -DFM225_WIFI_PASSWORD=\"your-wifi-password\"
  -DFM225_AP_SSID=\"ESP32S3-Access-Dashboard\"
  -DFM225_AP_PASSWORD=\"your-ap-password\"
```

If `FM225_WIFI_SSID` is empty, the firmware skips station mode and starts SoftAP mode. If `FM225_AP_PASSWORD` is empty, the SoftAP starts without a password. Use a strong AP password in production.

After boot, open:

- `http://fm.local` when mDNS resolves correctly
- `http://<device-ip>` from the serial log or dashboard status

## Dashboard Features

The dashboard exposes:

- FM225 actions: open, close, verify, cancel, list users, enroll, directional enroll, read status, read version, read serial number, delete one user, delete all users, reset, and demo mode
- FM225 image endpoint: `/api/fm225/image`
- Radar actions: configuration mode, engineering mode, read parameters, set gates, set sensitivity, restart, and factory reset
- RFID actions: read last tag and clear new-tag flag
- Live status endpoint: `/api/status`
- Event log shown in the web UI

## API Endpoints

- `GET /` serves the dashboard
- `GET /api/status` returns JSON status for network, FM225, radar, RFID, logs, and uptime
- `GET /api/fm225?cmd=<command>` sends FM225 commands
- `GET /api/fm225/image` returns the latest FM225 JPEG image if available
- `GET /api/radar?cmd=<command>` sends radar commands
- `GET /api/rdm?cmd=clear` clears the RFID new-tag flag

## Common Operations

Build and upload after editing firmware:

```powershell
pio run -t upload
```

Check boot logs:

```powershell
pio device monitor -b 115200
```

Verify FM225:

1. Open the dashboard.
2. Select `Open`.
3. Select `Status` or `Version` to confirm communication.
4. Select `Verify` to start face verification.

Enroll a face:

1. Enter a name in the enroll field.
2. Select `Enroll` or one of the directional enroll controls.
3. Watch dashboard status and event logs for the result.

Read RFID:

1. Present a tag to the RDM6300 antenna.
2. Watch the RFID panel for raw tag data, UID, and age.
3. Use `Clear New Flag` after processing the tag.

Tune radar:

1. Enable configuration mode.
2. Read parameters.
3. Adjust gate distance and sensitivity values.
4. Disable configuration mode after changes.

## Troubleshooting

- Dashboard does not load: check serial logs for station IP or SoftAP startup, then connect to the correct network.
- `fm.local` does not resolve: use the IP address from serial logs; some networks block or do not support mDNS.
- FM225 commands do not respond: verify RX/TX wiring, common ground, module power, and baud rate.
- Radar status is stale: verify RX/TX wiring on GPIO 40 and GPIO 41, confirm the LD2410B baud rate is 256000, and restart the board.
- RFID does not read tags: verify RDM6300 TX is connected to GPIO 17, check antenna placement, and confirm tag compatibility.
- Upload fails: hold the board boot button during upload if the ESP32-S3 does not enter bootloader mode automatically.
- Web UI shows old data: refresh the page and check that `/api/status` returns changing `uptimeMs`.

## Security Notes

- Do not commit `secrets.ini` or any file containing real Wi-Fi credentials.
- Do not expose this dashboard directly to the public internet.
- Set a strong `FM225_AP_PASSWORD` before using SoftAP mode in shared or production spaces.
- The dashboard has no authentication layer. Keep it on a trusted local network.
- Review serial logs before sharing them; logs may contain network names, device identifiers, or user names.

## Support Checklist

When reporting an issue, include:

- Board model and PlatformIO environment
- Firmware commit or release
- Serial monitor output from boot through the failed action
- Module wiring and power supply details
- Whether the device is in station mode or SoftAP mode
- Browser and operating system used for dashboard testing
- Exact dashboard command or API endpoint that failed
