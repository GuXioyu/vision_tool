import base64
import json
import sys

import cv2
import numpy as np


def plane_and_range(image, channel):
    if channel == "gray":
        plane = image if image.ndim == 2 else cv2.cvtColor(image, cv2.COLOR_BGR2GRAY)
        return plane, [0, 256]
    if channel == "hue" and image.ndim == 3:
        return cv2.cvtColor(image, cv2.COLOR_BGR2HSV)[:, :, 0], [0, 180]
    raise ValueError("hue requires a color image")


def process(image, request):
    if image is None or image.dtype != np.uint8:
        raise ValueError("an 8-bit image is required")
    operation = request["operation"]
    if operation == "histogram":
        channel = request["channel"]
        plane, limits = plane_and_range(image, channel)
        hist = cv2.calcHist([plane], [0], None, [request["bins"]], limits)
        return None, [channel, hist.ravel().tolist()]
    if operation == "backproject":
        histogram = request["histogram"]
        if len(histogram) != 2 or not isinstance(histogram[1], list):
            raise ValueError("expected a histogram containing channel and bin counts")
        plane, limits = plane_and_range(image, histogram[0])
        counts = np.asarray(histogram[1], dtype=np.float32)
        if counts.ndim != 1 or not counts.size or not np.isfinite(counts).all() or np.any(counts < 0):
            raise ValueError("invalid histogram bin counts")
        peak = counts.max()
        if peak > 0:
            counts = counts / peak * 255
        return cv2.calcBackProject([plane], [0], counts, limits, 1), None
    if operation == "camshift":
        if image.ndim != 2:
            raise ValueError("CamShift requires a grayscale probability image")
        x, y, width, height = request["window"]
        if x < 0 or y < 0 or width <= 0 or height <= 0:
            raise ValueError("invalid tracking window")
        if x + width > image.shape[1] or y + height > image.shape[0]:
            raise ValueError("tracking window must fit inside the image")
        box, window = cv2.CamShift(
            image, (x, y, width, height),
            (cv2.TERM_CRITERIA_EPS | cv2.TERM_CRITERIA_COUNT, 10, 1),
        )
        preview = cv2.cvtColor(image, cv2.COLOR_GRAY2BGR)
        if min(box[1]) > 0:
            cv2.ellipse(preview, box, (0, 255, 0), 2)
        return preview, [list(window), list(box[0]), list(box[1]), box[2]]
    if operation == "circles":
        min_radius, max_radius = request["radii"]
        if max_radius and max_radius <= min_radius:
            raise ValueError("maximum radius must be greater than minimum radius")
        gray, _ = plane_and_range(image, "gray")
        circles = cv2.HoughCircles(
            gray, cv2.HOUGH_GRADIENT, 1, request["min_distance"],
            param1=request["edge_threshold"], param2=request["center_threshold"],
            minRadius=min_radius, maxRadius=max_radius,
        )
        if image.ndim == 2:
            preview = cv2.cvtColor(gray, cv2.COLOR_GRAY2BGR)
        elif image.shape[2] == 4:
            preview = cv2.cvtColor(image, cv2.COLOR_BGRA2BGR)
        else:
            preview = image.copy()
        if circles is None:
            return preview, []
        for x, y, radius in circles[0]:
            cv2.circle(preview, (round(float(x)), round(float(y))), round(float(radius)), (0, 255, 0), 2)
        return preview, circles[0].tolist()
    raise ValueError("unsupported histogram or detection operation")


def main():
    request = json.load(sys.stdin)
    png = np.frombuffer(base64.b64decode(request["image"]), np.uint8)
    image = cv2.imdecode(png, cv2.IMREAD_UNCHANGED)
    preview, values = process(image, request)
    result = {}
    if preview is not None:
        ok, encoded = cv2.imencode(".png", preview)
        if not ok:
            raise ValueError("could not encode result image")
        result["image"] = base64.b64encode(encoded).decode("ascii")
    if values is not None:
        result["values"] = values
    json.dump(result, sys.stdout, allow_nan=False)


if __name__ == "__main__":
    try:
        main()
    except (ValueError, cv2.error) as error:
        print(error, file=sys.stderr)
        sys.exit(1)
