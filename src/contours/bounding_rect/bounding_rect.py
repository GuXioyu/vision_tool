import json
import sys

import cv2
import numpy as np


def bounding_rect(points):
    points = np.asarray(points, dtype=np.int32).reshape(-1, 1, 2)
    return cv2.boundingRect(points)


def main():
    request = json.load(sys.stdin)
    x, y, width, height = bounding_rect(request["points"])
    json.dump(
        {
            "x": x,
            "y": y,
            "width": width,
            "height": height,
        },
        sys.stdout,
    )


if __name__ == "__main__":
    main()
