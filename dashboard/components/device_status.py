import streamlit as st


def render_status(state: dict) -> None:
    st.subheader("System status")
    cols = st.columns(4)
    values = [
        ("FastAPI", state.get("fastapi_status", "unknown")),
        ("MQTT", state.get("mqtt_status", "unknown")),
        ("Cloudflare Tunnel", state.get("tunnel_status", "unknown")),
        ("ESP32-CAM", _device_value(state.get("camera_status"))),
    ]
    for col, (label, value) in zip(cols, values):
        col.metric(label, str(value))
    devkit = _device_value(state.get("devkit_status"))
    st.metric("ESP32 DevKit", devkit)


def _device_value(value) -> str:
    if not isinstance(value, dict):
        return "unknown"
    return str(value.get("status", value.get("state", "unknown")))
