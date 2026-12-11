import streamlit as st


def render_detection(state: dict) -> None:
    st.subheader("Latest object detection")
    detection = state.get("detection")
    if not detection:
        st.info("Belum ada hasil deteksi.")
        return
    st.caption(f"Sequence: {detection.get('sequence')} · Timestamp: {detection.get('timestamp', '-')}")
    st.metric("Inference latency", f"{detection.get('inference_latency_ms', 0):.2f} ms")
    items = detection.get("detections", [])
    if not items:
        st.info("Tidak ada objek yang melewati confidence threshold 0.5.")
        return
    st.dataframe([
        {"Label": item.get("label"), "Confidence": f"{item.get('confidence', 0):.3f}",
         "Bounding box": item.get("bbox"), "Deskripsi": item.get("description")}
        for item in items
    ], use_container_width=True, hide_index=True)
