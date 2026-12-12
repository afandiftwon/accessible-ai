from types import SimpleNamespace

import pytest

from app.mqtt import client as mqtt_client


@pytest.mark.parametrize("mqtt_tls", [False, True])
def test_mqtt_manager_configures_tls_only_when_enabled(monkeypatch, mqtt_tls):
    calls = {"tls_set": 0}

    class FakeClient:
        def __init__(self, *args, **kwargs):
            pass

        def username_pw_set(self, *args):
            pass

        def tls_set(self, **kwargs):
            calls["tls_set"] += 1

        def reconnect_delay_set(self, **kwargs):
            pass

        def will_set(self, *args, **kwargs):
            pass

        def connect_async(self, *args, **kwargs):
            pass

        def loop_start(self):
            pass

    monkeypatch.setattr(mqtt_client.mqtt, "Client", FakeClient)
    settings = SimpleNamespace(
        mqtt_enabled=True,
        mqtt_tls=mqtt_tls,
        mqtt_client_id="test-client",
        mqtt_username="user",
        mqtt_password="password",
        mqtt_host="localhost",
        mqtt_port=1883,
        device_id="accessable-001",
    )
    manager = mqtt_client.MqttManager(settings, lambda *args: None, lambda *args: None)

    manager.start()

    assert calls["tls_set"] == int(mqtt_tls)
