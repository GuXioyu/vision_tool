import cv2
import numpy as np

from src.contours.bounding_rect.bounding_rect import bounding_rect


def test_bounding_rect_returns_origin_and_pixel_extent():
    points = [[1, 2], [5, 2], [5, 5], [1, 5]]

    result = bounding_rect(points)

    assert result == cv2.boundingRect(np.array(points, dtype=np.int32))
    assert result == (1, 2, 5, 4)
