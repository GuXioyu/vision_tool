import base64
import json
import sys

import cv2
import numpy as np


THRESHOLD_TYPES = {
    "binary": cv2.THRESH_BINARY,
    "binary_inverse": cv2.THRESH_BINARY_INV,
    "truncate": cv2.THRESH_TRUNC,
    "to_zero": cv2.THRESH_TOZERO,
    "to_zero_inverse": cv2.THRESH_TOZERO_INV,
}


def _decode_threshold_type(threshold_type):
    try:
        return THRESHOLD_TYPES[threshold_type]
    except KeyError as error:
        raise ValueError("unsupported threshold type") from error


def global_threshold(
    image,
    threshold,
    max_value,
    threshold_type,
    automatic_method="none",
):
    if image is None or image.ndim not in (2, 3):
        raise ValueError("input must be a grayscale or color image")

    threshold_flag = _decode_threshold_type(threshold_type)
    if automatic_method == "otsu":
        threshold_flag |= cv2.THRESH_OTSU
    elif automatic_method == "triangle":
        threshold_flag |= cv2.THRESH_TRIANGLE
    elif automatic_method != "none":
        raise ValueError("unsupported automatic threshold method")

    if automatic_method != "none" and image.ndim == 3:
        if image.shape[2] == 3:
            image = cv2.cvtColor(image, cv2.COLOR_BGR2GRAY)
        elif image.shape[2] == 4:
            image = cv2.cvtColor(image, cv2.COLOR_BGRA2GRAY)
        else:
            raise ValueError("input must have one, three, or four channels")

    _, result = cv2.threshold(
        image,
        float(threshold),
        float(max_value),
        threshold_flag,
    )
    return result


def adaptive_threshold(
    image,
    max_value,
    adaptive_method,
    threshold_type,
    block_size,
    c,
):
    if image is None:
        raise ValueError("input is not a decodable image")
    if image.ndim == 3 and image.shape[2] == 3:
        gray = cv2.cvtColor(image, cv2.COLOR_BGR2GRAY)
    elif image.ndim == 3 and image.shape[2] == 4:
        gray = cv2.cvtColor(image, cv2.COLOR_BGRA2GRAY)
    elif image.ndim == 2:
        gray = image
    else:
        raise ValueError("input must have one, three, or four channels")
    if gray.dtype != np.uint8:
        raise ValueError("adaptive threshold requires an 8-bit image")
    if block_size <= 1 or block_size % 2 == 0:
        raise ValueError("block size must be odd and greater than 1")
    if adaptive_method == "mean":
        method = cv2.ADAPTIVE_THRESH_MEAN_C
    elif adaptive_method == "gaussian":
        method = cv2.ADAPTIVE_THRESH_GAUSSIAN_C
    else:
        raise ValueError("unsupported adaptive threshold method")
    if threshold_type == "binary":
        threshold_flag = cv2.THRESH_BINARY
    elif threshold_type == "binary_inverse":
        threshold_flag = cv2.THRESH_BINARY_INV
    else:
        raise ValueError("adaptive threshold supports binary or inverse binary")

    return cv2.adaptiveThreshold(
        gray,
        float(max_value),
        method,
        threshold_flag,
        int(block_size),
        float(c),
    )


def main():
    request = json.load(sys.stdin)
    image_bytes = base64.b64decode(request["image"])
    image = cv2.imdecode(np.frombuffer(image_bytes, dtype=np.uint8), cv2.IMREAD_UNCHANGED)

    if request["mode"] == "global":
        result = global_threshold(
            image,
            request["threshold"],
            request["max_value"],
            request["threshold_type"],
            request["automatic_method"],
        )
    elif request["mode"] == "adaptive":
        result = adaptive_threshold(
            image,
            request["max_value"],
            request["adaptive_method"],
            request["threshold_type"],
            request["block_size"],
            request["c"],
        )
    else:
        raise ValueError("unsupported threshold mode")

    encoded, result_bytes = cv2.imencode(".png", result)
    if not encoded:
        raise ValueError("could not encode threshold output")

    json.dump(
        {
            "image": base64.b64encode(result_bytes).decode("ascii"),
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
