import base64
import json
import sys

import cv2
import numpy as np


def draw_contours(img, contours, color, thickness=1):
    contour_arrays = [
        np.asarray(contour, dtype=np.int32).reshape(-1, 1, 2)
        for contour in contours
    ]
    if img.ndim == 2 and isinstance(color, (list, tuple)):
        color = int(
            cv2.cvtColor(
                np.asarray(color, dtype=np.uint8).reshape(1, 1, 3),
                cv2.COLOR_BGR2GRAY,
            )[0, 0]
        )
    elif isinstance(color, (list, tuple)):
        color = tuple(color)
        if img.shape[2] == 4 and len(color) == 3:
            alpha = np.iinfo(img.dtype).max if np.issubdtype(img.dtype, np.integer) else 1.0
            color = (*color, alpha)
    return cv2.drawContours(img, contour_arrays, -1, color, thickness=thickness)


def decode_image(encoded_image):
    image_bytes = base64.b64decode(encoded_image)
    return cv2.imdecode(np.frombuffer(image_bytes, dtype=np.uint8), cv2.IMREAD_UNCHANGED)


def main():
    request = json.load(sys.stdin)
    image = decode_image(request["image"])
    result = draw_contours(
        image,
        request["contours"],
        request["color"],
        thickness=request["thickness"],
    )
    encoded, encoded_image = cv2.imencode(".png", result)
    if not encoded:
        raise ValueError("could not encode contour image")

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
