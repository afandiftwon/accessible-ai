import tempfile
import unittest
from pathlib import Path

from app.schemas.telemetry import Telemetry
from app.storage.sqlite_store import SQLiteStore


class StorageTests(unittest.TestCase):
    def test_persists_valid_telemetry_and_ignores_duplicate_sequence(self):
        payload = {
            "device_id": "accessable-001",
            "sequence": 8,
            "timestamp": None,
            "uptime_ms": 1000,
            "detection": {
                "label": "person",
                "confidence": 0.92,
                "center_x": 0.51,
                "center_y": 0.42,
                "valid": True,
            },
            "distance": {"value_cm": 75.2, "valid": True},
            "obstacle": {"status": "WASPADA"},
            "system": {"wifi": True, "mqtt": True, "camera": True, "ultrasonic": True},
        }
        with tempfile.TemporaryDirectory() as directory:
            store = SQLiteStore(Path(directory) / "test.db")
            telemetry = Telemetry.model_validate(payload)
            self.assertTrue(store.save_telemetry(telemetry))
            self.assertFalse(store.save_telemetry(telemetry))
            self.assertEqual(len(store.latest()), 1)


if __name__ == "__main__":
    unittest.main()
