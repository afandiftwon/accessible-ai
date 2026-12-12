from datetime import datetime, timedelta, timezone


def test_health(client):
    response = client.get("/health")
    assert response.status_code == 200
    assert response.json()["status"] == "ok"


def test_authentication(client, jpeg_bytes):
    response = client.post("/api/v1/frame", content=jpeg_bytes, headers={"Content-Type": "image/jpeg"})
    assert response.status_code == 401


def test_invalid_device_id(client, jpeg_bytes):
    headers = {"Authorization": "Bearer test-secret", "X-Device-Id": "wrong", "X-Sequence-Id": "1", "Content-Type": "image/jpeg"}
    assert client.post("/api/v1/frame", content=jpeg_bytes, headers=headers).status_code == 403


def test_invalid_content_type(client, auth_headers, jpeg_bytes):
    auth_headers["Content-Type"] = "application/octet-stream"
    assert client.post("/api/v1/frame", content=jpeg_bytes, headers=auth_headers).status_code == 415


def test_invalid_jpeg(client, auth_headers):
    assert client.post("/api/v1/frame", content=b"not a jpeg", headers=auth_headers).status_code == 400


def test_payload_too_large(client, auth_headers, settings):
    settings.frame_max_size = 10
    assert client.post("/api/v1/frame", content=b"x" * 11, headers=auth_headers).status_code == 413


def test_frame_success_and_duplicate_sequence(client, auth_headers, jpeg_bytes):
    first = client.post("/api/v1/frame", content=jpeg_bytes, headers=auth_headers)
    assert first.status_code == 200
    assert first.json()["status"] == "success"
    duplicate = client.post("/api/v1/frame", content=jpeg_bytes, headers=auth_headers)
    assert duplicate.status_code == 409


def test_state_requires_auth(client):
    assert client.get("/api/v1/state").status_code == 401
    assert client.get("/api/v1/state", headers={"Authorization": "Bearer test-secret"}).status_code == 200


def test_camera_status_uses_recent_frame_as_heartbeat(client, auth_headers, jpeg_bytes, settings):
    settings.camera_status_timeout_seconds = 5
    upload = client.post("/api/v1/frame", content=jpeg_bytes, headers=auth_headers)
    assert upload.status_code == 200

    headers = {"Authorization": "Bearer test-secret"}
    state = client.get("/api/v1/state", headers=headers).json()
    assert state["camera_status"]["status"] == "online"

    stale_timestamp = (datetime.now(timezone.utc) - timedelta(seconds=10)).isoformat()
    client.app.state.cache.set("latest_frame_updated_at", stale_timestamp)
    stale_state = client.get("/api/v1/state", headers=headers).json()
    assert stale_state["camera_status"]["status"] == "offline"


def test_rate_limit(client, auth_headers, jpeg_bytes, settings):
    settings.frame_min_interval_ms = 60_000
    # The first request may be throttled only if the process monotonic clock is near zero;
    # with a fresh FrameService it is accepted, the immediate second request is rejected.
    first = client.post("/api/v1/frame", content=jpeg_bytes, headers=auth_headers)
    assert first.status_code == 200
    second_headers = dict(auth_headers)
    second_headers["X-Sequence-Id"] = "2"
    second = client.post("/api/v1/frame", content=jpeg_bytes, headers=second_headers)
    assert second.status_code == 429


def test_jpeg_signature_but_corrupt_data(client, auth_headers):
    response = client.post("/api/v1/frame", content=b"\xff\xd8corrupt\xff\xd9", headers=auth_headers)
    assert response.status_code == 400
