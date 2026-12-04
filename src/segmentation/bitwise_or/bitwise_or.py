import base64
import json
import sys

import cv2
import numpy as np


def bitwise_or(src1, src2, dst=None, mask=None):
    if src1 is None or src2 is None:
        raise ValueError("src1 and src2 must be decodable images")

    return cv2.bitwise_or(src1, src2, dst=dst, mask=mask)


def decode_image(encoded_image):
    image_bytes = base64.b64decode(encoded_image)
    return cv2.imdecode(np.frombuffer(image_bytes, dtype=np.uint8), cv2.IMREAD_UNCHANGED)


def main():
    request = json.load(sys.stdin)
    src1 = decode_image(request["src1"])
    src2 = decode_image(request["src2"])
    destination = (
        decode_image(request["destination_image"])
        if request.get("destination_image")
        else None
    )
    mask = decode_image(request["mask_image"]) if request.get("mask_image") else None
    result = bitwise_or(src1, src2, dst=destination, mask=mask)
    encoded, encoded_image = cv2.imencode(".png", result)
    if not encoded:
        raise ValueError("could not encode image operation output")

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
