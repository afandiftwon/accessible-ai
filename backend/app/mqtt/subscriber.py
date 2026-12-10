import json
import logging
import threading
from datetime import datetime, timezone

import paho.mqtt.client as mqtt
from pydantic import ValidationError

from app.config import (
    MQTT_BASE_TOPIC,
    MQTT_CLIENT_ID,
    MQTT_HOST,
    MQTT_PASSWORD,
    MQTT_PORT,
    MQTT_USERNAME,
)
from app.schemas.telemetry import DeviceStatus, Telemetry
from app.storage.sqlite_store import SQLiteStore

logger = logging.getLogger(__name__)


class MQTTSubscriber:
    def __init__(self, store: SQLiteStore):
        self.store = store
        self._lock = threading.Lock()
        self._latest: dict[str, dict] = {}
        self.connected = False
        self.client = mqtt.Client(
            callback_api_version=mqtt.CallbackAPIVersion.VERSION2,
            client_id=MQTT_CLIENT_ID,
        )
        if MQTT_USERNAME:
            self.client.username_pw_set(MQTT_USERNAME, MQTT_PASSWORD)
        self.client.on_connect = self._on_connect
        self.client.on_disconnect = self._on_disconnect
        self.client.on_message = self._on_message

    def start(self):
        self.client.connect_async(MQTT_HOST, MQTT_PORT, keepalive=60)
        self.client.loop_start()

    def stop(self):
        self.client.disconnect()
        self.client.loop_stop()

    def _on_connect(self, client, userdata, flags, reason_code, properties):
        self.connected = reason_code == 0
        if not self.connected:
            logger.error("MQTT connection rejected: %s", reason_code)
            return
        client.subscribe(
            [
                (f"{MQTT_BASE_TOPIC}/telemetry", 0),
                (f"{MQTT_BASE_TOPIC}/status", 1),
                (f"{MQTT_BASE_TOPIC}/events", 1),
            ]
        )
        logger.info("Connected to MQTT broker at %s:%s", MQTT_HOST, MQTT_PORT)

    def _on_disconnect(self, client, userdata, disconnect_flags, reason_code, properties):
        self.connected = False
        if reason_code != 0:
            logger.warning("MQTT disconnected: %s", reason_code)

    def _on_message(self, client, userdata, message):
        try:
            raw = message.payload.decode("utf-8")
            if message.topic == f"{MQTT_BASE_TOPIC}/telemetry":
                self._handle_telemetry(raw)
            elif message.topic == f"{MQTT_BASE_TOPIC}/status":
                self._handle_status(raw)
            elif message.topic == f"{MQTT_BASE_TOPIC}/events":
                event = json.loads(raw)
                if not isinstance(event, dict):
                    raise ValueError("event payload must be a JSON object")
                self.store.save_device_event(
                    str(event.get("device_id", "unknown")),
                    str(event.get("event", event.get("type", "event"))),
                    raw,
                )
        except (UnicodeDecodeError, json.JSONDecodeError, ValidationError, ValueError) as exc:
            logger.warning("Discarded invalid message on %s: %s", message.topic, exc)
        except Exception:
            logger.exception("Failed to process MQTT message on %s", message.topic)

    def _handle_telemetry(self, raw: str):
        telemetry = Telemetry.model_validate_json(raw)
        if not self.store.save_telemetry(telemetry):
            logger.info("Ignored duplicate telemetry %s:%s", telemetry.device_id, telemetry.sequence)
            return
        with self._lock:
            self._latest[telemetry.device_id] = {
                "telemetry": telemetry.model_dump(mode="json"),
                "received_at": datetime.now(timezone.utc).isoformat(),
            }

    def _handle_status(self, raw: str):
        status = DeviceStatus.model_validate_json(raw)
        self.store.save_device_event(status.device_id, status.status, raw)
        with self._lock:
            current = self._latest.setdefault(status.device_id, {})
            current["device_status"] = status.model_dump(mode="json")

    def latest(self) -> dict[str, dict]:
        with self._lock:
            return {device_id: dict(value) for device_id, value in self._latest.items()}
