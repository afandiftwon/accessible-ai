import json
import logging
from pydantic import ValidationError
from app.schemas.telemetry import TelemetryMessage

logger = logging.getLogger(__name__)


class MqttMessageHandler:
    def __init__(self, cache, expected_device_id: str) -> None:
        self.cache = cache
        self.expected_device_id = expected_device_id

    def handle(self, topic: str, payload: bytes) -> bool:
        if len(payload) > 16_384:
            self.cache.record_error("mqtt", f"Rejected oversized payload on {topic}")
            return False
        try:
            data = json.loads(payload.decode("utf-8"))
            if not isinstance(data, dict):
                raise ValueError("MQTT payload must be a JSON object")
            if topic == "accessable-001/telemetry":
                model = TelemetryMessage.model_validate(data)
                if model.device_id != self.expected_device_id:
                    return False
                if not self.cache.accept_sequence("telemetry", model.sequence):
                    return False
                self.cache.set("telemetry", model.model_dump(mode="json"))
                return True
            if topic == "accessable-001/status":
                device_id = data.get("device_id")
                if device_id != self.expected_device_id:
                    return False
                if "sequence" in data:
                    sequence = data["sequence"]
                    if not isinstance(sequence, int) or sequence < 0 or not self.cache.accept_sequence(f"status:{data.get('device')}", sequence):
                        return False
                device = data.get("device")
                target = {"esp32-cam": "camera_status", "esp32-devkit": "devkit_status", "backend": "backend_status"}.get(device)
                if target is None:
                    return False
                self.cache.set(target, data)
                return True
            if topic == "accessable-001/events":
                if data.get("device_id") != self.expected_device_id:
                    return False
                if "sequence" in data:
                    sequence = data["sequence"]
                    if not isinstance(sequence, int) or sequence < 0 or not self.cache.accept_sequence("events", sequence):
                        return False
                self.cache.set("latest_event", data)
                return True
            return False
        except (UnicodeDecodeError, json.JSONDecodeError, ValidationError, ValueError, TypeError) as exc:
            logger.warning("Rejected MQTT payload on %s: %s", topic, exc)
            self.cache.record_error("mqtt", f"Invalid payload on {topic}: {exc}")
            return False
