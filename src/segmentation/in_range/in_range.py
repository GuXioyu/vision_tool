import base64
import json
import sys

import cv2
import numpy as np


def in_range(src, lowerb, upperb, dst=None):
    if src is None:
        raise ValueError("src must be a decodable image")

    return cv2.inRange(
        src,
        np.asarray(lowerb),
        np.asarray(upperb),
        dst=dst,
    )


def decode_image(encoded_image):
    image_bytes = base64.b64decode(encoded_image)
    return cv2.imdecode(np.frombuffer(image_bytes, dtype=np.uint8), cv2.IMREAD_UNCHANGED)


def main():
    request = json.load(sys.stdin)
    src = decode_image(request["src"])
    destination = decode_image(request["destination_image"]) if request.get("destination_image") else None
    result = in_range(src, request["lowerb"], request["upperb"], dst=destination)
    encoded, encoded_image = cv2.imencode(".png", result)
    if not encoded:
        raise ValueError("could not encode inRange output")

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
