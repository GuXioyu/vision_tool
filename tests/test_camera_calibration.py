import tempfile
import unittest
from pathlib import Path

import cv2
import numpy as np

from src.calibration.camera_calibration import calibrate_camera


class CameraCalibrationTests(unittest.TestCase):
    def test_calibrates_camera_from_perspective_chessboard_images(self):
        with tempfile.TemporaryDirectory() as directory:
            image_paths = []
            columns = 6
            rows = 5
            square_size = 12.5
            board = np.full(((rows + 1) * 50, (columns + 1) * 50), 255, dtype=np.uint8)
            for row in range(rows + 1):
                for column in range(columns + 1):
                    if (row + column) % 2 == 0:
                        cv2.rectangle(
                            board,
                            (column * 50, row * 50),
                            ((column + 1) * 50, (row + 1) * 50),
                            0,
                            thickness=-1,
                        )

            source = np.float32(
                [[0, 0], [350, 0], [350, 300], [0, 300]]
            )
            destinations = [
                [[80, 60], [430, 70], [420, 370], [70, 360]],
                [[110, 80], [440, 110], [410, 390], [90, 350]],
                [[60, 100], [400, 65], [440, 340], [90, 390]],
            ]
            for index, destination in enumerate(destinations):
                transform = cv2.getPerspectiveTransform(
                    source, np.float32(destination)
                )
                image = cv2.warpPerspective(
                    board, transform, (520, 460), borderValue=255
                )
                path = Path(directory) / f"view_{index}.png"
                self.assertTrue(cv2.imwrite(str(path), image))
                image_paths.append(str(path))

            result = calibrate_camera(
                image_paths,
                columns,
                rows,
                square_size,
                "mm",
            )

        self.assertEqual(result["image_count"], 3)
        self.assertEqual(result["image_size"], [520, 460])
        self.assertEqual(len(result["camera_matrix"]), 3)
        self.assertEqual(len(result["distortion_coefficients"]), 5)
        self.assertTrue(np.isfinite(result["reprojection_error"]))
        self.assertEqual(result["square_size"], square_size)
        self.assertEqual(result["unit"], "mm")

    def test_rejects_fewer_than_three_detected_chessboards(self):
        with tempfile.TemporaryDirectory() as directory:
            image = np.full((240, 320), 127, dtype=np.uint8)
            image_paths = []
            for index in range(3):
                path = Path(directory) / f"no_board_{index}.png"
                self.assertTrue(cv2.imwrite(str(path), image))
                image_paths.append(str(path))

            with self.assertRaisesRegex(ValueError, "有效数量为 0"):
                calibrate_camera(image_paths, 6, 5, 1.0, "mm")

    def test_rejects_images_with_different_dimensions(self):
        with tempfile.TemporaryDirectory() as directory:
            image_paths = []
            for index, width in enumerate((320, 320, 321)):
                path = Path(directory) / f"view_{index}.png"
                image = np.full((240, width), 127, dtype=np.uint8)
                self.assertTrue(cv2.imwrite(str(path), image))
                image_paths.append(str(path))

            with self.assertRaisesRegex(ValueError, "尺寸不一致"):
                calibrate_camera(image_paths, 6, 5, 1.0, "mm")


if __name__ == "__main__":
    unittest.main()
