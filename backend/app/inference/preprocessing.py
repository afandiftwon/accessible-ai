from io import BytesIO
from PIL import Image, UnidentifiedImageError

MODEL_WIDTH = 320
MODEL_HEIGHT = 320


class ImagePreprocessingError(ValueError):
    pass


def preprocess_jpeg(jpeg_bytes: bytes) -> Image.Image:
    """Decode JPEG and stretch to 320x320 RGB, intentionally distorting 4:3 to 1:1."""
    try:
        with Image.open(BytesIO(jpeg_bytes)) as source:
            source.load()
            if source.format != "JPEG":
                raise ImagePreprocessingError("Payload is not a JPEG image")
            rgb = source.convert("RGB")
            return rgb.resize((MODEL_WIDTH, MODEL_HEIGHT), Image.Resampling.LANCZOS)
    except (UnidentifiedImageError, OSError) as exc:
        raise ImagePreprocessingError("JPEG cannot be decoded") from exc
