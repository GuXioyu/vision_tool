import cv2
import numpy as np

from src.calibration.get_optimal_new_camera_matrix.get_optimal_new_camera_matrix import (
    get_optimal_new_camera_matrix,
)


def test_get_optimal_new_camera_matrix_returns_matrix_and_valid_pixel_roi():
    camera_matrix = np.array(
        [[100, 0, 1], [0, 100, 1], [0, 0, 1]],
        dtype=np.float64,
    )
    dist_coeffs = np.zeros(5, dtype=np.float64)

    new_camera_matrix, valid_pixel_roi = get_optimal_new_camera_matrix(
        camera_matrix,
        dist_coeffs,
        (3, 3),
        alpha=0,
    )
    expected_matrix, expected_roi = cv2.getOptimalNewCameraMatrix(
        camera_matrix,
        dist_coeffs,
        (3, 3),
        0,
    )

    assert new_camera_matrix.shape == (3, 3)
    np.testing.assert_array_equal(new_camera_matrix, expected_matrix)
    assert valid_pixel_roi == expected_roi
    assert len(valid_pixel_roi) == 4
