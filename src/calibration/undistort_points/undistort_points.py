import json
import sys

import cv2
import numpy as np


def undistort_points(src, camera_matrix, dist_coeffs, projection_matrix=None):
    src = np.asarray(src, dtype=np.float64).reshape(-1, 1, 2)
    camera_matrix = np.asarray(camera_matrix, dtype=np.float64).reshape(3, 3)
    if dist_coeffs is not None:
        dist_coeffs = np.asarray(dist_coeffs, dtype=np.float64)
    if projection_matrix is not None:
        projection_matrix = np.asarray(projection_matrix, dtype=np.float64)
        projection_matrix = projection_matrix.reshape(3, 3)

    return cv2.undistortPoints(
        src,
        camera_matrix,
        dist_coeffs,
        P=projection_matrix,
    )


def main():
    request = json.load(sys.stdin)
    result = undistort_points(
        request["src"],
        request["camera_matrix"],
        request.get("dist_coeffs"),
        projection_matrix=request.get("projection_matrix"),
    )
    json.dump({"points": result.reshape(-1, 2).tolist()}, sys.stdout)


if __name__ == "__main__":
    main()
