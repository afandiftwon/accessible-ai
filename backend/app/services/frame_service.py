from time import monotonic
from threading import Lock
from app.inference.preprocessing import preprocess_jpeg, ImagePreprocessingError


class FrameRejected(ValueError):
    pass


class FrameService:
    def __init__(self, settings, cache, detection_service, publisher) -> None:
        self.settings = settings
        self.cache = cache
        self.detection_service = detection_service
        self.publisher = publisher
        self._lock = Lock()
        self._last_frame_at = 0.0

    def process(self, jpeg: bytes, device_id: str, sequence: int) -> dict:
        if len(jpeg) > self.settings.frame_max_size:
            raise FrameRejected("Frame payload exceeds configured maximum size")
        if device_id != self.settings.device_id:
            raise FrameRejected("Invalid device ID")
        with self._lock:
            now = monotonic()
            if now - self._last_frame_at < self.settings.frame_min_interval_ms / 1000:
                raise FrameRejected("Frame rate limit exceeded")
            if not self.cache.accept_sequence("frame", sequence):
                raise FrameRejected("Duplicate or stale sequence")
            self._last_frame_at = now
        try:
            image = preprocess_jpeg(jpeg)
            detection = self.detection_service.detect(image, sequence, image.width, image.height)
            self.cache.set("detection", detection.model_dump(mode="json"))
            self.cache.set("latest_inference_latency_ms", detection.inference_latency_ms)
            # One latest frame only; bounded to one JPEG payload.
            self.cache.set("latest_frame_jpeg", jpeg)
            self.cache.set("latest_frame_updated_at", detection.timestamp.isoformat())
            published = self.publisher.publish(detection)
            return {"status": "success", "device_id": device_id, "sequence": sequence,
                    "detections": len(detection.detections), "mqtt_published": published,
                    "inference_latency_ms": detection.inference_latency_ms}
        except ImagePreprocessingError as exc:
            self.cache.record_error("frame", str(exc))
            raise FrameRejected(str(exc)) from exc
        except Exception as exc:
            self.cache.record_error("inference", str(exc))
            raise
