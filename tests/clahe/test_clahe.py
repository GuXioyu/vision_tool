import cv2
import numpy as np

from src.color.clahe.clahe import apply_clahe


def test_apply_clahe_matches_opencv_without_modifying_source():
    source = np.array(
        [
            [0, 0, 0, 255],
            [0, 32, 128, 255],
            [0, 64, 192, 255],
            [0, 0, 0, 255],
        ],
        dtype=np.uint8,
    )
    original = source.copy()
    expected = cv2.createCLAHE(clipLimit=2.0, tileGridSize=(2, 2)).apply(source)

    result = apply_clahe(source, clip_limit=2.0, tile_grid_size=(2, 2))

    np.testing.assert_array_equal(result, expected)
    assert result.dtype == np.uint8
    np.testing.assert_array_equal(source, original)


def test_apply_clahe_preserves_uint16_and_writes_destination():
    source = np.array([[0, 0], [0, 65535]], dtype=np.uint16)
    destination = np.zeros_like(source)

    result = apply_clahe(
        source,
        clip_limit=2.0,
        tile_grid_size=(1, 1),
        dst=destination,
    )

    assert result is destination
    assert result.dtype == np.uint16
    np.testing.assert_array_equal(
        result,
        cv2.createCLAHE(clipLimit=2.0, tileGridSize=(1, 1)).apply(source),
    )
