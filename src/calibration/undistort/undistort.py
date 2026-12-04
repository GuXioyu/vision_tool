import base64
import json
import sys

import cv2
import numpy as np


def undistort(src, camera_matrix, dist_coeffs, dst=None, new_camera_matrix=None):
    camera_matrix = np.asarray(camera_matrix, dtype=np.float64).reshape(3, 3)
    dist_coeffs = np.asarray(dist_coeffs, dtype=np.float64)
    if new_camera_matrix is not None:
        new_camera_matrix = np.asarray(new_camera_matrix, dtype=np.float64).reshape(3, 3)

    return cv2.undistort(
        src,
        camera_matrix,
        dist_coeffs,
        dst=dst,
        newCameraMatrix=new_camera_matrix,
    )


def undistort_with_map(src, camera_matrix, dist_coeffs, dst=None, new_camera_matrix=None):
    camera_matrix = np.asarray(camera_matrix, dtype=np.float64).reshape(3, 3)
    dist_coeffs = np.asarray(dist_coeffs, dtype=np.float64)
    if new_camera_matrix is None:
        new_camera_matrix = camera_matrix
    else:
        new_camera_matrix = np.asarray(new_camera_matrix, dtype=np.float64).reshape(3, 3)

    height, width = src.shape[:2]
    map1, map2 = cv2.initUndistortRectifyMap(
        camera_matrix, dist_coeffs, None, new_camera_matrix, (width, height), cv2.CV_16SC2
    )
    return cv2.remap(src, map1, map2, cv2.INTER_LINEAR, dst=dst)


def decode_image(encoded_image):
    image_bytes = base64.b64decode(encoded_image)
    return cv2.imdecode(np.frombuffer(image_bytes, dtype=np.uint8), cv2.IMREAD_UNCHANGED)


def main():
    request = json.load(sys.stdin)
    src = decode_image(request["src"])
    dst = decode_image(request["dst"]) if "dst" in request else None
    new_camera_matrix = request.get("new_camera_matrix")
    method = undistort_with_map if request.get("use_remap", False) else undistort
    result = method(
        src,
        request["camera_matrix"],
        request["dist_coeffs"],
        dst=dst,
        new_camera_matrix=new_camera_matrix,
    )
    encoded, encoded_image = cv2.imencode(".png", result)
    if not encoded:
        raise ValueError("could not encode undistorted image")

    json.dump(
        {
            "image": base64.b64encode(encoded_image).decode("ascii"),
            "shape": list(result.shape),
            "dtype": str(result.dtype),
            "channels": 1 if result.ndim == 2 else result.shape[2],
        },
        sys.stdout,
    )


if __name__ == "__main__":
    try:
        main()
    except Exception as error:
        print(str(error), file=sys.stderr)
        sys.exit(1)
