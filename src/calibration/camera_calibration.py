import json
import math
import sys

import cv2
import numpy as np


def calibrate_camera(image_paths, columns, rows, square_size, unit):
    if columns < 2 or rows < 2:
        raise ValueError("棋盘格内角点行列数必须至少为 2")
    if not math.isfinite(square_size) or square_size <= 0:
        raise ValueError("棋盘格边长必须是大于 0 的有限数值")
    if unit not in ("mm", "cm", "m"):
        raise ValueError("长度单位必须是 mm、cm 或 m")
    if len(image_paths) < 3:
        raise ValueError("至少选择 3 张棋盘格图片")

    object_points = np.zeros((rows * columns, 3), dtype=np.float32)
    object_points[:, :2] = (
        np.mgrid[0:columns, 0:rows].T.reshape(-1, 2) * square_size
    )

    calibration_points = []
    image_points = []
    image_size = None
    pattern_size = (columns, rows)
    criteria = (
        cv2.TERM_CRITERIA_EPS + cv2.TERM_CRITERIA_MAX_ITER,
        30,
        0.001,
    )

    for image_path in image_paths:
        image = cv2.imread(image_path, cv2.IMREAD_COLOR)
        if image is None:
            raise ValueError(f"无法读取图片：{image_path}")

        current_size = (image.shape[1], image.shape[0])
        if image_size is None:
            image_size = current_size
        elif current_size != image_size:
            raise ValueError("所选图片尺寸不一致")

        gray = cv2.cvtColor(image, cv2.COLOR_BGR2GRAY)
        found, corners = cv2.findChessboardCorners(
            gray,
            pattern_size,
            cv2.CALIB_CB_ADAPTIVE_THRESH | cv2.CALIB_CB_NORMALIZE_IMAGE,
        )
        if not found:
            continue

        refined_corners = cv2.cornerSubPix(
            gray,
            corners,
            (11, 11),
            (-1, -1),
            criteria,
        )
        calibration_points.append(object_points.copy())
        image_points.append(refined_corners)

    if len(calibration_points) < 3:
        raise ValueError(
            f"至少需要 3 张检测到棋盘格的图片，当前有效数量为 {len(calibration_points)}"
        )

    reprojection_error, camera_matrix, distortion_coefficients, _, _ = (
        cv2.calibrateCamera(
            calibration_points,
            image_points,
            image_size,
            None,
            None,
        )
    )
    if (
        not math.isfinite(reprojection_error)
        or not np.isfinite(camera_matrix).all()
        or not np.isfinite(distortion_coefficients).all()
    ):
        raise ValueError("标定结果包含无效数值")

    return {
        "camera_matrix": camera_matrix.tolist(),
        "distortion_coefficients": distortion_coefficients.reshape(-1).tolist(),
        "reprojection_error": float(reprojection_error),
        "image_size": list(image_size),
        "image_count": len(calibration_points),
        "square_size": square_size,
        "unit": unit,
    }


def main():
    request = json.loads(sys.stdin.buffer.read().decode("utf-8"))
    result = calibrate_camera(
        request["image_paths"],
        int(request["columns"]),
        int(request["rows"]),
        float(request["square_size"]),
        request["unit"],
    )
    json.dump(result, sys.stdout, allow_nan=False)


if __name__ == "__main__":
    try:
        main()
    except Exception as error:
        print(str(error), file=sys.stderr)
        sys.exit(1)
