import base64
import json
import sys

import cv2
import numpy as np


def find_contours(image, mode, method, threshold=127):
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

    if gray.dtype != np.uint8:
        gray = cv2.normalize(gray, None, 0, 255, cv2.NORM_MINMAX).astype(np.uint8)

    _, binary = cv2.threshold(gray, threshold, 255, cv2.THRESH_BINARY)
    contours, hierarchy = cv2.findContours(binary, mode, method)
    return contours, hierarchy


def approximate_contours(contours, epsilon, closed):
    polygons = []
    for contour in contours:
        polygon = cv2.approxPolyDP(contour, epsilon, closed)
        polygons.append(polygon)
    return polygons


def draw_contours(image, contours):
    if image is None:
        raise ValueError("input is not a decodable image")

    overlay = image.copy()
    if overlay.ndim == 2:
        overlay = cv2.cvtColor(overlay, cv2.COLOR_GRAY2BGR)

    color = (0, 255, 0, 255) if overlay.ndim == 3 and overlay.shape[2] == 4 else (0, 255, 0)
    cv2.drawContours(overlay, contours, -1, color, 2)
    return overlay


def contours_to_json(contours):
    return [contour.reshape(-1, 2).tolist() for contour in contours]


def main():
    request = json.load(sys.stdin)
    operation = request["operation"]

    if operation == "find_contours":
        image_bytes = base64.b64decode(request["image"])
        image = cv2.imdecode(
            np.frombuffer(image_bytes, dtype=np.uint8),
            cv2.IMREAD_UNCHANGED,
        )
        contours, hierarchy = find_contours(
            image,
            int(request["mode"]),
            int(request["method"]),
            int(request.get("threshold", 127)),
        )
        overlay = draw_contours(image, contours)
        encoded, overlay_bytes = cv2.imencode(".png", overlay)
        if not encoded:
            raise ValueError("could not encode contour overlay")
        json.dump(
            {
                "contours": contours_to_json(contours),
                "hierarchy": [] if hierarchy is None else hierarchy[0].tolist(),
                "overlay": base64.b64encode(overlay_bytes).decode("ascii"),
            },
            sys.stdout,
        )
    elif operation == "approx_poly_dp":
        contours = [
            np.asarray(contour, dtype=np.int32).reshape(-1, 1, 2)
            for contour in request["contours"]
        ]
        polygons = approximate_contours(
            contours,
            float(request["epsilon"]),
            bool(request["closed"]),
        )
        json.dump({"polygons": contours_to_json(polygons)}, sys.stdout)
    else:
        raise ValueError(f"unsupported operation: {operation}")


if __name__ == "__main__":
    try:
        main()
    except Exception as error:
        print(str(error), file=sys.stderr)
        sys.exit(1)
