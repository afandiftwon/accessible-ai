import logging
import sys
from datetime import datetime, timezone
from pathlib import Path

import pandas as pd
import requests
import streamlit as st
from streamlit_autorefresh import st_autorefresh

BACKEND_PATH = Path(__file__).resolve().parents[1] / "backend"
sys.path.insert(0, str(BACKEND_PATH))

from app.config import CAMERA_URL, DATABASE_PATH, DEVICE_ID
from app.mqtt.subscriber import MQTTSubscriber
from app.storage.sqlite_store import SQLiteStore

logging.basicConfig(level=logging.INFO)

st.set_page_config(page_title="AccessAble AI", page_icon="🦯", layout="wide")


@st.cache_resource
def get_backend():
    store = SQLiteStore(DATABASE_PATH)
    subscriber = MQTTSubscriber(store)
    subscriber.start()
    return store, subscriber


store, subscriber = get_backend()
st_autorefresh(interval=1000, key="accessable-refresh")

st.title("AccessAble AI Dashboard")
st.caption("Monitoring prototipe sensor fusion — bukan alat navigasi keselamatan tervalidasi.")

devices = subscriber.latest()
device_data = devices.get(DEVICE_ID, {})
telemetry = device_data.get("telemetry", {})
received_at = device_data.get("received_at")
status_data = device_data.get("device_status", {})

if received_at:
    try:
        received_time = datetime.fromisoformat(received_at)
        if received_time.tzinfo is None:
            received_time = received_time.replace(tzinfo=timezone.utc)
        telemetry_age = (datetime.now(timezone.utc) - received_time).total_seconds()
    except ValueError:
        telemetry_age = float("inf")
else:
    telemetry_age = float("inf")

is_online = subscriber.connected and telemetry_age <= 5
detection = telemetry.get("detection", {})
distance = telemetry.get("distance", {})
obstacle = telemetry.get("obstacle", {})
system = telemetry.get("system", {})

status_label = obstacle.get("status", "UNKNOWN")
status_colors = {"AMAN": "green", "WASPADA": "orange", "BAHAYA": "red", "UNKNOWN": "gray"}

status_col, object_col, distance_col, mqtt_col = st.columns(4)
status_col.metric("Device", "ONLINE" if is_online else "OFFLINE")
object_label = detection.get("label", "") if detection.get("valid") else "NO OBJECT DETECTED"
object_col.metric("Objek", object_label.upper() or "UNKNOWN")
confidence = detection.get("confidence", 0.0)
object_col.caption(f"Confidence: {confidence:.1%}" if detection.get("valid") else "Tidak ada deteksi valid")
distance_value = distance.get("value_cm") if distance.get("valid") else None
distance_col.metric("Jarak", f"{distance_value:.1f} cm" if distance_value is not None else "INVALID")
mqtt_col.metric("MQTT Broker", "CONNECTED" if subscriber.connected else "DISCONNECTED")

st.markdown(
    f"### Status hambatan: :{status_colors.get(status_label, 'gray')}[{status_label}]"
)

left, right = st.columns([1.2, 1])
with left:
    st.subheader("Camera Preview")
    if CAMERA_URL:
        try:
            response = requests.get(CAMERA_URL, timeout=3)
            response.raise_for_status()
            st.image(response.content, caption="Snapshot ESP32-CAM", width="stretch")
        except requests.RequestException as exc:
            st.warning(f"Kamera tidak dapat diakses: {exc}")
    else:
        st.info("Atur ACCESSABLE_CAMERA_URL, misalnya http://192.168.1.50/capture.")

with right:
    st.subheader("Sensor Status")
    sensor_rows = [
        {"Komponen": "HC-SR04", "Status": "ACTIVE" if system.get("ultrasonic") else "INACTIVE"},
        {"Komponen": "Camera / AI", "Status": "ACTIVE" if system.get("camera") else "UNAVAILABLE"},
        {"Komponen": "Wi-Fi", "Status": "CONNECTED" if system.get("wifi") else "DISCONNECTED"},
        {"Komponen": "MQTT pada device", "Status": "CONNECTED" if system.get("mqtt") else "DISCONNECTED"},
    ]
    st.dataframe(pd.DataFrame(sensor_rows), hide_index=True, width="stretch")
    st.caption(f"Sequence: {telemetry.get('sequence', '-')}")
    st.caption(f"Device event status: {status_data.get('status', 'unknown').upper()}")

st.subheader("Event History")
events = store.events(50)
if events:
    st.dataframe(pd.DataFrame(events), hide_index=True, width="stretch")
else:
    st.info("Belum ada event perangkat tersimpan.")

st.subheader("Telemetry History")
history = store.latest(100)
history_rows = []
for item in history:
    payload = item["telemetry"]
    history_rows.append({
        "device_id": payload["device_id"],
        "sequence": payload["sequence"],
        "object": payload["detection"]["label"] if payload["detection"]["valid"] else "NO OBJECT",
        "confidence": payload["detection"]["confidence"],
        "distance_cm": payload["distance"]["value_cm"] if payload["distance"]["valid"] else None,
        "status": payload["obstacle"]["status"],
        "received_at": item["received_at"],
    })
if history_rows:
    st.dataframe(pd.DataFrame(history_rows), hide_index=True, width="stretch")
else:
    st.info("Menunggu telemetry pertama dari ESP32.")