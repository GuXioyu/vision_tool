import cv2
import numpy as np

from src.calibration.undistort_points.undistort_points import undistort_points


def test_undistort_points_returns_normalized_coordinates_by_default():
    points = np.array([[50, 50], [70, 90]], dtype=np.float64)
    camera_matrix = np.array(
        [[100, 0, 50], [0, 100, 50], [0, 0, 1]],
        dtype=np.float64,
    )

    result = undistort_points(points, camera_matrix, None)

    np.testing.assert_allclose(result.reshape(-1, 2), [[0, 0], [0.2, 0.4]])


def test_undistort_points_uses_new_camera_matrix_for_pixel_coordinates():
    points = np.array([[50, 50], [70, 90]], dtype=np.float64)
    camera_matrix = np.array(
        [[100, 0, 50], [0, 100, 50], [0, 0, 1]],
        dtype=np.float64,
    )
    new_camera_matrix = camera_matrix.copy()

    result = undistort_points(
        points,
        camera_matrix,
        np.zeros(5),
        projection_matrix=new_camera_matrix,
    )
    expected = cv2.undistortPoints(
        points.reshape(-1, 1, 2),
        camera_matrix,
        np.zeros(5),
        P=new_camera_matrix,
    )

    np.testing.assert_array_equal(result, expected)
