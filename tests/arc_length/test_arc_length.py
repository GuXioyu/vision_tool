from src.contours.arc_length.arc_length import arc_length


def test_arc_length_respects_closed_setting_without_changing_points():
    contour = [[0, 0], [4, 0], [4, 3], [0, 3]]
    original = [point[:] for point in contour]

    closed_length = arc_length(contour, closed=True)
    open_length = arc_length(contour, closed=False)

    assert closed_length == 14.0
    assert open_length == 11.0
    assert contour == original
