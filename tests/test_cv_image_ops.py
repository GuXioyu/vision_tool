import unittest

import cv2
import numpy as np

from src.shared import cv_image_ops
from src.shared.cv_image_ops import (
    bilateral_filter,
    canny_edges,
    copy_make_border,
    dilate_image,
    erode_image,
    bitwise_and,
    flip_image,
    gaussian_blur,
    mean_blur,
    median_blur,
    morphology_ex,
    resize_image,
    rotate_image,
)


class CvImageOperationTests(unittest.TestCase):
    def test_bitwise_and_supports_both_sources_destination_and_mask(self):
        first = np.array([[0b11110000, 0b10101010]], dtype=np.uint8)
        second = np.array([[0b11001100, 0b01010101]], dtype=np.uint8)
        destination = np.array([[17, 23]], dtype=np.uint8)
        mask = np.array([[255, 0]], dtype=np.uint8)
        original_sources = [first.copy(), second.copy(), mask.copy()]

        result = bitwise_and(first, second, dst=destination, mask=mask)

        self.assertIs(destination, result)
        np.testing.assert_array_equal(result, [[0b11000000, 23]])
        for image, original in zip((first, second, mask), original_sources):
            np.testing.assert_array_equal(image, original)

    def test_crop_roi_uses_xy_coordinates_and_excludes_stop_pixels(self):
        image = np.arange(60, dtype=np.uint8).reshape(4, 5, 3)

        result = cv_image_ops.crop_roi(image, x_start=1, x_stop=4, y_start=2, y_stop=4)

        self.assertEqual(result.shape, (2, 3, 3))
        np.testing.assert_array_equal(result[0, 0], [33, 34, 35])
        np.testing.assert_array_equal(result[1, 2], [54, 55, 56])

    def test_crop_roi_accepts_negative_coordinates_and_omitted_stops(self):
        image = np.arange(12, dtype=np.uint8).reshape(3, 4)

        result = cv_image_ops.crop_roi(image, x_start=-2, x_stop=None, y_start=-2, y_stop=None)

        np.testing.assert_array_equal(result, [[6, 7], [10, 11]])

    def test_crop_roi_reports_empty_region(self):
        image = np.zeros((3, 4), dtype=np.uint8)

        with self.assertRaisesRegex(ValueError, "empty ROI"):
            cv_image_ops.crop_roi(image, x_start=4, x_stop=None, y_start=0, y_stop=None)

    def test_copy_make_border_supports_border_modes_color_and_destination(self):
        image = np.array([[1, 2], [3, 4]], dtype=np.uint8)
        destination = np.zeros((4, 4), dtype=np.uint8)

        constant_result = copy_make_border(
            image,
            top=1,
            bottom=1,
            left=1,
            right=1,
            border_type=cv2.BORDER_CONSTANT,
            value=(9, 0, 0, 0),
        )
        reflected_result = copy_make_border(
            image,
            top=1,
            bottom=1,
            left=1,
            right=1,
            border_type=cv2.BORDER_REFLECT_101,
        )
        destination_result = copy_make_border(
            image,
            top=1,
            bottom=1,
            left=1,
            right=1,
            border_type=cv2.BORDER_REPLICATE,
            dst=destination,
        )

        self.assertTrue(np.array_equal(constant_result[0], [9, 9, 9, 9]))
        self.assertTrue(np.array_equal(reflected_result[0], [4, 3, 4, 3]))
        self.assertEqual(destination_result.shape, (4, 4))
        self.assertIs(destination, destination_result)
        self.assertTrue(np.array_equal(image, [[1, 2], [3, 4]]))

    def test_resize_supports_target_size_scale_factors_and_destination(self):
        image = np.array([[1, 2], [3, 4]], dtype=np.uint8)
        destination = np.zeros((3, 3), dtype=np.uint8)

        target_size_result = resize_image(
            image,
            dsize=(4, 2),
            interpolation=cv2.INTER_NEAREST,
        )
        scale_result = resize_image(
            image,
            dsize=(0, 0),
            fx=2,
            fy=3,
            interpolation=cv2.INTER_NEAREST,
        )
        destination_result = resize_image(
            image,
            dsize=(3, 3),
            dst=destination,
            interpolation=cv2.INTER_NEAREST,
        )

        self.assertEqual(target_size_result.shape, (2, 4))
        self.assertEqual(scale_result.shape, (6, 4))
        self.assertEqual(destination_result.shape, (3, 3))
        self.assertIs(destination, destination_result)
        self.assertTrue(np.array_equal(destination, destination_result))
        self.assertTrue(np.array_equal(image, [[1, 2], [3, 4]]))

    def test_rotate_supports_all_documented_right_angle_rotations(self):
        image = np.array([[1, 2, 3], [4, 5, 6]], dtype=np.uint8)
        original = image.copy()
        expected_results = [
            (cv2.ROTATE_90_CLOCKWISE, np.array([[4, 1], [5, 2], [6, 3]], dtype=np.uint8)),
            (cv2.ROTATE_180, np.array([[6, 5, 4], [3, 2, 1]], dtype=np.uint8)),
            (cv2.ROTATE_90_COUNTERCLOCKWISE, np.array([[3, 6], [2, 5], [1, 4]], dtype=np.uint8)),
        ]

        for rotation_code, expected in expected_results:
            with self.subTest(rotation_code=rotation_code):
                result = rotate_image(image, rotation_code)

                self.assertTrue(np.array_equal(result, expected))
                self.assertTrue(np.array_equal(image, original))

    def test_flip_supports_horizontal_vertical_and_both_directions(self):
        image = np.array([[1, 2, 3], [4, 5, 6]], dtype=np.uint8)
        original = image.copy()
        expected_results = [
            (1, np.array([[3, 2, 1], [6, 5, 4]], dtype=np.uint8)),
            (0, np.array([[4, 5, 6], [1, 2, 3]], dtype=np.uint8)),
            (-1, np.array([[6, 5, 4], [3, 2, 1]], dtype=np.uint8)),
        ]

        for flip_code, expected in expected_results:
            with self.subTest(flip_code=flip_code):
                result = flip_image(image, flip_code)

                self.assertTrue(np.array_equal(result, expected))
                self.assertTrue(np.array_equal(image, original))

    def test_morphology_ex_supports_all_documented_operations(self):
        image = np.zeros((7, 7), dtype=np.uint8)
        image[2:5, 1:4] = 255
        image[0, 6] = 255
        kernel = np.ones((1, 3), dtype=np.uint8)
        operations = [
            ("open", cv2.MORPH_OPEN),
            ("close", cv2.MORPH_CLOSE),
            ("gradient", cv2.MORPH_GRADIENT),
            ("tophat", cv2.MORPH_TOPHAT),
            ("blackhat", cv2.MORPH_BLACKHAT),
        ]

        for operation_name, operation_code in operations:
            with self.subTest(operation=operation_name):
                result = morphology_ex(
                    image,
                    operation_name,
                    kernel_width=3,
                    kernel_height=1,
                    iterations=2,
                )
                expected = cv2.morphologyEx(
                    image,
                    operation_code,
                    kernel,
                    iterations=2,
                )

                self.assertEqual(result.shape, image.shape)
                self.assertEqual(result.dtype, image.dtype)
                self.assertTrue(np.array_equal(result, expected))

    def test_dilate_expands_white_foreground_with_rectangular_kernel(self):
        image = np.zeros((5, 5), dtype=np.uint8)
        image[2, 2] = 255
        original = image.copy()

        result = dilate_image(image, kernel_width=3, kernel_height=3, iterations=1)

        expected = np.zeros((5, 5), dtype=np.uint8)
        expected[1:4, 1:4] = 255
        self.assertEqual(result.shape, image.shape)
        self.assertEqual(result.dtype, image.dtype)
        self.assertTrue(np.array_equal(image, original))
        self.assertTrue(np.array_equal(result, expected))

    def test_erode_shrinks_white_foreground_with_rectangular_kernel(self):
        image = np.array(
            [
                [0, 0, 0, 0, 0],
                [0, 255, 255, 255, 0],
                [0, 255, 255, 255, 0],
                [0, 255, 255, 255, 0],
                [0, 0, 0, 0, 0],
            ],
            dtype=np.uint8,
        )
        original = image.copy()

        result = erode_image(image, kernel_width=3, kernel_height=3, iterations=1)

        expected = np.zeros((5, 5), dtype=np.uint8)
        expected[2, 2] = 255
        self.assertEqual(result.shape, image.shape)
        self.assertEqual(result.dtype, image.dtype)
        self.assertTrue(np.array_equal(image, original))
        self.assertTrue(np.array_equal(result, expected))

    def test_bilateral_filter_preserves_strong_edges_for_gray_and_color(self):
        image = np.array(
            [
                [0, 0, 255],
                [0, 0, 255],
                [0, 0, 255],
            ],
            dtype=np.uint8,
        )
        original = image.copy()

        result = bilateral_filter(image, d=3, sigma_color=10, sigma_space=1)
        color_image = cv2.cvtColor(image, cv2.COLOR_GRAY2BGR)
        color_result = bilateral_filter(
            color_image,
            d=3,
            sigma_color=10,
            sigma_space=1,
        )

        self.assertEqual(result.shape, image.shape)
        self.assertEqual(result.dtype, image.dtype)
        self.assertTrue(np.array_equal(image, original))
        self.assertTrue(np.array_equal(result, image))
        self.assertEqual(color_result.shape, color_image.shape)
        self.assertEqual(color_result.dtype, color_image.dtype)
        self.assertTrue(np.array_equal(color_result, color_image))

    def test_mean_blur_averages_neighboring_pixels(self):
        image = np.zeros((3, 3), dtype=np.float32)
        image[1, 1] = 9

        result = mean_blur(image, ksize=(3, 3))

        self.assertEqual(result.shape, image.shape)
        self.assertEqual(result.dtype, image.dtype)
        self.assertTrue(
            np.array_equal(
                result,
                np.array(
                    [
                        [4, 2, 4],
                        [2, 1, 2],
                        [4, 2, 4],
                    ],
                    dtype=np.float32,
                ),
            )
        )

    def test_median_blur_removes_isolated_impulse(self):
        image = np.zeros((5, 5), dtype=np.uint8)
        image[2, 2] = 255
        original = image.copy()

        result = median_blur(image, ksize=3)

        self.assertEqual(result.shape, image.shape)
        self.assertEqual(result.dtype, image.dtype)
        self.assertTrue(np.array_equal(image, original))
        self.assertEqual(np.count_nonzero(result), 0)

    def test_gaussian_blur_smooths_impulse_and_preserves_image_format(self):
        image = np.zeros((7, 7), dtype=np.uint8)
        image[3, 3] = 160
        original = image.copy()

        result = gaussian_blur(image, ksize=3, sigma_x=0)

        self.assertEqual(result.shape, image.shape)
        self.assertEqual(result.dtype, image.dtype)
        self.assertTrue(np.array_equal(image, original))
        self.assertTrue(
            np.array_equal(
                result[2:5, 2:5],
                np.array(
                    [
                        [10, 20, 10],
                        [20, 40, 20],
                        [10, 20, 10],
                    ],
                    dtype=np.uint8,
                ),
            )
        )

    def test_canny_returns_single_channel_edge_image(self):
        image = np.zeros((64, 64), dtype=np.uint8)
        image[:, 32:] = 255

        edges = canny_edges(image, 50, 100, 3, False)

        self.assertEqual(edges.shape, image.shape)
        self.assertEqual(edges.dtype, np.uint8)
        self.assertGreater(np.count_nonzero(edges), 0)
        self.assertTrue(set(np.unique(edges)).issubset({0, 255}))


if __name__ == "__main__":
    unittest.main()
