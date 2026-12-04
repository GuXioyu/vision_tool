import cv2
import numpy as np
import pytest

from src.color.cvt_color.cvt_color import COLOR_CONVERSIONS, convert_color


def test_convert_color_supports_seven_common_conversion_modes():
    image = np.array(
        [
            [[0, 0, 255], [0, 255, 0]],
            [[255, 0, 0], [20, 40, 60]],
        ],
        dtype=np.uint8,
    )
    expected_codes = {
        "bgr_to_rgb": cv2.COLOR_BGR2RGB,
        "bgr_to_gray": cv2.COLOR_BGR2GRAY,
        "bgr_to_hsv": cv2.COLOR_BGR2HSV,
        "hsv_to_bgr": cv2.COLOR_HSV2BGR,
        "bgr_to_hls": cv2.COLOR_BGR2HLS,
        "bgr_to_ycrcb": cv2.COLOR_BGR2YCrCb,
        "bgr_to_lab": cv2.COLOR_BGR2Lab,
    }

    assert COLOR_CONVERSIONS == expected_codes
    for mode, code in expected_codes.items():
        result = convert_color(image, mode)
        np.testing.assert_array_equal(result, cv2.cvtColor(image, code))
        assert result.dtype == image.dtype


def test_convert_color_rejects_modes_outside_the_common_list():
    image = np.zeros((2, 2, 3), dtype=np.uint8)

    with pytest.raises(ValueError, match="unsupported color conversion"):
        convert_color(image, "bgr_to_xyz")
