import base64
import json
import sys

import cv2
import numpy as np


def equalize_hist(src, dst=None):
    return cv2.equalizeHist(src, dst=dst)


def decode_image(encoded_image):
    image_bytes = base64.b64decode(encoded_image)
    return cv2.imdecode(np.frombuffer(image_bytes, dtype=np.uint8), cv2.IMREAD_UNCHANGED)


def main():
    request = json.load(sys.stdin)
    src = decode_image(request["src"])
    destination = decode_image(request["destination_image"]) if request.get("destination_image") else None
    if src is not None and src.ndim == 3 and destination is None:
        if src.shape[2] == 3:
            src = cv2.cvtColor(src, cv2.COLOR_BGR2GRAY)
        elif src.shape[2] == 4:
            src = cv2.cvtColor(src, cv2.COLOR_BGRA2GRAY)
        if src.dtype != np.uint8:
            src = cv2.normalize(src, None, 0, 255, cv2.NORM_MINMAX).astype(np.uint8)
    result = equalize_hist(src, dst=destination)
    encoded, encoded_image = cv2.imencode(".png", result)
    if not encoded:
        raise ValueError("could not encode equalized image")

    json.dump(
        {
            "image": base64.b64encode(encoded_image).decode("ascii"),
            "shape": list(result.shape),
            "dtype": str(result.dtype),
            "channels": 1,
        },
        sys.stdout,
    )


if __name__ == "__main__":
    try:
        main()
    except Exception as error:
        print(str(error), file=sys.stderr)
        sys.exit(1)
