from functools import lru_cache
from pathlib import Path
from pydantic import Field
from pydantic_settings import BaseSettings, SettingsConfigDict

PROJECT_ROOT = Path(__file__).resolve().parents[3]


class Settings(BaseSettings):
    model_config = SettingsConfigDict(
        env_file=PROJECT_ROOT / ".env",
        env_file_encoding="utf-8",
        extra="ignore",
    )

    api_token: str = ""
    device_id: str = "accessable-001"
    mqtt_host: str = ""
    mqtt_port: int = 8883
    mqtt_tls: bool = True
    mqtt_username: str = ""
    mqtt_password: str = ""
    mqtt_client_id: str = "accessable-backend"
    edge_impulse_model_path: str = ""
    inference_mode: str = "mock"
    frame_max_size: int = 2_000_000
    confidence_threshold: float = Field(default=0.5, ge=0.0, le=1.0)
    frame_min_interval_ms: int = 250
    camera_status_timeout_seconds: float = Field(default=5.0, gt=0)
    inference_timeout_seconds: float = 10.0
    dashboard_api_url: str = "http://127.0.0.1:8000"
    dashboard_api_token: str = ""
    dashboard_refresh_seconds: int = 2
    tunnel_status: str = "unknown"
    log_level: str = "INFO"

    @property
    def mqtt_enabled(self) -> bool:
        return bool(self.mqtt_host and self.mqtt_username and self.mqtt_password)


@lru_cache(maxsize=1)
def get_settings() -> Settings:
    return Settings()
