from datetime import datetime, timezone
from time import perf_counter
from app.inference.edge_impulse import InferenceEngine
from app.schemas.detection import DetectionItem, DetectionMessage, FrameInfo


class DetectionService:
    def __init__(self, engine: InferenceEngine, threshold: float, device_id: str) -> None:
        self.engine = engine
        self.threshold = threshold
        self.device_id = device_id

    def detect(self, image, sequence: int, original_width: int, original_height: int) -> DetectionMessage:
        started = perf_counter()
        raw = self.engine.predict(image)
        latency_ms = (perf_counter() - started) * 1000
        detections: list[DetectionItem] = []
        for item in raw:
            if item.label not in {"Mobil", "Motor", "Orang"} or item.confidence < self.threshold:
                continue
            cx = item.x + item.width / 2
            region = "kiri" if cx < 1 / 3 else "kanan" if cx > 2 / 3 else "tengah"
            detections.append(DetectionItem(
                label=item.label, confidence=float(item.confidence),
                bbox=[float(item.x * 320), float(item.y * 320), float(item.width * 320), float(item.height * 320)],
                description=f"{item.label} terdeteksi di area {region} kamera.",
            ))
        return DetectionMessage(
            device_id=self.device_id, sequence=sequence,
            timestamp=datetime.now(timezone.utc), detections=detections,
            inference_latency_ms=round(latency_ms, 3), frame=FrameInfo(width=320, height=320),
        )
