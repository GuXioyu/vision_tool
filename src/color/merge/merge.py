import base64
import json
import sys

import cv2
import numpy as np


def merge_channels(channels, dst=None):
    return cv2.merge(channels, dst=dst)


def decode_image(encoded_image):
    image_bytes = base64.b64decode(encoded_image)
    return cv2.imdecode(np.frombuffer(image_bytes, dtype=np.uint8), cv2.IMREAD_UNCHANGED)


def main():
    request = json.load(sys.stdin)
    channels = [
        decode_image(request["src1"]),
        decode_image(request["src2"]),
        decode_image(request["src3"]),
    ]
    destination = decode_image(request["destination_image"]) if request.get("destination_image") else None
    result = merge_channels(channels, dst=destination)
    encoded, encoded_image = cv2.imencode(".png", result)
    if not encoded:
        raise ValueError("could not encode merged image")

    json.dump(
        {
            "image": base64.b64encode(encoded_image).decode("ascii"),
            "shape": list(result.shape),
            "dtype": str(result.dtype),
            "channels": result.shape[2] if result.ndim == 3 else 1,
        },
        sys.stdout,
    )


if __name__ == "__main__":
    try:
        main()
    except Exception as error:
        print(str(error), file=sys.stderr)
        sys.exit(1)
