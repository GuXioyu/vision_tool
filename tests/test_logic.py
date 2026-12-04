import base64
import unittest

import cv2
import numpy as np

from src.scripting.logic import evaluate


class LogicTests(unittest.TestCase):
    def test_exposes_inputs_and_serializes_named_outputs(self):
        result = evaluate(
            {
                "code": "passed = score >= 0.8\nlabel = 'ok' if passed else 'low'",
                "inputs": {"score": 0.91},
                "outputs": [
                    {"name": "passed", "type": "bool"},
                    {"name": "label", "type": "str"},
                ],
            }
        )

        self.assertEqual(result, {"passed": True, "label": "ok"})

    def test_decodes_connected_image_as_opencv_array(self):
        image = np.zeros((2, 3, 3), dtype=np.uint8)
        image[:, :, 2] = 255
        success, encoded = cv2.imencode(".png", image)
        self.assertTrue(success)

        result = evaluate(
            {
                "code": "height, width = img.shape[:2]\nred = int(img[0, 0, 2])",
                "inputs": {
                    "img": {
                        "__vision_image_png__": base64.b64encode(encoded).decode("ascii")
                    }
                },
                "outputs": [
                    {"name": "height", "type": "int"},
                    {"name": "width", "type": "int"},
                    {"name": "red", "type": "int"},
                ],
            }
        )

        self.assertEqual(result, {"height": 2, "width": 3, "red": 255})

    def test_rejects_duplicate_output_names(self):
        with self.assertRaisesRegex(ValueError, "Duplicate output name"):
            evaluate(
                {
                    "code": "result = True",
                    "inputs": {},
                    "outputs": [
                        {"name": "result", "type": "bool"},
                        {"name": "result", "type": "bool"},
                    ],
                }
            )


if __name__ == "__main__":
    unittest.main()
