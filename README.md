# AccessAble AI

Prototype implementing the AccessAble AI technical design baseline:

- ESP32 DevKit reads HC-SR04, receives camera detections over UART2, runs distance
  status fusion, displays it on an SSD1306 OLED, and publishes MQTT telemetry.
- ESP32-CAM serves `/capture` and `/status`; UART sends JSON Lines to the DevKit.
- Python backend validates MQTT payloads with Pydantic and stores telemetry and
  device events in SQLite.
- Streamlit dashboard reads the backend state, shows status/history, and optionally
  fetches the camera snapshot.

This prototype is not a validated mobility or safety device.

## 1. Configure and run the backend/dashboard

Run these commands from `accessable-ai` with Python 3.10 or later:

```powershell
python -m pip install -r dashboard/requirements.txt
$env:ACCESSABLE_MQTT_HOST = "127.0.0.1"
$env:ACCESSABLE_MQTT_USERNAME = "your-mosquitto-user"
$env:ACCESSABLE_MQTT_PASSWORD = "your-mosquitto-password"
$env:ACCESSABLE_CAMERA_URL = "http://192.168.1.50/capture"
python -m streamlit run dashboard/app.py
```

Set `ACCESSABLE_CAMERA_URL` to the ESP32-CAM's `/capture` address. The broker
must be reachable from the machine running Streamlit. For local testing, use
Mosquitto with authentication enabled; do not expose port 1883 to the internet.

The backend defaults to `127.0.0.1:1883`, device `accessable-001`, MQTT base topic
`accessable/001`, and `backend/accessable.db`. Override these with the
`ACCESSABLE_MQTT_*`, `ACCESSABLE_DEVICE_ID`, and `ACCESSABLE_DB` environment
variables.

## 2. Flash the ESP32 DevKit

Edit Wi-Fi and broker settings in
`firmware/esp32-main/src/main.cpp`. MQTT username/password may be set there for
the development broker. The broker address must be the laptop's LAN address,
not `127.0.0.1`.

Wire HC-SR04 TRIG/ECHO to GPIO25/GPIO26; use the documented 1 kΩ / 1.8 kΩ
voltage divider on ECHO. Connect OLED SDA/SCL to GPIO21/GPIO22. Connect camera
GPIO13 TX to DevKit GPIO32 RX, camera GPIO14 RX to DevKit GPIO33 TX, and share
ground. Build and upload `firmware/esp32-main` using PlatformIO.

## 3. Flash the ESP32-CAM

Edit Wi-Fi settings in `firmware/esp32-cam/src/main.cpp`. Build and upload
`firmware/esp32-cam` using PlatformIO. The camera exposes:

- `GET /capture` — one JPEG snapshot.
- `GET /status` — camera/PSRAM and inference integration status.

The camera firmware runs FOMO when the exported Edge Impulse Arduino library is
available. Export the trained object-detection model as an Arduino library,
place it under `firmware/esp32-cam/lib/edge_impulse/`, and rename its generated
top-level inference header to `model_inferencing.h`. The code crops/resizes each
camera frame to the model's declared input size, invokes `run_classifier`, and
sends normalized detection centers over UART. Without that trained library, it
continues in camera-preview mode and reports inference unavailable; it does not
fabricate object detections.

## MQTT contract

- `accessable/001/telemetry`: QoS 0, not retained.
- `accessable/001/status`: QoS 1, retained; Last Will reports offline.
- `accessable/001/events`: QoS 1, event history.

Telemetry follows the nested schema in the TDS. Obstacle thresholds are `<50 cm`
BAHAYA, `50–100 cm` WASPADA, `>100 cm` AMAN, and invalid/stale measurements
UNKNOWN. The HC-SR04 measures its own reflected obstacle; its reading is not
claimed to be the distance to the object recognized by the camera.

## Tests

```powershell
python -m pip install -r backend/requirements.txt
$env:PYTHONPATH = "backend"
python -m unittest discover -s backend/tests
```