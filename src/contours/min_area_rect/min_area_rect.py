import json
import sys

import cv2
import numpy as np


def min_area_rect(points):
    points = np.asarray(points, dtype=np.int32).reshape(-1, 1, 2)
    center, size, angle = cv2.minAreaRect(points)
    return center, size, angle


def main():
    request = json.load(sys.stdin)
    center, size, angle = min_area_rect(request["points"])
    json.dump(
        {
            "center": center,
            "width": size[0],
            "height": size[1],
            "angle": angle,
        },
        sys.stdout,
    )


if __name__ == "__main__":
    main()
