import unittest

import cv2
import numpy as np

from src.segmentation.cv_threshold import adaptive_threshold, global_threshold


class ThresholdTests(unittest.TestCase):
    def test_global_threshold_returns_expected_binary_image(self):
        image = np.array([[10, 20, 30]], dtype=np.uint8)

        result = global_threshold(image, 20, 255, "binary")

        self.assertTrue(np.array_equal(result, np.array([[0, 0, 255]], dtype=np.uint8)))

    def test_global_threshold_supports_inverse_and_otsu(self):
        image = np.array([[0, 0, 255, 255]], dtype=np.uint8)

        result = global_threshold(
            image,
            20,
            255,
            "binary_inverse",
            automatic_method="otsu",
        )

        self.assertTrue(np.array_equal(result, np.array([[255, 255, 0, 0]], dtype=np.uint8)))

    def test_adaptive_threshold_converts_color_image_and_returns_binary(self):
        image = np.zeros((9, 9, 3), dtype=np.uint8)
        image[4, 4] = 255

        result = adaptive_threshold(
            image,
            max_value=255,
            adaptive_method="mean",
            threshold_type="binary",
            block_size=3,
            c=0,
        )

        self.assertEqual(result.shape, image.shape[:2])
        self.assertEqual(result.dtype, np.uint8)
        self.assertEqual(int(result[4, 4]), 255)
        self.assertEqual(int(result[0, 0]), 0)

    def test_adaptive_threshold_rejects_even_block_size(self):
        image = np.zeros((9, 9), dtype=np.uint8)

        with self.assertRaisesRegex(ValueError, "odd and greater than 1"):
            adaptive_threshold(image, 255, "mean", "binary", 4, 0)

    def test_global_threshold_rejects_unknown_threshold_type(self):
        image = np.zeros((2, 2), dtype=np.uint8)

        with self.assertRaisesRegex(ValueError, "unsupported threshold type"):
            global_threshold(image, 127, 255, "unknown")


if __name__ == "__main__":
    unittest.main()
