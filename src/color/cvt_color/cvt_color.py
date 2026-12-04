import base64
import json
import sys

import cv2
import numpy as np


COLOR_CONVERSIONS = {
    "bgr_to_rgb": cv2.COLOR_BGR2RGB,
    "bgr_to_gray": cv2.COLOR_BGR2GRAY,
    "bgr_to_hsv": cv2.COLOR_BGR2HSV,
    "hsv_to_bgr": cv2.COLOR_HSV2BGR,
    "bgr_to_hls": cv2.COLOR_BGR2HLS,
    "bgr_to_ycrcb": cv2.COLOR_BGR2YCrCb,
    "bgr_to_lab": cv2.COLOR_BGR2Lab,
}


def convert_color(image, mode):
    if image is None:
        raise ValueError("input image must be decodable")
    if mode not in COLOR_CONVERSIONS:
        raise ValueError("unsupported color conversion")

    return cv2.cvtColor(image, COLOR_CONVERSIONS[mode])


def main():
    request = json.load(sys.stdin)
    image_bytes = base64.b64decode(request["image"])
    image = cv2.imdecode(np.frombuffer(image_bytes, dtype=np.uint8), cv2.IMREAD_UNCHANGED)
    result = convert_color(image, request["mode"])
    encoded, encoded_image = cv2.imencode(".png", result)
    if not encoded:
        raise ValueError("could not encode color conversion output")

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
