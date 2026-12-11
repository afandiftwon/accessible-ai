import streamlit as st


def render_telemetry(state: dict) -> None:
    st.subheader("Device telemetry")
    telemetry = state.get("telemetry")
    if not telemetry:
        st.info("Belum ada telemetry dari ESP32 DevKit.")
        return
    distance = telemetry.get("distance", {})
    buzzer = telemetry.get("buzzer", {})
    cols = st.columns(3)
    value = distance.get("value_cm") if distance.get("valid") else None
    cols[0].metric("HC-SR04 distance", f"{value:.1f} cm" if value is not None else "Invalid")
    cols[1].metric("Buzzer", buzzer.get("state", "unknown"))
    cols[2].metric("Buzzer pattern", buzzer.get("pattern", "-"))
    st.caption(f"Telemetry timestamp: {telemetry.get('timestamp') or 'not provided'} · Uptime: {telemetry.get('uptime_ms', 0)} ms")
    st.json(telemetry.get("system", {}))
