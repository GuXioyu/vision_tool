import base64
import json
import sys

import cv2
import numpy as np


def good_features_to_track(image, max_corners, quality_level, min_distance, mask=None):
    corners = cv2.goodFeaturesToTrack(
        image,
        max_corners,
        quality_level,
        min_distance,
        mask=mask,
    )
    if corners is None:
        return []
    return corners.reshape(-1, 2).tolist()


def decode_image(encoded_image):
    image_bytes = base64.b64decode(encoded_image)
    return cv2.imdecode(np.frombuffer(image_bytes, dtype=np.uint8), cv2.IMREAD_UNCHANGED)


def main():
    request = json.load(sys.stdin)
    image = decode_image(request["image"])
    if image is not None and image.ndim == 3:
        image = cv2.cvtColor(image, cv2.COLOR_BGRA2GRAY if image.shape[2] == 4 else cv2.COLOR_BGR2GRAY)
    if image is not None and image.dtype not in (np.uint8, np.float32):
        image = cv2.normalize(image, None, 0, 255, cv2.NORM_MINMAX).astype(np.uint8)
    mask = decode_image(request["mask"]) if request.get("mask") else None
    if mask is not None and mask.ndim == 3:
        mask = cv2.cvtColor(mask, cv2.COLOR_BGRA2GRAY if mask.shape[2] == 4 else cv2.COLOR_BGR2GRAY)
    if mask is not None and mask.dtype != np.uint8:
        mask = (mask > 0).astype(np.uint8) * 255
    corners = good_features_to_track(
        image,
        request["max_corners"],
        request["quality_level"],
        request["min_distance"],
        mask,
    )
    json.dump({"corners": corners}, sys.stdout)


if __name__ == "__main__":
    try:
        main()
    except Exception as error:
        print(str(error), file=sys.stderr)
        sys.exit(1)
