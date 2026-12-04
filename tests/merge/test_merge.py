import cv2
import numpy as np

from src.color.merge.merge import merge_channels


def test_merge_channels_combines_three_planes_and_supports_destination():
    channels = (
        np.array([[10, 20], [30, 40]], dtype=np.uint8),
        np.array([[50, 60], [70, 80]], dtype=np.uint8),
        np.array([[90, 100], [110, 120]], dtype=np.uint8),
    )
    original_channels = tuple(channel.copy() for channel in channels)
    destination = np.zeros((2, 2, 3), dtype=np.uint8)

    result = merge_channels(channels, dst=destination)

    assert result is destination
    np.testing.assert_array_equal(result, cv2.merge(channels))
    np.testing.assert_array_equal(result[0, 0], [10, 50, 90])
    for channel, original in zip(channels, original_channels):
        np.testing.assert_array_equal(channel, original)
