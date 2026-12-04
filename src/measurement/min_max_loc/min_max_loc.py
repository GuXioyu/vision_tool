import base64
import json
import sys

import cv2
import numpy as np


def min_max_loc(src, mask=None):
    return cv2.minMaxLoc(src, mask=mask)


def decode_image(encoded_image):
    image_bytes = base64.b64decode(encoded_image)
    return cv2.imdecode(np.frombuffer(image_bytes, dtype=np.uint8), cv2.IMREAD_UNCHANGED)


def main():
    request = json.load(sys.stdin)
    src = decode_image(request["src"])
    mask = decode_image(request["mask"]) if request.get("mask") else None
    min_value, max_value, min_location, max_location = min_max_loc(src, mask)
    json.dump(
        {
            "min_value": min_value,
            "max_value": max_value,
            "min_location": min_location,
            "max_location": max_location,
        },
        sys.stdout,
    )


if __name__ == "__main__":
    try:
        main()
    except Exception as error:
        print(str(error), file=sys.stderr)
        sys.exit(1)
