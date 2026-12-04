import base64
import json
import sys

import cv2
import numpy as np


def flood_fill(image, seed_point, color, lo_diff=0, up_diff=0, connectivity=4):
    height, width = image.shape[:2]
    mask = np.zeros((height + 2, width + 2), dtype=np.uint8)
    if isinstance(color, (list, tuple)):
        color = tuple(color)
        if image.ndim == 2:
            pixel = np.array([[color]], dtype=np.uint8)
            color = int(cv2.cvtColor(pixel, cv2.COLOR_BGR2GRAY)[0, 0])
    if image.ndim == 3:
        lo_diff = (lo_diff, lo_diff, lo_diff)
        up_diff = (up_diff, up_diff, up_diff)
    return cv2.floodFill(
        image.copy(), mask, tuple(seed_point), color,
        loDiff=lo_diff, upDiff=up_diff, flags=connectivity,
    )


def encode_png(image):
    encoded, buffer = cv2.imencode(".png", image)
    if not encoded:
        raise ValueError("could not encode floodFill output")
    return base64.b64encode(buffer).decode("ascii")


def main():
    request = json.load(sys.stdin)
    image_bytes = base64.b64decode(request["image"])
    image = cv2.imdecode(np.frombuffer(image_bytes, dtype=np.uint8), cv2.IMREAD_UNCHANGED)
    if image is None:
        raise ValueError("could not decode floodFill input image")
    count, filled_image, mask, rect = flood_fill(
        image, request["seedPoint"], request["newVal"],
        request.get("loDiff", 0), request.get("upDiff", 0), request.get("connectivity", 4),
    )
    json.dump(
        {"image": encode_png(filled_image), "mask": encode_png(mask), "count": count, "rect": rect},
        sys.stdout,
    )


if __name__ == "__main__":
    try:
        main()
    except (ValueError, cv2.error) as error:
        print(str(error), file=sys.stderr)
        sys.exit(1)
