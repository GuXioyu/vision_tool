import unittest

from src.recognition.ocr import normalize_result


class OcrResultTests(unittest.TestCase):
    def test_normalizes_paddle_result_into_text_boxes_and_scores(self):
        result = normalize_result(
            {
                "res": {
                    "rec_texts": ["零件 A12", "Batch 07"],
                    "rec_scores": [0.98, 0.91],
                    "rec_polys": [
                        [[1, 2], [11, 2], [11, 7], [1, 7]],
                        [[3, 12], [15, 12], [15, 18], [3, 18]],
                    ],
                }
            }
        )

        self.assertEqual(
            result,
            [
                {
                    "text": "零件 A12",
                    "score": 0.98,
                    "polygon": [[1, 2], [11, 2], [11, 7], [1, 7]],
                },
                {
                    "text": "Batch 07",
                    "score": 0.91,
                    "polygon": [[3, 12], [15, 12], [15, 18], [3, 18]],
                },
            ],
        )


if __name__ == "__main__":
    unittest.main()
