import cv2
import numpy as np

from src.drawing.draw_contours.draw_contours import draw_contours


def test_draw_contours_draws_all_contours_in_bgr_and_modifies_image():
    image = np.zeros((6, 6, 3), dtype=np.uint8)
    contours = [
        [[1, 1], [3, 1], [3, 3], [1, 3]],
        [[4, 4], [5, 4], [5, 5], [4, 5]],
    ]

    result = draw_contours(image, contours, [10, 20, 30], thickness=1)

    expected = np.zeros_like(image)
    cv2.drawContours(
        expected,
        [np.array(contour, dtype=np.int32).reshape(-1, 1, 2) for contour in contours],
        -1,
        (10, 20, 30),
        thickness=1,
    )
    assert result is image
    np.testing.assert_array_equal(result, expected)


def test_draw_contours_converts_bgr_color_for_grayscale_image():
    image = np.zeros((5, 5), dtype=np.uint8)
    contours = [[[1, 1], [3, 1], [3, 3]]]

    result = draw_contours(image, contours, [0, 255, 0], thickness=1)

    assert result is image
    assert np.max(result) == cv2.cvtColor(
        np.array([[[0, 255, 0]]], dtype=np.uint8),
        cv2.COLOR_BGR2GRAY,
    ).item()
