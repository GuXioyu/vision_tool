import cv2

from src.contours.box_points.box_points import box_points


def test_box_points_preserves_opencv_float_vertices_and_order():
    box = ((2.0, 1.0), (4.0, 2.0), 0.0)
    expected = cv2.boxPoints(box)

    result = box_points(box)

    assert result == expected.tolist()
    assert result[0] == [0.0, 2.0]
