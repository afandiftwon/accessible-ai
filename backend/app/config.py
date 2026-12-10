import os
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parents[2]
DATABASE_PATH = Path(os.getenv("ACCESSABLE_DB", PROJECT_ROOT / "backend" / "accessable.db"))

MQTT_HOST = os.getenv("ACCESSABLE_MQTT_HOST", "127.0.0.1")
MQTT_PORT = int(os.getenv("ACCESSABLE_MQTT_PORT", "1883"))
MQTT_USERNAME = os.getenv("ACCESSABLE_MQTT_USERNAME", "")
MQTT_PASSWORD = os.getenv("ACCESSABLE_MQTT_PASSWORD", "")
MQTT_CLIENT_ID = os.getenv("ACCESSABLE_MQTT_CLIENT_ID", "accessable-backend")
MQTT_BASE_TOPIC = os.getenv("ACCESSABLE_MQTT_BASE_TOPIC", "accessable/001")

DEVICE_ID = os.getenv("ACCESSABLE_DEVICE_ID", "accessable-001")
CAMERA_URL = os.getenv("ACCESSABLE_CAMERA_URL", "")
