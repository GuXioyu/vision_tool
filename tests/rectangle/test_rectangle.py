import cv2
import numpy as np

from src.drawing.rectangle.rectangle import draw_rectangle


def test_draw_rectangle_modifies_and_returns_source_image():
    image = np.zeros((5, 5), dtype=np.uint8)

    result = draw_rectangle(image, (1, 1), (3, 3), 255, thickness=1)

    assert result is image
    np.testing.assert_array_equal(
        result,
        np.array(
            [
                [0, 0, 0, 0, 0],
                [0, 255, 255, 255, 0],
                [0, 255, 0, 255, 0],
                [0, 255, 255, 255, 0],
                [0, 0, 0, 0, 0],
            ],
            dtype=np.uint8,
        ),
    )


def test_draw_rectangle_uses_bgr_color_and_supports_filled_shape():
    image = np.zeros((3, 3, 3), dtype=np.uint8)

    result = draw_rectangle(image, [0, 0], [1, 1], [10, 20, 30], thickness=-1)

    assert result is image
    np.testing.assert_array_equal(result[0, 0], [10, 20, 30])
    np.testing.assert_array_equal(result[1, 1], [10, 20, 30])
    np.testing.assert_array_equal(result[2, 2], [0, 0, 0])
