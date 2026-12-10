import json
import sqlite3
from contextlib import contextmanager
from datetime import datetime, timezone
from pathlib import Path
from typing import Iterator

from app.schemas.telemetry import Telemetry


class SQLiteStore:
    def __init__(self, path: Path):
        self.path = path
        self.path.parent.mkdir(parents=True, exist_ok=True)
        self.initialize()

    @contextmanager
    def connect(self) -> Iterator[sqlite3.Connection]:
        connection = sqlite3.connect(self.path, timeout=10)
        connection.row_factory = sqlite3.Row
        try:
            yield connection
            connection.commit()
        except Exception:
            connection.rollback()
            raise
        finally:
            connection.close()

    def initialize(self):
        with self.connect() as connection:
            connection.execute(
                """
                CREATE TABLE IF NOT EXISTS telemetry (
                    id INTEGER PRIMARY KEY AUTOINCREMENT,
                    device_id TEXT NOT NULL,
                    sequence INTEGER NOT NULL,
                    received_at TEXT NOT NULL,
                    payload TEXT NOT NULL,
                    UNIQUE(device_id, sequence)
                )
                """
            )
            connection.execute(
                """
                CREATE TABLE IF NOT EXISTS device_events (
                    id INTEGER PRIMARY KEY AUTOINCREMENT,
                    device_id TEXT NOT NULL,
                    status TEXT NOT NULL,
                    received_at TEXT NOT NULL,
                    payload TEXT NOT NULL
                )
                """
            )

    def save_telemetry(self, telemetry: Telemetry) -> bool:
        received_at = datetime.now(timezone.utc).isoformat()
        with self.connect() as connection:
            cursor = connection.execute(
                """
                INSERT OR IGNORE INTO telemetry
                    (device_id, sequence, received_at, payload)
                VALUES (?, ?, ?, ?)
                """,
                (
                    telemetry.device_id,
                    telemetry.sequence,
                    received_at,
                    telemetry.model_dump_json(),
                ),
            )
            return cursor.rowcount == 1

    def save_device_event(self, device_id: str, status: str, payload: str):
        with self.connect() as connection:
            connection.execute(
                "INSERT INTO device_events (device_id, status, received_at, payload) VALUES (?, ?, ?, ?)",
                (device_id, status, datetime.now(timezone.utc).isoformat(), payload),
            )

    def latest(self, limit: int = 100) -> list[dict]:
        with self.connect() as connection:
            rows = connection.execute(
                "SELECT received_at, payload FROM telemetry ORDER BY id DESC LIMIT ?",
                (limit,),
            ).fetchall()
        return [
            {"received_at": row["received_at"], "telemetry": json.loads(row["payload"])}
            for row in reversed(rows)
        ]

    def events(self, limit: int = 50) -> list[dict]:
        with self.connect() as connection:
            rows = connection.execute(
                "SELECT device_id, status, received_at FROM device_events ORDER BY id DESC LIMIT ?",
                (limit,),
            ).fetchall()
        return [dict(row) for row in rows]
