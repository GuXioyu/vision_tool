from src.contours.point_polygon_test.point_polygon_test import point_polygon_test


def test_point_polygon_test_returns_inside_edge_and_outside_values():
    contour = [[1, 1], [6, 1], [6, 6], [1, 6]]

    assert point_polygon_test(contour, (3, 3), measure_distance=False) == 1.0
    assert point_polygon_test(contour, (1, 3), measure_distance=False) == 0.0
    assert point_polygon_test(contour, (0, 3), measure_distance=False) == -1.0


def test_point_polygon_test_returns_signed_distance_when_enabled():
    contour = [[1, 1], [6, 1], [6, 6], [1, 6]]

    assert point_polygon_test(contour, (3, 3), measure_distance=True) == 2.0
    assert point_polygon_test(contour, (0, 3), measure_distance=True) == -1.0
