import cv2
import numpy as np

from src.segmentation.bitwise_or.bitwise_or import bitwise_or


def test_bitwise_or_supports_sources_destination_and_mask():
    first = np.array([[0b11110000, 0b10101010]], dtype=np.uint8)
    second = np.array([[0b11001100, 0b01010101]], dtype=np.uint8)
    destination = np.array([[17, 23]], dtype=np.uint8)
    mask = np.array([[255, 0]], dtype=np.uint8)
    original_sources = [first.copy(), second.copy(), mask.copy()]

    result = bitwise_or(first, second, dst=destination, mask=mask)

    assert result is destination
    np.testing.assert_array_equal(result, [[0b11111100, 23]])
    for image, original in zip((first, second, mask), original_sources):
        np.testing.assert_array_equal(image, original)

    expected = cv2.bitwise_or(first, second)
    np.testing.assert_array_equal(
        bitwise_or(first, second),
        expected,
    )
