import cv2
import numpy as np


def calculate_measurements(point_a, point_b, contour_points, mm_per_pixel):
    point_a = np.asarray(point_a, dtype=np.float64)
    point_b = np.asarray(point_b, dtype=np.float64)

    if point_a.shape != (2,) or point_b.shape != (2,):
        raise ValueError("points must contain exactly two coordinates")

    distance_px = float(np.linalg.norm(point_b - point_a))
    measurements_px = {"distance": distance_px}

    if contour_points:
        contour = np.asarray(contour_points, dtype=np.int32).reshape(-1, 1, 2)
        if len(contour) > 0:
            _, _, contour_width, contour_height = cv2.boundingRect(contour)
            _, diameter_radius = cv2.minEnclosingCircle(contour)
            measurements_px["width"] = float(contour_width)
            measurements_px["height"] = float(contour_height)
            measurements_px["diameter"] = float(diameter_radius * 2.0)

    result = {}
    for name in ("distance", "width", "height", "diameter"):
        measurement_px = measurements_px.get(name)
        result[name + "_px"] = measurement_px

        if measurement_px is None or mm_per_pixel <= 0:
            result[name + "_mm"] = None
            result[name + "_cm"] = None
        else:
            measurement_mm = measurement_px * mm_per_pixel
            result[name + "_mm"] = measurement_mm
            result[name + "_cm"] = measurement_mm / 10.0

    return result
