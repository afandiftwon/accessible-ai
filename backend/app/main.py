import logging
from contextlib import asynccontextmanager
from fastapi import FastAPI
from app.api.routes import router
from app.config.settings import get_settings
from app.inference.edge_impulse import MockInferenceEngine, EdgeImpulseEimEngine
from app.mqtt.client import MqttManager
from app.mqtt.publisher import DetectionPublisher
from app.mqtt.subscriber import MqttMessageHandler
from app.services.detection_service import DetectionService
from app.services.frame_service import FrameService
from app.state.cache import StateCache

logging.basicConfig(level=logging.INFO)


@asynccontextmanager
async def lifespan(app: FastAPI):
    settings = get_settings()
    cache = StateCache()
    cache.set("fastapi_status", "online")
    cache.set("tunnel_status", settings.tunnel_status)
    if settings.inference_mode == "mock":
        engine = MockInferenceEngine()
    elif settings.inference_mode == "edge-impulse":
        engine = EdgeImpulseEimEngine(settings.edge_impulse_model_path)
    else:
        raise RuntimeError("INFERENCE_MODE must be 'mock' or 'edge-impulse'")
    detection_service = DetectionService(engine, settings.confidence_threshold, settings.device_id)
    mqtt_handler = MqttMessageHandler(cache, settings.device_id)
    mqtt_manager = MqttManager(settings, mqtt_handler.handle, lambda value: cache.set("mqtt_status", value))
    publisher = DetectionPublisher(mqtt_manager)
    app.state.settings = settings
    app.state.cache = cache
    app.state.frame_service = FrameService(settings, cache, detection_service, publisher)
    mqtt_manager.start()
    try:
        yield
    finally:
        mqtt_manager.stop()
        engine.close()
        cache.set("fastapi_status", "stopped")


app = FastAPI(title="AccessAble AI API", version="1.0.0", lifespan=lifespan)
app.include_router(router)
