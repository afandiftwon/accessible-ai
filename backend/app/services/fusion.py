def classify_distance(distance_cm: float | None, valid: bool) -> str:
    if not valid or distance_cm is None:
        return "UNKNOWN"
    if distance_cm < 50:
        return "BAHAYA"
    if distance_cm <= 100:
        return "WASPADA"
    return "AMAN"


def latest_detection_status(detections: list[dict], age_ms: int | None) -> str:
    if age_ms is None or age_ms > 1500:
        return "STALE"
    current = [item for item in detections if item.get("valid") and item.get("label")]
    if not current:
        return "NO OBJECT DETECTED"
    return max(current, key=lambda item: item.get("confidence", 0.0)).get("label", "UNKNOWN OBJECT").upper()
