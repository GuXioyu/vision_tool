import base64
import json
import sys

import cv2
import numpy as np


def decode_qr(image):
    return cv2.QRCodeDetector().detectAndDecode(image)


def encode_code(code):
    if code is None or code.size == 0:
        return ""
    encoded, buffer = cv2.imencode(".png", code)
    if not encoded:
        raise ValueError("could not encode straight QR image")
    return base64.b64encode(buffer).decode("ascii")


def decode_multiple(image):
    detector = cv2.QRCodeDetector()
    _, texts, points, straight_codes = detector.detectAndDecodeMulti(image)
    if points is not None and len(straight_codes) != len(points):
        # OpenCV can omit failed codes from the image list but retain their corners.
        straight_codes = [detector.decode(image, box.reshape(1, 4, 2))[1] for box in points]
    return {
        "texts": texts,
        "boxes": [] if points is None else points.tolist(),
        "straights": [encode_code(code) for code in straight_codes],
    }


def main():
    request = json.load(sys.stdin)
    png = base64.b64decode(request["image"])
    image = cv2.imdecode(np.frombuffer(png, dtype=np.uint8), cv2.IMREAD_UNCHANGED)
    if image is None:
        raise ValueError("could not decode QR input image")

    if request.get("multi", False):
        result = decode_multiple(image)
    else:
        text, points, straight_code = decode_qr(image)
        result = {
            "text": text,
            "corners": [] if points is None else points.reshape(-1, 2).tolist(),
            "straight": encode_code(straight_code),
        }
    json.dump(result, sys.stdout)


if __name__ == "__main__":
    try:
        main()
    except (ValueError, cv2.error) as error:
        print(str(error), file=sys.stderr)
        sys.exit(1)
