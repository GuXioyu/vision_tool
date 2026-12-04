import cv2
import numpy as np

from src.calibration.undistort.undistort import undistort


def test_undistort_returns_image_with_input_shape_and_type():
    image = np.arange(60, dtype=np.uint8).reshape(4, 5, 3)
    camera_matrix = np.array(
        [[100, 0, 2], [0, 100, 1.5], [0, 0, 1]],
        dtype=np.float64,
    )

    result = undistort(image, camera_matrix, np.zeros(5))

    assert result.shape == image.shape
    assert result.dtype == image.dtype
    np.testing.assert_array_equal(result, image)


def test_undistort_passes_destination_and_new_camera_matrix():
    image = np.arange(60, dtype=np.uint8).reshape(4, 5, 3)
    camera_matrix = np.array(
        [[100, 0, 2], [0, 100, 1.5], [0, 0, 1]],
        dtype=np.float64,
    )
    new_camera_matrix = np.array(
        [[80, 0, 2], [0, 80, 1.5], [0, 0, 1]],
        dtype=np.float64,
    )
    destination = np.empty_like(image)

    result = undistort(
        image,
        camera_matrix,
        np.zeros(5),
        dst=destination,
        new_camera_matrix=new_camera_matrix,
    )
    expected = cv2.undistort(
        image,
        camera_matrix,
        np.zeros(5),
        dst=np.empty_like(image),
        newCameraMatrix=new_camera_matrix,
    )

    assert result is destination
    np.testing.assert_array_equal(result, expected)
