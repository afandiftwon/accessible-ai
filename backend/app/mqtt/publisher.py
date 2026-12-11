import json
from app.schemas.detection import DetectionMessage


class DetectionPublisher:
    def __init__(self, mqtt_manager) -> None:
        self.mqtt = mqtt_manager

    def publish(self, message: DetectionMessage) -> bool:
        payload = message.model_dump_json()
        return self.mqtt.publish("accessable-001/detection", payload, qos=1, retain=False)
