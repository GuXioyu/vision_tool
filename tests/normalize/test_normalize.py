import cv2
import numpy as np

from src.color.normalize.normalize import normalize_image


def test_normalize_image_maps_values_to_requested_minmax_range():
    image = np.array([[10, 20, 30]], dtype=np.uint8)

    result = normalize_image(image, alpha=0, beta=255)
    expected = cv2.normalize(image, None, 0, 255, cv2.NORM_MINMAX)

    np.testing.assert_array_equal(result, expected)
    assert result.min() == 0
    assert result.max() == 255


def test_normalize_image_keeps_float_output_for_float_input():
    image = np.array([[10, 20, 30]], dtype=np.float32)

    result = normalize_image(image, alpha=0, beta=1)

    np.testing.assert_allclose(result, [[0, 0.5, 1]])
    assert result.dtype == np.float32
