import io
import json
from datetime import datetime, timezone
import pytest
from PIL import Image
from pydantic import ValidationError
from app.inference.preprocessing import preprocess_jpeg
from app.inference.edge_impulse import MockInferenceEngine, RawDetection
from app.schemas.detection import DetectionMessage
from app.schemas.telemetry import TelemetryMessage
from app.services.detection_service import DetectionService
from app.state.cache import StateCache
from app.mqtt.subscriber import MqttMessageHandler


def make_jpeg():
    buf = io.BytesIO()
    Image.new("RGB", (640, 480), "white").save(buf, "JPEG")
    return buf.getvalue()


def test_preprocessing_dimensions_and_mode():
    result = preprocess_jpeg(make_jpeg())
    assert result.size == (320, 320)
    assert result.mode == "RGB"


def test_preprocessing_rejects_invalid_image():
    with pytest.raises(ValueError):
        preprocess_jpeg(b"invalid")


def test_detection_schema():
    message = DetectionMessage(device_id="accessable-001", sequence=2, timestamp=datetime.now(timezone.utc),
        detections=[], inference_latency_ms=1.2, frame={"width": 320, "height": 320}, status="success")
    assert message.status == "success"
    with pytest.raises(ValidationError):
        DetectionMessage(device_id="x", sequence=0, detections=[{"label": "Cone", "confidence": .9,
            "bbox": [0, 0, 1, 1], "description": "bad"}], inference_latency_ms=1,
            frame={"width": 320, "height": 320})


def test_telemetry_schema():
    payload = {"device_id": "accessable-001", "sequence": 3, "timestamp": None, "uptime_ms": 100,
        "distance": {"value_cm": 75.2, "valid": True}, "buzzer": {"state": "active", "pattern": "slow_beep"},
        "system": {"wifi": True, "mqtt": True, "ultrasonic": True, "oled": True, "buzzer": True}}
    assert TelemetryMessage.model_validate(payload).distance.value_cm == 75.2
    payload["buzzer"]["state"] = "inactive"
    assert TelemetryMessage.model_validate(payload).buzzer.state == "inactive"
    payload["detection"] = {}
    with pytest.raises(ValidationError):
        TelemetryMessage.model_validate(payload)
    del payload["detection"]
    payload["distance"]["valid"] = "yes"
    with pytest.raises(ValidationError):
        TelemetryMessage.model_validate(payload)


def test_cache_bounded_history_and_sequence():
    cache = StateCache(history_limit=2)
    assert cache.accept_sequence("telemetry", 1)
    assert not cache.accept_sequence("telemetry", 1)
    assert not cache.accept_sequence("telemetry", 0)
    for i in range(3):
        cache.record_error("test", str(i))
    assert len(cache.snapshot()["errors"]) == 2


def test_mqtt_payload_validation_and_sequence():
    cache = StateCache()
    handler = MqttMessageHandler(cache, "accessable-001")
    payload = {"device_id": "accessable-001", "sequence": 2, "timestamp": None, "uptime_ms": 100,
        "distance": {"value_cm": 50.0, "valid": True}, "buzzer": {"state": "active", "pattern": "slow_beep"},
        "system": {"wifi": True, "mqtt": True, "ultrasonic": True, "oled": True, "buzzer": True}}
    raw = json.dumps(payload).encode()
    assert handler.handle("accessable-001/telemetry", raw)
    assert not handler.handle("accessable-001/telemetry", raw)
    payload["device_id"] = "other"
    assert not handler.handle("accessable-001/telemetry", json.dumps(payload).encode())


def test_mqtt_devkit_status_requires_device_and_updates_cache():
    cache = StateCache()
    handler = MqttMessageHandler(cache, "accessable-001")
    payload = {"device_id": "accessable-001", "device": "esp32-devkit", "status": "online"}

    assert handler.handle("accessable-001/status", json.dumps(payload).encode())
    assert cache.get("devkit_status")["status"] == "online"


def test_mock_inference():
    engine = MockInferenceEngine()
    assert engine.predict(Image.new("RGB", (320, 320))) == []


def test_detection_service_filters_and_maps_region():
    class FakeEngine:
        def predict(self, image):
            return [RawDetection("Mobil", .8, .1, .1, .2, .2), RawDetection("Motor", .4, .2, .2, .2, .2)]
    service = DetectionService(FakeEngine(), .5, "accessable-001")
    result = service.detect(Image.new("RGB", (320, 320)), 9, 640, 480)
    assert len(result.detections) == 1
    assert result.detections[0].label == "Mobil"
    assert "kiri" in result.detections[0].description
