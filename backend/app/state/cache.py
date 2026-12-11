from collections import deque
from datetime import datetime, timezone
from threading import RLock
from typing import Any


class StateCache:
    """Thread-safe latest-state cache with bounded event/error history."""
    def __init__(self, history_limit: int = 50) -> None:
        self._lock = RLock()
        self._data: dict[str, Any] = {
            "detection": None, "telemetry": None, "camera_status": None,
            "devkit_status": None, "backend_status": None, "fastapi_status": "starting", "mqtt_status": "disabled",
            "tunnel_status": "unknown", "latest_inference_latency_ms": None,
            "latest_frame_jpeg": None, "latest_frame_updated_at": None,
            "latest_error": None, "updated_at": self._now(),
        }
        self._last_sequences: dict[str, int] = {}
        self._errors: deque[dict[str, str]] = deque(maxlen=history_limit)

    @staticmethod
    def _now() -> str:
        return datetime.now(timezone.utc).isoformat()

    def set(self, key: str, value: Any) -> None:
        with self._lock:
            self._data[key] = value
            self._data[f"{key}_updated_at"] = self._now()
            self._data["updated_at"] = self._now()

    def get(self, key: str, default: Any = None) -> Any:
        with self._lock:
            return self._data.get(key, default)

    def snapshot(self, include_frame: bool = False) -> dict[str, Any]:
        with self._lock:
            result = dict(self._data)
            result["errors"] = list(self._errors)
            result["sequences"] = dict(self._last_sequences)
            if not include_frame:
                result.pop("latest_frame_jpeg", None)
            return result

    def accept_sequence(self, stream: str, sequence: int) -> bool:
        with self._lock:
            previous = self._last_sequences.get(stream, -1)
            if sequence <= previous:
                return False
            self._last_sequences[stream] = sequence
            return True

    def record_error(self, source: str, message: str) -> None:
        item = {"source": source, "message": message[:500], "timestamp": self._now()}
        with self._lock:
            self._data["latest_error"] = item
            self._errors.append(item)
            self._data["updated_at"] = self._now()
