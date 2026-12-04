import cv2
import numpy as np

from src.contours.min_area_rect.min_area_rect import min_area_rect


def test_min_area_rect_returns_center_sides_and_opencv_angle():
    points = [[0, 0], [4, 0], [4, 2], [0, 2]]
    expected = cv2.minAreaRect(np.array(points, dtype=np.int32))
    original = [point[:] for point in points]

    result = min_area_rect(points)

    assert result == expected
    center, size, _angle = result
    assert center == (2.0, 1.0)
    assert sorted(size) == [2.0, 4.0]
    assert points == original
