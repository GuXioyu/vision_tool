import base64
import json
import sys

import cv2
import numpy as np


def numeric_array(value, name):
    array = np.asarray(value, dtype=np.float64)
    if not np.isfinite(array).all():
        raise ValueError(f"{name} must contain finite numbers")
    return array


def point_array(value, dimensions, name):
    points = numeric_array(value, name)
    if points.ndim == 3 and points.shape[1] == 1:
        points = points[:, 0, :]
    if points.ndim != 2 or points.shape[1] != dimensions or len(points) == 0:
        raise ValueError(f"{name} must contain rows of {dimensions} coordinates")
    return np.ascontiguousarray(points)


def vector(value, name):
    array = numeric_array(value, name)
    if array.shape not in ((3,), (1, 3), (3, 1)):
        raise ValueError(f"{name} must be a three-element vector")
    return array.reshape(3, 1)


def camera_parameters(request):
    matrix = numeric_array(request["camera_matrix"], "cameraMatrix")
    if matrix.shape == (9,):
        matrix = matrix.reshape(3, 3)
    if matrix.shape != (3, 3):
        raise ValueError("cameraMatrix must be a 3x3 matrix")

    coefficients = request.get("dist_coeffs")
    if coefficients is not None:
        coefficients = numeric_array(coefficients, "distCoeffs")
        if coefficients.ndim == 2 and 1 in coefficients.shape:
            coefficients = coefficients.reshape(-1)
        if coefficients.ndim != 1 or coefficients.size not in (4, 5, 8, 12, 14):
            raise ValueError("distCoeffs must contain 4, 5, 8, 12 or 14 values")
    return matrix, coefficients


def solve_pose(request, matrix, coefficients):
    object_points = point_array(request["object_points"], 3, "objectPoints")
    image_points = point_array(request["image_points"], 2, "imagePoints")
    if len(object_points) != len(image_points) or len(object_points) < 4:
        raise ValueError("objectPoints and imagePoints must contain at least four matching pairs")

    method = request.get("method", "iterative")
    flags = cv2.SOLVEPNP_EPNP if method == "epnp" else cv2.SOLVEPNP_ITERATIVE
    if request["operation"] == "solve_pnp":
        ok, rvec, tvec = cv2.solvePnP(object_points, image_points, matrix, coefficients, flags=flags)
        inliers = None
    else:
        ok, rvec, tvec, inliers = cv2.solvePnPRansac(
            object_points, image_points, matrix, coefficients,
            iterationsCount=request["iterations"], reprojectionError=request["reprojection_error"],
            confidence=request["confidence"], flags=flags,
        )

    result = {"retval": bool(ok)}
    if ok:
        result["rvec"] = rvec.reshape(3).tolist()
        result["tvec"] = tvec.reshape(3).tolist()
        if inliers is not None:
            result["inliers"] = inliers.reshape(-1).tolist()
    return result


def execute(request):
    operation = request["operation"]
    if operation == "rodrigues":
        src = numeric_array(request["src"], "src")
        if src.shape != (3, 3):
            src = vector(src, "src")
        rotation, jacobian = cv2.Rodrigues(src)
        if rotation.shape == (3, 1):
            rotation = rotation.reshape(3)
        return {"dst": rotation.tolist(), "jacobian": jacobian.tolist()}

    matrix, coefficients = camera_parameters(request)
    if operation in ("solve_pnp", "solve_pnp_ransac"):
        return solve_pose(request, matrix, coefficients)

    rvec = vector(request["rvec"], "rvec")
    tvec = vector(request["tvec"], "tvec")
    if operation == "project_points":
        object_points = point_array(request["object_points"], 3, "objectPoints")
        projected, jacobian = cv2.projectPoints(object_points, rvec, tvec, matrix, coefficients)
        return {"image_points": projected.reshape(-1, 2).tolist(), "jacobian": jacobian.tolist()}

    if operation == "draw_frame_axes":
        png = np.frombuffer(base64.b64decode(request["image"], validate=True), dtype=np.uint8)
        image = cv2.imdecode(png, cv2.IMREAD_COLOR)
        if image is None:
            raise ValueError("could not decode the input image")
        result = cv2.drawFrameAxes(
            image, matrix, coefficients, rvec, tvec, request["length"], request["thickness"],
        )
        ok, encoded = cv2.imencode(".png", result)
        if not ok:
            raise ValueError("could not encode the axes image")
        return {"image": base64.b64encode(encoded).decode("ascii")}

    raise ValueError("unsupported pose operation")


if __name__ == "__main__":
    try:
        request = json.load(sys.stdin.buffer)
        result = execute(request)
        print(json.dumps(result, allow_nan=False))
    except (ValueError, TypeError, KeyError, cv2.error) as error:
        print(error, file=sys.stderr)
        sys.exit(1)
