from datetime import datetime
from typing import Literal

from pydantic import BaseModel, ConfigDict, Field, model_validator


ObstacleStatus = Literal["AMAN", "WASPADA", "BAHAYA", "UNKNOWN"]


class Detection(BaseModel):
    model_config = ConfigDict(extra="ignore")

    label: str = Field(default="", max_length=64)
    confidence: float = Field(default=0.0, ge=0.0, le=1.0)
    center_x: float = Field(default=0.0, ge=0.0, le=1.0)
    center_y: float = Field(default=0.0, ge=0.0, le=1.0)
    valid: bool = False


class Distance(BaseModel):
    model_config = ConfigDict(extra="ignore")

    value_cm: float | None = Field(default=None, ge=2.0, le=400.0)
    valid: bool

    @model_validator(mode="after")
    def require_value_when_valid(self):
        if self.valid and self.value_cm is None:
            raise ValueError("distance.value_cm must be set when distance.valid is true")
        return self


class Obstacle(BaseModel):
    model_config = ConfigDict(extra="ignore")

    status: ObstacleStatus


class SystemStatus(BaseModel):
    model_config = ConfigDict(extra="ignore")

    wifi: bool
    mqtt: bool
    camera: bool
    ultrasonic: bool


class Telemetry(BaseModel):
    model_config = ConfigDict(extra="ignore")

    device_id: str = Field(min_length=1, max_length=64)
    sequence: int = Field(ge=0)
    timestamp: datetime | None = None
    uptime_ms: int = Field(ge=0)
    detection: Detection
    distance: Distance
    obstacle: Obstacle
    system: SystemStatus


class DeviceStatus(BaseModel):
    model_config = ConfigDict(extra="ignore")

    device_id: str = Field(min_length=1, max_length=64)
    status: Literal["online", "offline"]
    timestamp: datetime | None = None
    uptime_ms: int = Field(default=0, ge=0)
