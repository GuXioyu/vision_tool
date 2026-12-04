import json
import sys

import cv2
import numpy as np


def point_polygon_test(contour, point, measure_distance=False):
    contour = np.asarray(contour, dtype=np.int32).reshape(-1, 1, 2)
    point = (float(point[0]), float(point[1]))
    return cv2.pointPolygonTest(contour, point, measure_distance)


def main():
    request = json.load(sys.stdin)
    result = point_polygon_test(
        request["contour"],
        request["point"],
        request["measure_distance"],
    )
    json.dump({"result": result}, sys.stdout)


if __name__ == "__main__":
    main()
