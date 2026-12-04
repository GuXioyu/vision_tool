import base64
import json
import sys

import cv2
import numpy as np


def draw_rectangle(img, pt1, pt2, color, thickness=1):
    if isinstance(color, (list, tuple)):
        color = tuple(color)
        if img.ndim == 2 and len(color) == 3:
            pixel = np.array([[color]], dtype=np.uint8)
            color = int(cv2.cvtColor(pixel, cv2.COLOR_BGR2GRAY)[0, 0])
        elif img.ndim == 3 and img.shape[2] == 4 and len(color) == 3:
            alpha = np.iinfo(img.dtype).max if np.issubdtype(img.dtype, np.integer) else 1.0
            color = (*color, alpha)
    return cv2.rectangle(img, tuple(pt1), tuple(pt2), color, thickness)


def decode_image(encoded_image):
    image_bytes = base64.b64decode(encoded_image)
    return cv2.imdecode(np.frombuffer(image_bytes, dtype=np.uint8), cv2.IMREAD_UNCHANGED)


def main():
    request = json.load(sys.stdin)
    image = decode_image(request["image"])
    result = draw_rectangle(
        image,
        request["pt1"],
        request["pt2"],
        request["color"],
        request["thickness"],
    )
    encoded, encoded_image = cv2.imencode(".png", result)
    if not encoded:
        raise ValueError("could not encode rectangle output")

    json.dump(
        {
            "image": base64.b64encode(encoded_image).decode("ascii"),
            "shape": list(result.shape),
            "dtype": str(result.dtype),
            "channels": 1 if result.ndim == 2 else result.shape[2],
        },
        sys.stdout,
    )


if __name__ == "__main__":
    try:
        main()
    except Exception as error:
        print(str(error), file=sys.stderr)
        sys.exit(1)
