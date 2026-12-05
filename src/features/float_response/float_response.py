import base64
import json
import sys

import cv2
import numpy as np


def response(image, request):
    mode = request["mode"]
    if mode == "filter":
        rows = [row.replace(",", " ").split() for row in request["kernel"].split(";")]
        if not rows[0] or any(len(row) != len(rows[0]) for row in rows):
            raise ValueError("kernel rows must be nonempty and equally wide")
        kernel = np.asarray(rows, dtype=np.float32)
        if not np.isfinite(kernel).all():
            raise ValueError("kernel coefficients must be finite")
        # CV_32F source also supports PNG images with sixteen bit samples.
        return cv2.filter2D(image.astype(np.float32), cv2.CV_32F, kernel)
    if image.ndim != 2 or image.dtype != np.uint8:
        raise ValueError("this operation requires a single-channel uint8 image")
    if mode == "sobel":
        dx, dy = (1, 0) if request["axis"] == "x" else (0, 1)
        return cv2.Sobel(image, cv2.CV_32F, dx, dy, ksize=3)
    if mode == "harris":
        return cv2.cornerHarris(image, request["block_size"], 3, request["k"])
    if mode == "distance":
        return cv2.distanceTransform(image, cv2.DIST_L2, cv2.DIST_MASK_PRECISE)
    raise ValueError("unsupported response mode")


def main():
    request = json.load(sys.stdin)
    png = np.frombuffer(base64.b64decode(request["image"]), dtype=np.uint8)
    image = cv2.imdecode(png, cv2.IMREAD_UNCHANGED)
    if image is None:
        raise ValueError("could not decode source image")
    if request.get("mode") != "filter" and image.ndim == 3:
        image = cv2.cvtColor(image, cv2.COLOR_BGRA2GRAY if image.shape[2] == 4 else cv2.COLOR_BGR2GRAY)
        if image.dtype != np.uint8:
            image = cv2.normalize(image, None, 0, 255, cv2.NORM_MINMAX).astype(np.uint8)
    result = response(image, request)
    if not np.isfinite(result).all():
        raise ValueError("response contains non-finite values")
    preview = cv2.normalize(result, None, 0, 255, cv2.NORM_MINMAX, dtype=cv2.CV_8U)
    encoded, png = cv2.imencode(".png", preview)
    if not encoded:
        raise ValueError("could not encode the response preview")
    json.dump(
        {
            "preview": base64.b64encode(png).decode("ascii"),
            "response": {
                "__vision_float32_le__": base64.b64encode(result.astype("<f4").tobytes()).decode("ascii"),
                "shape": result.shape,
            },
        },
        sys.stdout,
    )


if __name__ == "__main__":
    try:
        main()
    except (ValueError, cv2.error) as error:
        print(error, file=sys.stderr)
        sys.exit(1)
