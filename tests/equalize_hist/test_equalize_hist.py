import cv2
import numpy as np

from src.color.equalize_hist.equalize_hist import equalize_hist


def test_equalize_hist_matches_opencv_and_supports_destination():
    source = np.array(
        [
            [50, 50, 100],
            [150, 200, 200],
        ],
        dtype=np.uint8,
    )
    original = source.copy()
    destination = np.zeros_like(source)

    result = equalize_hist(source, dst=destination)

    assert result is destination
    np.testing.assert_array_equal(result, cv2.equalizeHist(source))
    np.testing.assert_array_equal(result, [[0, 0, 64], [128, 255, 255]])
    np.testing.assert_array_equal(source, original)
