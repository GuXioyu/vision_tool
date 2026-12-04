import base64
import json
import sys

import cv2
import numpy as np


def normalize_image(src, alpha=0, beta=255):
    return cv2.normalize(src, None, alpha, beta, cv2.NORM_MINMAX)


def main():
    request = json.load(sys.stdin)
    image_bytes = base64.b64decode(request["image"])
    src = cv2.imdecode(np.frombuffer(image_bytes, dtype=np.uint8), cv2.IMREAD_UNCHANGED)
    result = normalize_image(src, request["alpha"], request["beta"])
    encoded, encoded_image = cv2.imencode(".png", result)
    if not encoded:
        raise ValueError("could not encode normalized image")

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
