import base64
import json
import sys

import cv2
import numpy as np


def draw_polylines(image, points, is_closed=False, color=(0, 255, 0), thickness=1):
    paths = []
    for path in points:
        vertices = np.asarray(path, dtype=np.int32).reshape(-1, 1, 2)
        paths.append(vertices)

    if isinstance(color, (list, tuple)):
        color = tuple(color)
        if image.ndim == 2:
            pixel = np.array([[color]], dtype=np.uint8)
            color = int(cv2.cvtColor(pixel, cv2.COLOR_BGR2GRAY)[0, 0])
        elif image.shape[2] == 4 and len(color) == 3:
            alpha = np.iinfo(image.dtype).max if np.issubdtype(image.dtype, np.integer) else 1.0
            color = (*color, alpha)

    return cv2.polylines(image.copy(), paths, is_closed, color, thickness)


def main():
    request = json.load(sys.stdin)
    image_bytes = base64.b64decode(request["image"])
    image = cv2.imdecode(np.frombuffer(image_bytes, dtype=np.uint8), cv2.IMREAD_UNCHANGED)
    if image is None:
        raise ValueError("could not decode polylines input")

    result = draw_polylines(
        image, request["contours"], request["isClosed"], request["color"], request["thickness"],
    )
    encoded, buffer = cv2.imencode(".png", result)
    if not encoded:
        raise ValueError("could not encode polylines output")

    json.dump({"image": base64.b64encode(buffer).decode("ascii")}, sys.stdout)


if __name__ == "__main__":
    try:
        main()
    except (ValueError, cv2.error) as error:
        print(str(error), file=sys.stderr)
        sys.exit(1)
