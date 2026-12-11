from datetime import datetime
from typing import Literal
from pydantic import BaseModel, ConfigDict, Field, StrictBool


class DistanceData(BaseModel):
    model_config = ConfigDict(extra="forbid")
    value_cm: float | None = Field(default=None, ge=0, le=1000)
    valid: StrictBool


class BuzzerData(BaseModel):
    model_config = ConfigDict(extra="forbid")
    state: Literal["active", "inactive"]
    pattern: str = Field(max_length=40)


class SystemData(BaseModel):
    model_config = ConfigDict(extra="forbid")
    wifi: StrictBool
    mqtt: StrictBool
    ultrasonic: StrictBool
    oled: StrictBool
    buzzer: StrictBool


class TelemetryMessage(BaseModel):
    model_config = ConfigDict(extra="forbid")
    device_id: str
    sequence: int = Field(ge=0)
    timestamp: datetime | None = None
    uptime_ms: int = Field(ge=0)
    distance: DistanceData
    buzzer: BuzzerData
    system: SystemData
