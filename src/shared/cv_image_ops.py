import base64
import json
import sys

import cv2
import numpy as np


def gaussian_blur(image, ksize, sigma_x=0):
    if image is None or image.ndim not in (2, 3):
        raise ValueError("input must be a grayscale or color image")
    if ksize < 1 or ksize % 2 == 0:
        raise ValueError("ksize must be a positive odd number")
    if sigma_x < 0:
        raise ValueError("sigma_x must be non-negative")

    return cv2.GaussianBlur(image, (int(ksize), int(ksize)), float(sigma_x))


def median_blur(image, ksize):
    if image is None or image.ndim not in (2, 3):
        raise ValueError("input must be a grayscale or color image")
    if ksize <= 1 or ksize % 2 == 0:
        raise ValueError("ksize must be an odd number greater than one")

    return cv2.medianBlur(image, int(ksize))


def mean_blur(image, ksize):
    if image is None or image.ndim not in (2, 3):
        raise ValueError("input must be a grayscale or color image")
    if len(ksize) != 2 or ksize[0] < 1 or ksize[1] < 1:
        raise ValueError("ksize must contain two positive integers")

    return cv2.blur(image, (int(ksize[0]), int(ksize[1])))


def bilateral_filter(image, d, sigma_color, sigma_space):
    if image is None or image.ndim not in (2, 3):
        raise ValueError("input must be a grayscale or color image")

    return cv2.bilateralFilter(
        image,
        int(d),
        float(sigma_color),
        float(sigma_space),
    )


def flip_image(image, flip_code):
    if image is None or image.ndim not in (2, 3):
        raise ValueError("input must be a grayscale or color image")
    if flip_code not in (-1, 0, 1):
        raise ValueError("flip_code must be -1, 0, or 1")

    return cv2.flip(image, int(flip_code))


def rotate_image(image, rotation_code):
    if image is None or image.ndim not in (2, 3):
        raise ValueError("input must be a grayscale or color image")
    if rotation_code not in (
        cv2.ROTATE_90_CLOCKWISE,
        cv2.ROTATE_180,
        cv2.ROTATE_90_COUNTERCLOCKWISE,
    ):
        raise ValueError("unsupported rotation code")

    return cv2.rotate(image, int(rotation_code))


def resize_image(image, dsize, dst=None, fx=0, fy=0, interpolation=cv2.INTER_LINEAR):
    if image is None or image.ndim not in (2, 3):
        raise ValueError("input must be a grayscale or color image")
    if len(dsize) != 2:
        raise ValueError("dsize must contain width and height")
    if interpolation not in (
        cv2.INTER_NEAREST,
        cv2.INTER_LINEAR,
        cv2.INTER_CUBIC,
        cv2.INTER_AREA,
        cv2.INTER_LANCZOS4,
        cv2.INTER_LINEAR_EXACT,
        cv2.INTER_NEAREST_EXACT,
    ):
        raise ValueError("unsupported interpolation method")

    output_size = (int(dsize[0]), int(dsize[1]))
    horizontal_scale = float(fx)
    vertical_scale = float(fy)
    if output_size == (0, 0) and (horizontal_scale <= 0 or vertical_scale <= 0):
        raise ValueError("positive fx and fy are required when dsize is zero")

    return cv2.resize(
        image,
        output_size,
        dst=dst,
        fx=horizontal_scale,
        fy=vertical_scale,
        interpolation=interpolation,
    )


def copy_make_border(
    image,
    top,
    bottom,
    left,
    right,
    border_type,
    dst=None,
    value=(0, 0, 0, 0),
    isolated=False,
):
    if image is None or image.ndim not in (2, 3):
        raise ValueError("input must be a grayscale or color image")
    if min(top, bottom, left, right) < 0:
        raise ValueError("border widths must be non-negative")
    if border_type not in (
        cv2.BORDER_CONSTANT,
        cv2.BORDER_REPLICATE,
        cv2.BORDER_REFLECT,
        cv2.BORDER_WRAP,
        cv2.BORDER_REFLECT_101,
    ):
        raise ValueError("unsupported border type")
    if len(value) != 4:
        raise ValueError("value must contain four channel values")

    selected_border_type = int(border_type)
    if isolated:
        selected_border_type |= cv2.BORDER_ISOLATED

    return cv2.copyMakeBorder(
        image,
        int(top),
        int(bottom),
        int(left),
        int(right),
        selected_border_type,
        dst=dst,
        value=tuple(value),
    )


