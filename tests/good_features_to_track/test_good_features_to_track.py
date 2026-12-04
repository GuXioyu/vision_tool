import cv2
import numpy as np

from src.features.good_features_to_track.good_features_to_track import good_features_to_track


def test_good_features_to_track_returns_xy_corners_and_preserves_source():
    image = np.pad(np.full((6, 6), 255, dtype=np.uint8), 3)
    original = image.copy()

    result = good_features_to_track(image, 4, 0.01, 1)

    np.testing.assert_array_equal(
        result,
        cv2.goodFeaturesToTrack(image, 4, 0.01, 1).reshape(-1, 2),
    )
    assert sorted(map(tuple, result)) == [
        (3.0, 3.0),
        (3.0, 8.0),
        (8.0, 3.0),
        (8.0, 8.0),
    ]
    np.testing.assert_array_equal(image, original)


def test_good_features_to_track_returns_empty_list_when_no_corner_is_found():
    image = np.zeros((8, 8), dtype=np.uint8)

    result = good_features_to_track(image, 10, 0.01, 1)

    assert result == []


def test_good_features_to_track_applies_optional_mask():
    image = np.pad(np.full((6, 6), 255, dtype=np.uint8), 3)
    mask = np.zeros_like(image)
    mask[3:9, 3:9] = 255

    result = good_features_to_track(image, 4, 0.01, 1, mask)

    assert result
    assert all(3 <= x < 9 and 3 <= y < 9 for x, y in result)
