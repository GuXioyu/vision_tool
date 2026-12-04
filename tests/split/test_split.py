import numpy as np

from src.color.split.split import split_channels


def test_split_bgr_image_returns_blue_green_red_channels():
    image = np.array([[[10, 20, 30], [40, 50, 60]]], dtype=np.uint8)

    blue, green, red = split_channels(image)

    np.testing.assert_array_equal(blue, [[10, 40]])
    np.testing.assert_array_equal(green, [[20, 50]])
    np.testing.assert_array_equal(red, [[30, 60]])
