import cv2
import numpy as np

from src.contours.contour_area.contour_area import contour_area


def test_contour_area_returns_geometric_area_not_raster_pixel_count():
    contour = [[0, 0], [4, 0], [4, 3], [0, 3]]

    result = contour_area(contour)

    assert result == 12.0


def test_contour_area_preserves_orientation_sign_when_requested():
    contour = [[0, 0], [4, 0], [4, 3], [0, 3]]
    reversed_contour = list(reversed(contour))

    forward_area = contour_area(contour, oriented=True)
    reverse_area = contour_area(reversed_contour, oriented=True)

    assert forward_area == cv2.contourArea(
        np.array(contour, dtype=np.int32),
        oriented=True,
    )
    assert reverse_area == -forward_area
