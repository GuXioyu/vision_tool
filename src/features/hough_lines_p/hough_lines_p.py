import base64
import json
import sys

import cv2
import numpy as np


def detect_segments(edges, threshold=50, min_line_length=50, max_line_gap=10):
    if edges is None or edges.ndim != 2 or edges.dtype != np.uint8:
        raise ValueError("HoughLinesP requires a single-channel uint8 edge image")
    lines = cv2.HoughLinesP(
        edges.copy(), 1, np.pi / 180, threshold,
        minLineLength=min_line_length, maxLineGap=max_line_gap,
    )
    if lines is None:
        return []
    return lines.reshape(-1, 2, 2).tolist()


def main():
    request = json.load(sys.stdin)
    png = base64.b64decode(request["image"])
    edges = cv2.imdecode(np.frombuffer(png, dtype=np.uint8), cv2.IMREAD_UNCHANGED)
    if edges is not None and edges.ndim == 3:
        gray = cv2.cvtColor(edges, cv2.COLOR_BGRA2GRAY if edges.shape[2] == 4 else cv2.COLOR_BGR2GRAY)
        if gray.dtype != np.uint8:
            gray = cv2.normalize(gray, None, 0, 255, cv2.NORM_MINMAX).astype(np.uint8)
        edges = cv2.Canny(gray, 60, 160)
    segments = detect_segments(
        edges, request["threshold"], request["minLineLength"], request["maxLineGap"],
    )
    json.dump({"segments": segments}, sys.stdout)


if __name__ == "__main__":
    try:
        main()
    except (ValueError, cv2.error) as error:
        print(str(error), file=sys.stderr)
        sys.exit(1)
