import hmac
from datetime import datetime, timezone
from fastapi import APIRouter, Header, HTTPException, Request, Response
from fastapi.concurrency import run_in_threadpool
from app.services.frame_service import FrameRejected

router = APIRouter()


@router.get("/health")
async def health(request: Request) -> dict:
    return {"status": "ok", "service": "accessable-ai-backend", "mqtt": request.app.state.cache.get("mqtt_status")}


@router.get("/api/v1/state")
async def state(request: Request, authorization: str | None = Header(default=None)) -> dict:
    token = request.app.state.settings.api_token
    if not token or not authorization or not authorization.startswith("Bearer ") or not hmac.compare_digest(authorization[7:], token):
        raise HTTPException(status_code=401, detail="Unauthorized")
    snapshot = request.app.state.cache.snapshot()
    latest_frame = request.app.state.cache.get("latest_frame_jpeg")
    snapshot["latest_frame_available"] = latest_frame is not None
    frame_timestamp = snapshot.get("latest_frame_updated_at")
    if frame_timestamp:
        last_seen = datetime.fromisoformat(frame_timestamp.replace("Z", "+00:00"))
        age_seconds = (datetime.now(timezone.utc) - last_seen).total_seconds()
        snapshot["camera_status"] = {
            "device": "esp32-cam",
            "device_id": request.app.state.settings.device_id,
            "status": (
                "online"
                if 0 <= age_seconds <= request.app.state.settings.camera_status_timeout_seconds
                else "offline"
            ),
            "last_seen": frame_timestamp,
        }
    return snapshot


@router.get("/api/v1/frame/latest")
async def latest_frame(request: Request, authorization: str | None = Header(default=None)) -> Response:
    token = request.app.state.settings.api_token
    if not token or not authorization or not authorization.startswith("Bearer ") or not hmac.compare_digest(authorization[7:], token):
        raise HTTPException(status_code=401, detail="Unauthorized")
    frame = request.app.state.cache.get("latest_frame_jpeg")
    if frame is None:
        raise HTTPException(status_code=404, detail="No frame available")
    return Response(content=frame, media_type="image/jpeg", headers={"Cache-Control": "no-store"})


@router.post("/api/v1/frame")
async def upload_frame(
    request: Request,
    authorization: str | None = Header(default=None),
    x_device_id: str | None = Header(default=None),
    x_sequence_id: int | None = Header(default=None),
    content_type: str | None = Header(default=None),
) -> dict:
    settings = request.app.state.settings
    if not settings.api_token:
        raise HTTPException(status_code=503, detail="API_TOKEN is not configured")
    if not authorization or not authorization.startswith("Bearer ") or not hmac.compare_digest(authorization[7:], settings.api_token):
        raise HTTPException(status_code=401, detail="Invalid bearer token")
    if content_type is None or content_type.split(";")[0].strip().lower() != "image/jpeg":
        raise HTTPException(status_code=415, detail="Content-Type must be image/jpeg")
    if x_device_id != settings.device_id:
        raise HTTPException(status_code=403, detail="Invalid device ID")
    if x_sequence_id is None or x_sequence_id < 0:
        raise HTTPException(status_code=400, detail="Valid X-Sequence-Id header is required")
    chunks: list[bytes] = []
    total = 0
    async for chunk in request.stream():
        total += len(chunk)
        if total > settings.frame_max_size:
            raise HTTPException(status_code=413, detail="Frame payload too large")
        chunks.append(chunk)
    body = b"".join(chunks)
    if not body.startswith(b"\xff\xd8") or not body.endswith(b"\xff\xd9"):
        raise HTTPException(status_code=400, detail="Invalid JPEG payload")
    try:
        return await run_in_threadpool(request.app.state.frame_service.process, body, x_device_id, x_sequence_id)
    except FrameRejected as exc:
        status = 409 if "sequence" in str(exc).lower() else 429 if "rate" in str(exc).lower() else 400
        raise HTTPException(status_code=status, detail=str(exc)) from exc
    except Exception as exc:
        request.app.state.cache.record_error("api", str(exc))
        raise HTTPException(status_code=500, detail="Frame processing failed") from exc
