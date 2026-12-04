import json
import sys

import cv2
import numpy as np


def get_optimal_new_camera_matrix(camera_matrix, dist_coeffs, image_size, alpha=0):
    camera_matrix = np.asarray(camera_matrix, dtype=np.float64).reshape(3, 3)
    dist_coeffs = np.asarray(dist_coeffs, dtype=np.float64)
    return cv2.getOptimalNewCameraMatrix(
        camera_matrix,
        dist_coeffs,
        image_size,
        alpha,
    )


def main():
    request = json.load(sys.stdin)
    new_camera_matrix, valid_pixel_roi = get_optimal_new_camera_matrix(
        request["camera_matrix"],
        request["dist_coeffs"],
        tuple(request["image_size"]),
        alpha=request["alpha"],
    )
    json.dump(
        {
            "new_camera_matrix": new_camera_matrix.tolist(),
            "valid_pixel_roi": list(valid_pixel_roi),
        },
        sys.stdout,
    )


if __name__ == "__main__":
    main()
