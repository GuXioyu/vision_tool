import base64
import json
from pathlib import Path
import sys

import cv2
import numpy as np


def infer(image, request):
    mean = tuple(float(value) for value in request["mean"].split())
    if len(mean) != 3 or not np.isfinite(mean).all():
        raise ValueError("mean must contain three finite channel values")
    blob = cv2.dnn.blobFromImage(
        image,
        scalefactor=request["scale"],
        size=(request["width"], request["height"]),
        mean=mean,
        swapRB=request["swap_rb"],
    )
    # Loading bytes also works when the Windows model path contains non-ASCII characters.
    net = cv2.dnn.readNetFromONNX(np.frombuffer(Path(request["model"]).read_bytes(), np.uint8))
    net.setInput(blob)
    output = request.get("output_name")
    tensor = net.forward(output) if output else net.forward()
    tensor = tensor.astype("<f4", copy=False)
    if not np.isfinite(tensor).all():
        raise ValueError("inference output contains non-finite values")
    return {
        "__vision_float32_le__": base64.b64encode(tensor.tobytes()).decode("ascii"),
        "shape": tensor.shape,
    }


def suppress(rows, score_threshold, iou_threshold):
    if not rows:
        return []
    values = np.asarray(rows, dtype=np.float64)
    if values.ndim != 2 or values.shape[1] != 5 or not np.isfinite(values).all():
        raise ValueError("boxes must be rows of x, y, width, height, score")
    if np.any(values[:, 2:4] <= 0):
        raise ValueError("box width and height must be positive")
    indices = cv2.dnn.NMSBoxes(
        values[:, :4].tolist(), values[:, 4].tolist(), score_threshold, iou_threshold
    )
    return np.asarray(indices, dtype=np.int32).reshape(-1).tolist()


def main():
    request = json.load(sys.stdin)
    if request["operation"] == "nms":
        result = {"indices": suppress(request["boxes"], request["score"], request["iou"])}
    elif request["operation"] == "infer":
        png = np.frombuffer(base64.b64decode(request["image"]), np.uint8)
        image = cv2.imdecode(png, cv2.IMREAD_COLOR)
        if image is None:
            raise ValueError("could not decode input image")
        result = {"tensor": infer(image, request)}
    else:
        raise ValueError("unsupported DNN operation")
    json.dump(result, sys.stdout, allow_nan=False)


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, cv2.error) as error:
        print(error, file=sys.stderr)
        sys.exit(1)
