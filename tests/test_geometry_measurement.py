import unittest

import numpy as np

from src.measurement.geometry_measurement import calculate_measurements


class GeometryMeasurementTests(unittest.TestCase):
    def test_calculates_point_and_contour_measurements_in_all_units(self):
        result = calculate_measurements(
            (0, 0),
            (3, 4),
            [[0, 0], [10, 0], [10, 20], [0, 20]],
            0.5,
        )

        self.assertEqual(result["distance_px"], 5.0)
        self.assertEqual(result["distance_mm"], 2.5)
        self.assertEqual(result["distance_cm"], 0.25)
        self.assertEqual(result["width_px"], 11.0)
        self.assertEqual(result["height_px"], 21.0)
        self.assertAlmostEqual(result["diameter_px"], 22.360679, delta=0.001)
        self.assertEqual(result["width_mm"], 5.5)
        self.assertEqual(result["height_cm"], 1.05)

    def test_keeps_pixel_results_and_invalidates_metric_results_without_scale(self):
        result = calculate_measurements((0, 0), (1, 0), None, 0)

        self.assertEqual(result["distance_px"], 1.0)
        self.assertIsNone(result["distance_mm"])
        self.assertIsNone(result["width_px"])


if __name__ == "__main__":
    unittest.main()
