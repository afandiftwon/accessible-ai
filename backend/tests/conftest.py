import io
import pytest
from fastapi.testclient import TestClient
from PIL import Image
from app.config.settings import Settings
from app.main import app


@pytest.fixture
def settings(monkeypatch):
    configured = Settings(api_token="test-secret", device_id="accessable-001", inference_mode="mock",
                          frame_max_size=100_000, frame_min_interval_ms=0, mqtt_host="")
    monkeypatch.setattr("app.main.get_settings", lambda: configured)
    return configured


@pytest.fixture
def client(settings):
    with TestClient(app) as test_client:
        yield test_client


@pytest.fixture
def jpeg_bytes():
    image = Image.new("RGB", (640, 480), "navy")
    buffer = io.BytesIO()
    image.save(buffer, format="JPEG")
    return buffer.getvalue()


@pytest.fixture
def auth_headers():
    return {"Authorization": "Bearer test-secret", "X-Device-Id": "accessable-001",
            "X-Sequence-Id": "1", "Content-Type": "image/jpeg"}
