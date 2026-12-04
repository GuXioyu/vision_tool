import numpy as np

from src.measurement.min_max_loc.min_max_loc import min_max_loc


def test_min_max_loc_returns_values_and_xy_coordinates():
    source = np.array([[64, 36], [4, 0]], dtype=np.uint8)

    result = min_max_loc(source)

    assert result == (0.0, 64.0, (1, 1), (0, 0))


def test_min_max_loc_only_searches_nonzero_mask_pixels():
    source = np.array([[64, 36], [4, 0]], dtype=np.uint8)
    mask = np.array([[0, 255], [255, 0]], dtype=np.uint8)
    original_source = source.copy()
    original_mask = mask.copy()

    result = min_max_loc(source, mask)

    assert result == (4.0, 36.0, (0, 1), (1, 0))
    np.testing.assert_array_equal(source, original_source)
    np.testing.assert_array_equal(mask, original_mask)
