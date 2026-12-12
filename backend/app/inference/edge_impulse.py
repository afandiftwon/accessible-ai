from dataclasses import dataclass
import math
import shutil
import tempfile
from threading import Lock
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

    def close(self) -> None:
        pass


class MockInferenceEngine(InferenceEngine):
    """Deterministic no-detection mock. Replace in tests when detections are needed."""
    def predict(self, image: Image.Image) -> list[RawDetection]:
        if image.size != (320, 320) or image.mode != "RGB":
            raise ValueError("Inference input must be 320x320 RGB")
        return []


class EdgeImpulseEimEngine(InferenceEngine):
    """Run an Edge Impulse Linux image model through its official Python SDK."""
    def __init__(self, model_path: str) -> None:
        path = Path(model_path).expanduser() if model_path else None
        if path is None or not path.is_file():
            raise InferenceUnavailable("EDGE_IMPULSE_MODEL_PATH is empty or model file does not exist")

        try:
            import numpy as np
            from edge_impulse_linux.image import ImageImpulseRunner
        except ImportError as exc:
            raise InferenceUnavailable(
                "Install backend requirements to use the Edge Impulse Linux image SDK"
            ) from exc

        self.model_path = path.resolve()
        self._numpy = np
        self._lock = Lock()
        self._runner = None
        self._model_tempdir = tempfile.TemporaryDirectory(prefix="edge-impulse-model-")

        executable_path = Path(self._model_tempdir.name) / path.name
        try:
            shutil.copyfile(self.model_path, executable_path)
            executable_path.chmod(0o700)
            self._runner = ImageImpulseRunner(str(executable_path))
            model_info = self._runner.init()
            parameters = model_info["model_parameters"]
            self._input_width = int(parameters["image_input_width"])
            self._input_height = int(parameters["image_input_height"])
            channels = int(parameters["image_channel_count"])
            self.labels = tuple(str(label) for label in parameters.get("labels", []))
            if self._input_width <= 0 or self._input_height <= 0 or channels not in (1, 3):
                raise InferenceUnavailable("EIM model has unsupported image input parameters")
        except Exception as exc:
            self.close()
            if isinstance(exc, InferenceUnavailable):
                raise
            raise InferenceUnavailable(
                f"Could not initialize Edge Impulse model at {self.model_path}: {exc}"
            ) from exc

    def predict(self, image: Image.Image) -> list[RawDetection]:
        if image.mode != "RGB":
            image = image.convert("RGB")

        try:
            pixels = self._numpy.asarray(image)
            with self._lock:
                features, _ = self._runner.get_features_from_image_auto_studio_settings(pixels)
                response = self._runner.classify(features)
        except Exception as exc:
            raise InferenceUnavailable(f"Edge Impulse inference failed: {exc}") from exc

        result = response.get("result")
        if not isinstance(result, dict) or "bounding_boxes" not in result:
            raise InferenceUnavailable(
                "The EIM response does not contain object-detection bounding_boxes"
            )

        detections: list[RawDetection] = []
        for box in result["bounding_boxes"]:
            try:
                label = str(box["label"])
                confidence = float(box["value"])
                x = float(box["x"])
                y = float(box["y"])
                width = float(box["width"])
                height = float(box["height"])
            except (KeyError, TypeError, ValueError) as exc:
                raise InferenceUnavailable(
                    "The EIM response contains a malformed bounding box"
                ) from exc

            if (not label or not all(math.isfinite(value) for value in (confidence, x, y, width, height))
                    or not 0 <= confidence <= 1 or width < 0 or height < 0):
                raise InferenceUnavailable(
                    "The EIM response contains invalid bounding-box values"
                )

            detections.append(RawDetection(
                label=label,
                confidence=confidence,
                x=x / self._input_width,
                y=y / self._input_height,
                width=width / self._input_width,
                height=height / self._input_height,
            ))

        return detections

    def close(self) -> None:
        runner = getattr(self, "_runner", None)
        if runner is not None:
            runner.stop()
            self._runner = None

        model_tempdir = getattr(self, "_model_tempdir", None)
        if model_tempdir is not None:
            model_tempdir.cleanup()
            self._model_tempdir = None