def crop_roi(image, x_start, x_stop, y_start, y_stop):
    if image is None:
        raise ValueError("input is not a decodable image")

    roi = image[y_start:y_stop, x_start:x_stop]
    if roi.size == 0:
        raise ValueError("empty ROI: check the start and stop coordinates")

    return roi


def bitwise_and(src1, src2, dst=None, mask=None):
    if src1 is None or src2 is None:
        raise ValueError("src1 and src2 must be decodable images")
    if src1.ndim not in (2, 3) or src2.ndim not in (2, 3):
        raise ValueError("src1 and src2 must be grayscale or color images")
    if mask is not None and (mask.ndim != 2 or mask.dtype != np.uint8):
        raise ValueError("mask must be a single-channel uint8 image")

    return cv2.bitwise_and(src1, src2, dst=dst, mask=mask)


def erode_image(image, kernel_width, kernel_height, iterations):
    if image is None or image.ndim not in (2, 3):
        raise ValueError("input must be a grayscale or color image")
    if kernel_width < 1 or kernel_height < 1:
        raise ValueError("kernel dimensions must be positive")
    if iterations < 1:
        raise ValueError("iterations must be positive")

    kernel = np.ones((int(kernel_height), int(kernel_width)), dtype=np.uint8)
    return cv2.erode(image, kernel, iterations=int(iterations))


def dilate_image(image, kernel_width, kernel_height, iterations):
    if image is None or image.ndim not in (2, 3):
        raise ValueError("input must be a grayscale or color image")
    if kernel_width < 1 or kernel_height < 1:
        raise ValueError("kernel dimensions must be positive")
    if iterations < 1:
        raise ValueError("iterations must be positive")

    kernel = np.ones((int(kernel_height), int(kernel_width)), dtype=np.uint8)
    return cv2.dilate(image, kernel, iterations=int(iterations))


def morphology_ex(image, operation, kernel_width, kernel_height, iterations, kernel_shape="rect"):
    if image is None or image.ndim not in (2, 3):
        raise ValueError("input must be a grayscale or color image")
    if kernel_width < 1 or kernel_height < 1:
        raise ValueError("kernel dimensions must be positive")
    if iterations < 1:
        raise ValueError("iterations must be positive")

    if operation == "open":
        operation_code = cv2.MORPH_OPEN
    elif operation == "close":
        operation_code = cv2.MORPH_CLOSE
    elif operation == "gradient":
        operation_code = cv2.MORPH_GRADIENT
    elif operation == "tophat":
        operation_code = cv2.MORPH_TOPHAT
    elif operation == "blackhat":
        operation_code = cv2.MORPH_BLACKHAT
    else:
        raise ValueError("unsupported morphology operation")

    shapes = {
        "rect": cv2.MORPH_RECT,
        "cross": cv2.MORPH_CROSS,
        "ellipse": cv2.MORPH_ELLIPSE,
    }
    if kernel_shape not in shapes:
        raise ValueError("unsupported structuring element shape")
    kernel = cv2.getStructuringElement(shapes[kernel_shape], (int(kernel_width), int(kernel_height)))
    return cv2.morphologyEx(image, operation_code, kernel, iterations=int(iterations))


def canny_edges(image, threshold1, threshold2, aperture_size=3, l2_gradient=False):
    if image is None:
        raise ValueError("input is not a decodable image")

    if image.ndim == 3:
        if image.shape[2] == 3:
            image = cv2.cvtColor(image, cv2.COLOR_BGR2GRAY)
        elif image.shape[2] == 4:
            image = cv2.cvtColor(image, cv2.COLOR_BGRA2GRAY)
        else:
            raise ValueError("input must have one, three, or four channels")
    elif image.ndim != 2:
        raise ValueError("input must have one, three, or four channels")

    if image.dtype != np.uint8:
        image = cv2.normalize(image, None, 0, 255, cv2.NORM_MINMAX).astype(np.uint8)

    if aperture_size not in (3, 5, 7):
        raise ValueError("aperture_size must be 3, 5, or 7")

    return cv2.Canny(
        image,
        float(threshold1),
        float(threshold2),
        apertureSize=aperture_size,
        L2gradient=bool(l2_gradient),
    )


