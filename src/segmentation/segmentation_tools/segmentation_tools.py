import base64
import json
import sys

import cv2
import numpy as np


def decode_image(encoded, mode):
    image = cv2.imdecode(np.frombuffer(base64.b64decode(encoded), np.uint8), mode)
    if image is None:
        raise ValueError("could not decode image")
    return image


def encode_image(image):
    ok, png = cv2.imencode(".png", image)
    if not ok:
        raise ValueError("could not encode result image")
    return base64.b64encode(png.tobytes()).decode("ascii")


def encode_labels(labels):
    return {
        "shape": labels.shape,
        "int32_le": base64.b64encode(labels.astype("<i4", copy=False).tobytes()).decode("ascii"),
    }


def color_labels(labels):
    # Zero is unassigned/background and negative labels mark watershed boundaries.
    view = np.zeros((*labels.shape, 3), np.uint8)
    present = labels > 0
    region = labels[present].astype(np.int64)
    view[present] = np.column_stack(
        (64 + region * 71 % 192, 64 + region * 139 % 192, 64 + region * 97 % 192)
    )
    view[labels < 0] = (255, 255, 255)
    return encode_image(view)


def connected_components(request):
    mask = decode_image(request["image"], cv2.IMREAD_UNCHANGED)
    if mask.ndim == 3:
        gray = cv2.cvtColor(mask, cv2.COLOR_BGRA2GRAY if mask.shape[2] == 4 else cv2.COLOR_BGR2GRAY)
        if gray.dtype != np.uint8:
            gray = cv2.normalize(gray, None, 0, 255, cv2.NORM_MINMAX).astype(np.uint8)
        _, mask = cv2.threshold(gray, 0, 255, cv2.THRESH_BINARY | cv2.THRESH_OTSU)
    if mask.dtype != np.uint8 or mask.ndim != 2:
        raise ValueError("connected components needs an 8-bit single-channel mask")
    count, labels, stats, centers = cv2.connectedComponentsWithStats(
        mask, connectivity=request["connectivity"]
    )
    return {
        "preview": color_labels(labels),
        "labels": encode_labels(labels),
        "count": count,
        "stats": stats.tolist(),
        "centroids": [[float(x), float(y)] if np.isfinite([x, y]).all() else [None, None]
                      for x, y in centers],
    }


def grab_cut(image, request):
    x, y, width, height = request["rect"]
    rows, cols = image.shape[:2]
    if width == 0:
        width = cols - x - 1
    if height == 0:
        height = rows - y - 1
    if (x < 0 or y < 0 or width <= 0 or height <= 0
            or x + width > cols or y + height > rows):
        raise ValueError("GrabCut rectangle must lie inside the image")
    if width * height == rows * cols:
        raise ValueError("GrabCut rectangle must leave some pixels outside")
    labels, _, _ = cv2.grabCut(
        image, np.zeros((rows, cols), np.uint8), (x, y, width, height),
        np.zeros((1, 65), np.float64), np.zeros((1, 65), np.float64),
        request["iterations"], cv2.GC_INIT_WITH_RECT,
    )
    foreground = (labels == cv2.GC_FGD) | (labels == cv2.GC_PR_FGD)
    mask = foreground.astype(np.uint8) * 255
    return {
        "preview": encode_image(cv2.bitwise_and(image, image, mask=mask)),
        "labels_png": encode_image(labels),
        "mask": encode_image(mask),
    }


def watershed(image, request):
    if "marker_image" in request:
        markers = decode_image(request["marker_image"], cv2.IMREAD_UNCHANGED)
        if markers.dtype not in (np.uint8, np.uint16) or markers.ndim != 2:
            raise ValueError("the marker image must be 8-bit or 16-bit grayscale")
        markers = markers.astype(np.int32)
    else:
        payload = request["markers"]
        markers = np.frombuffer(base64.b64decode(payload["int32_le"]), "<i4")
        markers = markers.reshape(payload["shape"]).astype(np.int32, copy=True)
    if markers.shape != image.shape[:2]:
        raise ValueError("markers must have the same width and height as the image")
    if not (markers[1:-1, 1:-1] > 0).any():
        raise ValueError("watershed needs at least one positive seed off the outer border")
    labels = cv2.watershed(image, markers)
    return {"preview": color_labels(labels), "labels": encode_labels(labels)}


def main():
    request = json.load(sys.stdin.buffer)
    operation = request["operation"]
    if operation == "components":
        result = connected_components(request)
    else:
        image = decode_image(request["image"], cv2.IMREAD_COLOR)
        if operation == "grabcut":
            result = grab_cut(image, request)
        elif operation == "watershed":
            result = watershed(image, request)
        else:
            raise ValueError("unsupported segmentation operation")
    json.dump(result, sys.stdout, allow_nan=False)


if __name__ == "__main__":
    try:
        main()
    except (ValueError, cv2.error) as error:
        print(error, file=sys.stderr)
        sys.exit(1)
