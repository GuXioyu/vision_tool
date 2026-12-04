import json
import sys

import cv2
import numpy as np


def contour_area(contour, oriented=False):
    contour = np.asarray(contour, dtype=np.int32).reshape(-1, 1, 2)
    return cv2.contourArea(contour, oriented=oriented)


def contour_moments(contour):
    points = np.asarray(contour, dtype=np.int32).reshape(-1, 1, 2)
    return cv2.moments(points)


def main():
    request = json.load(sys.stdin)
    contour = request["contour"]
    area = contour_area(contour, request["oriented"])
    moments = contour_moments(contour)
    mass = moments["m00"]
    centroid = [moments["m10"] / mass, moments["m01"] / mass] if mass != 0 else None
    json.dump({"area": area, "moments": moments, "centroid": centroid}, sys.stdout, allow_nan=False)


if __name__ == "__main__":
    main()
