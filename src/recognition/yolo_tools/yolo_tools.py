import base64
import json
import sys
from contextlib import redirect_stdout
from functools import lru_cache
from pathlib import Path


@lru_cache(maxsize=1)
def load_model(path, _modified_ns):
    from ultralytics import YOLO

    model = YOLO(str(path))
    if model.task not in ("detect", "segment"):
        raise ValueError(f"Unsupported YOLO task: {model.task}; expected detect or segment")
    return model


def predict(request):
    import cv2
    import numpy as np

    path = Path(request["model"]).resolve()
    if path.suffix.lower() != ".pt" or not path.is_file():
        raise ValueError("Select an existing local .pt model")

    encoded = np.frombuffer(base64.b64decode(request["image"]), dtype=np.uint8)
    image = cv2.imdecode(encoded, cv2.IMREAD_COLOR)
    if image is None:
        raise ValueError("Cannot decode input image")

    result = load_model(path, path.stat().st_mtime_ns).predict(
        source=image, conf=request["conf"], imgsz=request["imgsz"], verbose=False, save=False
    )[0]
    detections = []
    for box in result.boxes.cpu():
        class_id = int(box.cls.item())
        detections.append({
            "xyxy": box.xyxy[0].tolist(),
            "confidence": box.conf.item(),
            "class_id": class_id,
            "class_name": result.names[class_id],
        })

    polygons = [] if result.masks is None else [polygon.tolist() for polygon in result.masks.xy]
    ok, preview = cv2.imencode(".png", result.plot())
    if not ok:
        raise ValueError("Cannot encode YOLO preview")
    return {
        "image": base64.b64encode(preview).decode("ascii"),
        "detections": detections,
        "polygons": polygons,
    }


if __name__ == "__main__":
    for line in sys.stdin:
        try:
            with redirect_stdout(sys.stderr):
                response = predict(json.loads(line))
        except Exception as error:
            response = {"error": str(error)}
        print(json.dumps(response), flush=True)
