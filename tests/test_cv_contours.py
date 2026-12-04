import unittest

import cv2
import numpy as np

from src.contours.cv_contours import approximate_contours, draw_contours, find_contours
from src.color.grayscale import process_image, to_grayscale


class CvFunctionTests(unittest.TestCase):
    def setUp(self):
        self.image = np.zeros((120, 160, 3), dtype=np.uint8)
        cv2.rectangle(self.image, (20, 20), (80, 90), (255, 255, 255), -1)
        cv2.circle(self.image, (120, 55), 24, (255, 255, 255), -1)

    def test_find_contours_returns_contours_and_hierarchy(self):
        contours, hierarchy = find_contours(
            self.image,
            mode=cv2.RETR_EXTERNAL,
            method=cv2.CHAIN_APPROX_SIMPLE,
        )

        self.assertEqual(len(contours), 2)
        self.assertEqual(hierarchy.shape, (1, 2, 4))

    def test_approx_poly_dp_returns_one_polygon_per_contour(self):
        contours, _ = find_contours(self.image, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_SIMPLE)

        polygons = approximate_contours(contours, epsilon=2.0, closed=True)

        self.assertEqual(len(polygons), len(contours))
        self.assertTrue(all(len(polygon) >= 3 for polygon in polygons))

    def test_draw_contours_overlays_green_lines_without_mutating_input(self):
        image = np.zeros((32, 32, 3), dtype=np.uint8)
        original = image.copy()
        contour = np.array([[[8, 8]], [[24, 8]], [[24, 24]], [[8, 24]]], dtype=np.int32)

        overlay = draw_contours(image, [contour])

        self.assertTrue(np.array_equal(image, original))
        self.assertEqual(overlay.shape, image.shape)
        self.assertEqual(overlay.dtype, image.dtype)
        self.assertTrue(np.array_equal(overlay[8, 16], [0, 255, 0]))
        self.assertTrue(np.array_equal(overlay[0, 0], image[0, 0]))

    def test_grayscale_returns_single_channel_image(self):
        gray = to_grayscale(self.image)

        self.assertEqual(gray.shape, self.image.shape[:2])
        self.assertEqual(gray.dtype, np.uint8)
        self.assertEqual(int(gray[0, 0]), 0)
        self.assertEqual(int(gray[30, 30]), 255)

    def test_binary_mode_applies_selected_threshold(self):
        image = np.array([[126, 127, 128]], dtype=np.uint8)

        result = process_image(image, mode="binary", threshold=127)

        self.assertTrue(np.array_equal(result, np.array([[0, 0, 255]], dtype=np.uint8)))

    def test_grayscale_mode_does_not_apply_threshold(self):
        image = np.array([[126, 127, 128]], dtype=np.uint8)

        result = process_image(image, threshold=127)

        self.assertTrue(np.array_equal(result, image))

    def test_binary_mode_uses_full_scale_for_16_bit_images(self):
        image = np.array([[32767, 32768]], dtype=np.uint16)

        result = process_image(image, mode="binary", threshold=32767)

        self.assertTrue(np.array_equal(result, np.array([[0, 65535]], dtype=np.uint16)))


if __name__ == "__main__":
    unittest.main()
