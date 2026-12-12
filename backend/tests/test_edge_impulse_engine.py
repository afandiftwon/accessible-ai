import os
from pathlib import Path

import numpy as np
import pytest
from PIL import Image

from app.inference.edge_impulse import EdgeImpulseEimEngine, InferenceUnavailable


class FakeImageImpulseRunner:
    response = {"result": {"bounding_boxes": [
        {"label": "Orang", "value": 0.9, "x": 32, "y": 48, "width": 160, "height": 120}
    ]}}
    instances = []

    def __init__(self, model_path):
        self.model_path = Path(model_path)
        self.stopped = False
        self.instances.append(self)

    def init(self):
        assert os.access(self.model_path, os.X_OK)
        return {"model_parameters": {
            "image_input_width": 320,
            "image_input_height": 480,
            "image_channel_count": 3,
        }}

    def get_features_from_image_auto_studio_settings(self, image):
        assert isinstance(image, np.ndarray)
        return [1.0], image

    def classify(self, features):
        assert features == [1.0]
        return self.response

    def stop(self):
        self.stopped = True


def test_edge_impulse_engine_runs_boxes_and_closes_runner(tmp_path, monkeypatch):
    monkeypatch.setattr(
        "edge_impulse_linux.image.ImageImpulseRunner",
        FakeImageImpulseRunner,
    )
    FakeImageImpulseRunner.instances.clear()
    model_path = tmp_path / "model.eim"
    model_path.write_bytes(b"test model")

    engine = EdgeImpulseEimEngine(str(model_path))
    detections = engine.predict(Image.new("RGB", (320, 320)))
    engine.close()

    assert len(detections) == 1
    assert detections[0].label == "Orang"
    assert detections[0].confidence == 0.9
    assert detections[0].x == pytest.approx(0.1)
    assert detections[0].y == pytest.approx(0.1)
    assert detections[0].width == pytest.approx(0.5)
    assert detections[0].height == pytest.approx(0.25)
    assert FakeImageImpulseRunner.instances[0].stopped


def test_edge_impulse_engine_rejects_non_detection_model(tmp_path, monkeypatch):
    monkeypatch.setattr(
        "edge_impulse_linux.image.ImageImpulseRunner",
        FakeImageImpulseRunner,
    )
    FakeImageImpulseRunner.instances.clear()
    monkeypatch.setattr(
        FakeImageImpulseRunner,
        "response",
        {"result": {"classification": {"Orang": 0.9}}},
    )
    model_path = tmp_path / "model.eim"
    model_path.write_bytes(b"test model")

    engine = EdgeImpulseEimEngine(str(model_path))
    with pytest.raises(InferenceUnavailable, match="bounding_boxes"):
        engine.predict(Image.new("RGB", (320, 320)))
    engine.close()
