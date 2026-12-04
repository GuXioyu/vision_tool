import cv2
import numpy as np

from src.segmentation.in_range.in_range import in_range


def test_in_range_supports_channel_bounds_scalar_bounds_and_destination():
    color_image = np.array(
        [
            [[0, 80, 60], [15, 255, 255], [16, 80, 60]],
            [[0, 79, 60], [15, 100, 59], [5, 120, 90]],
        ],
        dtype=np.uint8,
    )
    original_color_image = color_image.copy()
    expected_mask = cv2.inRange(color_image, (0, 80, 60), (15, 255, 255))
    destination = np.full((2, 3), 17, dtype=np.uint8)

    result = in_range(
        color_image,
        lowerb=[0, 80, 60],
        upperb=[15, 255, 255],
        dst=destination,
    )

    assert result is destination
    np.testing.assert_array_equal(result, expected_mask)
    np.testing.assert_array_equal(color_image, original_color_image)

    gray_image = np.array([[0, 50, 100], [150, 200, 255]], dtype=np.uint8)
    np.testing.assert_array_equal(
        in_range(gray_image, lowerb=100, upperb=200),
        [[0, 0, 255], [255, 255, 0]],
    )
