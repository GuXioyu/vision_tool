import base64
import json
import sys

import cv2
import numpy as np


def to_grayscale(image):
    if image is None:
        raise ValueError("input is not a decodable image")

    if image.ndim == 2:
        gray = image
    elif image.ndim == 3 and image.shape[2] == 3:
        gray = cv2.cvtColor(image, cv2.COLOR_BGR2GRAY)
    elif image.ndim == 3 and image.shape[2] == 4:
        gray = cv2.cvtColor(image, cv2.COLOR_BGRA2GRAY)
    else:
        raise ValueError("input must have one, three, or four channels")
    return gray


def process_image(image, mode="grayscale", threshold=127):
    gray = to_grayscale(image)
    if mode == "grayscale":
        return gray
    if mode == "binary":
        max_value = int(np.iinfo(gray.dtype).max)
        _, binary = cv2.threshold(gray, threshold, max_value, cv2.THRESH_BINARY)
        return binary
    raise ValueError("mode must be 'grayscale' or 'binary'")


def main():
    request = json.load(sys.stdin)
    encoded = request["image"]
    image_bytes = base64.b64decode(encoded)
    image = cv2.imdecode(np.frombuffer(image_bytes, dtype=np.uint8), cv2.IMREAD_UNCHANGED)
    result = process_image(
        image,
        request.get("mode", "grayscale"),
        int(request.get("threshold", 127)),
    )

    encoded_result, image_result = cv2.imencode(".png", result)
    if not encoded_result:
        raise ValueError("could not encode image output")

    json.dump(
        {
            "image": base64.b64encode(image_result).decode("ascii"),
            "shape": list(result.shape),
            "dtype": str(result.dtype),
            "channels": 1,
            "color_space": "BINARY" if request.get("mode") == "binary" else "GRAY",
            "channel_order": "GRAY",
        },
        sys.stdout,
    )


if __name__ == "__main__":
    try:
        main()
    except Exception as error:
        print(str(error), file=sys.stderr)
        sys.exit(1)
