from dataclasses import dataclass
from pathlib import Path
from PIL import Image


@dataclass(frozen=True)
class RawDetection:
    label: str
    confidence: float
    x: float
    y: float
    width: float
    height: float


class InferenceUnavailable(RuntimeError):
    pass


class InferenceEngine:
    def predict(self, image: Image.Image) -> list[RawDetection]:
        raise NotImplementedError


class MockInferenceEngine(InferenceEngine):
    """Deterministic no-detection mock. Replace in tests when detections are needed."""
    def predict(self, image: Image.Image) -> list[RawDetection]:
        if image.size != (320, 320) or image.mode != "RGB":
            raise ValueError("Inference input must be 320x320 RGB")
        return []


class EdgeImpulseEimEngine(InferenceEngine):
    """Fail-closed adapter: no undocumented .eim CLI or Python API is assumed."""
    def __init__(self, model_path: str) -> None:
        path = Path(model_path).expanduser() if model_path else None
        if path is None or not path.is_file():
            raise InferenceUnavailable("EDGE_IMPULSE_MODEL_PATH is empty or model file does not exist")
        self.model_path = path
        raise InferenceUnavailable(
            "The .eim runtime adapter is not configured. Supply a verified Linux SDK/runtime "
            "integration for this exported model; no CLI/API has been assumed."
        )

    def predict(self, image: Image.Image) -> list[RawDetection]:
        raise InferenceUnavailable("Edge Impulse runtime is not configured")