def main():
    request = json.load(sys.stdin)
    operation = request.get("operation", "canny_edges")
    image = None
    if operation != "bitwise_and":
        image_bytes = base64.b64decode(request["image"])
        image = cv2.imdecode(np.frombuffer(image_bytes, dtype=np.uint8), cv2.IMREAD_UNCHANGED)

    if operation == "gaussian_blur":
        result = gaussian_blur(image, request["ksize"], request["sigma_x"])
    elif operation == "median_blur":
        result = median_blur(image, request["ksize"])
    elif operation == "mean_blur":
        result = mean_blur(image, request["ksize"])
    elif operation == "bilateral_filter":
        result = bilateral_filter(
            image,
            request["d"],
            request["sigma_color"],
            request["sigma_space"],
        )
    elif operation == "flip_image":
        result = flip_image(image, request["flip_code"])
    elif operation == "rotate_image":
        result = rotate_image(image, request["rotation_code"])
    elif operation == "resize_image":
        destination = None
        if request.get("destination_image"):
            destination_bytes = base64.b64decode(request["destination_image"])
            destination = cv2.imdecode(
                np.frombuffer(destination_bytes, dtype=np.uint8),
                cv2.IMREAD_UNCHANGED,
            )
        result = resize_image(
            image,
            request["dsize"],
            destination,
            request["fx"],
            request["fy"],
            request["interpolation"],
        )
    elif operation == "copy_make_border":
        destination = None
        if request.get("destination_image"):
            destination_bytes = base64.b64decode(request["destination_image"])
            destination = cv2.imdecode(
                np.frombuffer(destination_bytes, dtype=np.uint8),
                cv2.IMREAD_UNCHANGED,
            )
        result = copy_make_border(
            image,
            request["top"],
            request["bottom"],
            request["left"],
            request["right"],
            request["border_type"],
            destination,
            request["value"],
            request["isolated"],
        )
    elif operation == "crop_roi":
        result = crop_roi(
            image, request["x_start"], request["x_stop"], request["y_start"], request["y_stop"]
        )
    elif operation == "bitwise_and":
        images = {}
        for image_name in ("src1", "src2", "destination_image", "mask_image"):
            encoded_image = request.get(image_name)
            if encoded_image:
                image_bytes = base64.b64decode(encoded_image)
                images[image_name] = cv2.imdecode(
                    np.frombuffer(image_bytes, dtype=np.uint8),
                    cv2.IMREAD_UNCHANGED,
                )
        result = bitwise_and(
            images.get("src1"),
            images.get("src2"),
            dst=images.get("destination_image"),
            mask=images.get("mask_image"),
        )
    elif operation == "erode":
        result = erode_image(
            image,
            request["kernel_width"],
            request["kernel_height"],
            request["iterations"],
        )
    elif operation == "dilate":
        result = dilate_image(
            image,
            request["kernel_width"],
            request["kernel_height"],
            request["iterations"],
        )
    elif operation == "morphology_ex":
        result = morphology_ex(
            image,
            request["morphology"],
            request["kernel_width"],
            request["kernel_height"],
            request["iterations"],
            request.get("kernel_shape", "rect"),
        )
    elif operation == "canny_edges":
        result = canny_edges(
            image,
            request["threshold1"],
            request["threshold2"],
            request["aperture_size"],
            request["l2_gradient"],
        )
    else:
        raise ValueError("unsupported image operation")

    result_image = result
    encoded, encoded_image = cv2.imencode(".png", result_image)
    if not encoded:
        raise ValueError("could not encode image operation output")

    json.dump(
        {
            "image": base64.b64encode(encoded_image).decode("ascii"),
            "shape": list(result_image.shape),
            "dtype": str(result_image.dtype),
            "channels": 1 if result_image.ndim == 2 else result_image.shape[2],
        },
        sys.stdout,
    )


if __name__ == "__main__":
    try:
        main()
    except Exception as error:
        print(str(error), file=sys.stderr)
        sys.exit(1)
