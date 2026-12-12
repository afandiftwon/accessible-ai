from __future__ import annotations
import logging
import ssl
import json
try:
    import paho.mqtt.client as mqtt
    from paho.mqtt.enums import CallbackAPIVersion
except ImportError:  # Optional only for mock/unit-test environments.
    mqtt = None
    CallbackAPIVersion = None

logger = logging.getLogger(__name__)


class MqttManager:
    """Single Paho network loop; Paho handles reconnect with exponential backoff."""
    def __init__(self, settings, on_message, on_state) -> None:
        self.settings = settings
        self.on_payload = on_message
        self.on_state = on_state
        self.client: mqtt.Client | None = None

    def start(self) -> None:
        if not self.settings.mqtt_enabled:
            self.on_state("disabled: MQTT credentials/host are not configured")
            return
        if mqtt is None:
            self.on_state("unavailable: install paho-mqtt")
            return
        self.client = mqtt.Client(CallbackAPIVersion.VERSION2, client_id=self.settings.mqtt_client_id)
        self.client.username_pw_set(self.settings.mqtt_username, self.settings.mqtt_password)
        if self.settings.mqtt_tls:
            self.client.tls_set(cert_reqs=ssl.CERT_REQUIRED, tls_version=ssl.PROTOCOL_TLS_CLIENT)
        self.client.reconnect_delay_set(min_delay=1, max_delay=60)
        self.client.will_set(
            "accessable-001/status",
            json.dumps({"device_id": self.settings.device_id, "device": "backend", "status": "offline"}),
            qos=1,
            retain=True,
        )
        self.client.on_connect = self._on_connect
        self.client.on_disconnect = self._on_disconnect
        self.client.on_message = self._on_message
        try:
            self.client.connect_async(self.settings.mqtt_host, self.settings.mqtt_port, keepalive=45)
            self.client.loop_start()
            self.on_state("connecting")
        except Exception as exc:
            logger.exception("Could not start MQTT client")
            self.on_state(f"disconnected: {exc}")

    def _on_connect(self, client, userdata, flags, reason_code, properties) -> None:
        if reason_code.is_failure:
            self.on_state("disconnected")
            return
        self.on_state("connected")
        client.publish(
            "accessable-001/status",
            json.dumps({"device_id": self.settings.device_id, "device": "backend", "status": "online"}),
            qos=1,
            retain=True,
        )
        for topic, qos in (
            ("accessable-001/telemetry", 0),
            ("accessable-001/status", 1),
            ("accessable-001/events", 1),
        ):
            client.subscribe(topic, qos=qos)

    def _on_disconnect(self, client, userdata, disconnect_flags, reason_code, properties) -> None:
        self.on_state("disconnected")

    def _on_message(self, client, userdata, message) -> None:
        self.on_payload(message.topic, message.payload)

    def publish(self, topic: str, payload: str, qos: int = 0, retain: bool = False) -> bool:
        if mqtt is None or not self.client or not self.client.is_connected():
            return False
        info = self.client.publish(topic, payload, qos=qos, retain=retain)
        return info.rc == mqtt.MQTT_ERR_SUCCESS

    def stop(self) -> None:
        if self.client:
            try:
                self.client.disconnect()
                self.client.loop_stop()
            except Exception:
                logger.exception("Error stopping MQTT client")
