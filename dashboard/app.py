import os
import requests
import streamlit as st
from components.device_status import render_status
from components.detection_view import render_detection
from components.telemetry_view import render_telemetry

st.set_page_config(page_title="AccessAble AI", page_icon="♿", layout="wide")
API_URL = os.getenv("DASHBOARD_API_URL", "http://127.0.0.1:8000").rstrip("/")
API_TOKEN = os.getenv("DASHBOARD_API_TOKEN", os.getenv("API_TOKEN", ""))
REFRESH = max(1, int(os.getenv("DASHBOARD_REFRESH_SECONDS", "2")))

st.title("AccessAble AI")
st.caption("Real-time monitoring · Backend state cache · MVP")


@st.fragment(run_every=REFRESH)
def live_dashboard() -> None:
    if not API_TOKEN:
        st.error("DASHBOARD_API_TOKEN atau API_TOKEN belum dikonfigurasi.")
        return
    headers = {"Authorization": f"Bearer {API_TOKEN}"}
    try:
        response = requests.get(f"{API_URL}/api/v1/state", headers=headers, timeout=3)
        response.raise_for_status()
        state = response.json()
    except requests.RequestException as exc:
        st.error(f"Backend tidak dapat diakses: {exc}")
        return

    render_status(state)
    left, right = st.columns([1.2, 1])
    with left:
        render_detection(state)
        st.subheader("Latest captured frame")
        try:
            frame = requests.get(f"{API_URL}/api/v1/frame/latest", headers=headers, timeout=3)
            if frame.status_code == 200:
                st.image(frame.content, caption="Latest JPEG from ESP32-CAM", use_container_width=True)
            elif frame.status_code == 404:
                st.info("Belum ada frame.")
            else:
                st.warning(f"Frame endpoint returned HTTP {frame.status_code}.")
        except requests.RequestException as exc:
            st.warning(f"Frame tidak dapat dimuat: {exc}")
    with right:
        render_telemetry(state)
        st.subheader("Latest error")
        error = state.get("latest_error")
        if error:
            st.error(f"{error.get('source')}: {error.get('message')} · {error.get('timestamp')}")
        else:
            st.success("Tidak ada error tercatat.")
        st.caption(f"State updated: {state.get('updated_at', '-')}")


live_dashboard()
