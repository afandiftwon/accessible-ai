from datetime import datetime, timezone
from typing import Literal
from pydantic import BaseModel, ConfigDict, Field, field_validator

DetectionLabel = Literal["Mobil", "Motor", "Orang"]


class DetectionItem(BaseModel):
    model_config = ConfigDict(extra="forbid")
    label: DetectionLabel
    confidence: float = Field(ge=0.0, le=1.0)
    bbox: list[float] = Field(min_length=4, max_length=4)
    description: str = Field(min_length=1, max_length=240)

    @field_validator("bbox")
    @classmethod
    def finite_bbox(cls, value: list[float]) -> list[float]:
        if any(not (-1_000_000 < item < 1_000_000) for item in value):
            raise ValueError("bbox contains an invalid coordinate")
        return value


class FrameInfo(BaseModel):
    width: int = Field(gt=0)
    height: int = Field(gt=0)


class DetectionMessage(BaseModel):
    model_config = ConfigDict(extra="forbid")
    device_id: str
    sequence: int = Field(ge=0)
    timestamp: datetime = Field(default_factory=lambda: datetime.now(timezone.utc))
    detections: list[DetectionItem]
    inference_latency_ms: float = Field(ge=0)
    frame: FrameInfo
    status: Literal["success"] = "success"
