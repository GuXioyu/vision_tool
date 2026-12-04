import base64
import json
import math
import sys

import cv2
import numpy as np


def decode_image(encoded, flags=cv2.IMREAD_COLOR):
    image_bytes = base64.b64decode(encoded)
    image = cv2.imdecode(np.frombuffer(image_bytes, dtype=np.uint8), flags)
    if image is None:
        raise ValueError("input is not a decodable image")
    return image


def encode_image(image):
    encoded, png = cv2.imencode(".png", image)
    if not encoded:
        raise ValueError("could not encode locator image")
    return base64.b64encode(png).decode("ascii")


def rectify_match(image, corners, size):
    source = np.asarray(corners, dtype=np.float32)
    if source.shape != (4, 2) or not np.isfinite(source).all():
        return None
    if not cv2.isContourConvex(source):
        return None

    width, height = size
    # Locator corners describe the outer edges of the template, not its last pixels.
    destination = np.float32([[0, 0], [width, 0], [width, height], [0, height]])
    matrix = cv2.getPerspectiveTransform(source, destination)
    return cv2.warpPerspective(image, matrix, (width, height))


def template_match(image, template, threshold):
    image_height, image_width = image.shape[:2]
    template_height, template_width = template.shape[:2]
    if (
        template_height > image_height
        or template_width > image_width
        or np.std(template) == 0.0
    ):
        return {"matched": False, "score": 0.0, "corners": None}

    response = cv2.matchTemplate(image, template, cv2.TM_CCOEFF_NORMED)
    _, maximum, _, top_left = cv2.minMaxLoc(response)
    score = float(maximum) if math.isfinite(maximum) else 0.0
    matched = score >= threshold
    x, y = top_left
    corners = [
        [x, y],
        [x + template_width, y],
        [x + template_width, y + template_height],
        [x, y + template_height],
    ]
    return {"matched": matched, "score": score, "corners": corners if matched else None}


def orb_match(image, template, threshold, visualization=None):
    return feature_match(
        image, template, threshold, cv2.ORB_create(), cv2.NORM_HAMMING, visualization
    )


def sift_match(image, template, threshold, visualization=None):
    return feature_match(
        image, template, threshold, cv2.SIFT_create(), cv2.NORM_L2, visualization
    )


def feature_match(image, template, threshold, detector, norm, visualization):
    result = {"matched": False, "score": 0.0, "corners": None}
    image_gray = cv2.cvtColor(image, cv2.COLOR_BGR2GRAY)
    template_gray = cv2.cvtColor(template, cv2.COLOR_BGR2GRAY)
    template_points, template_descriptors = detector.detectAndCompute(template_gray, None)
    image_points, image_descriptors = detector.detectAndCompute(image_gray, None)
    if (
        template_descriptors is None
        or image_descriptors is None
        or len(template_descriptors) < 2
        or len(image_descriptors) < 2
    ):
        return result

    matcher = cv2.BFMatcher(norm)
    pairs = matcher.knnMatch(template_descriptors, image_descriptors, k=2)
    good_matches = [
        pair[0]
        for pair in pairs
        if len(pair) == 2 and pair[0].distance < 0.75 * pair[1].distance
    ]
    if visualization == "filtered":
        preview = cv2.drawMatches(
            template, template_points, image, image_points, good_matches, None,
            flags=cv2.DrawMatchesFlags_NOT_DRAW_SINGLE_POINTS,
        )
    elif visualization == "knn":
        preview = cv2.drawMatchesKnn(
            template, template_points, image, image_points, pairs, None,
            flags=cv2.DrawMatchesFlags_NOT_DRAW_SINGLE_POINTS,
        )
    else:
        preview = None
    if preview is not None:
        result["match_image"] = encode_image(preview)

    if len(good_matches) < 4:
        return result

    source_points = np.float32(
        [template_points[match.queryIdx].pt for match in good_matches]
    ).reshape(-1, 1, 2)
    destination_points = np.float32(
        [image_points[match.trainIdx].pt for match in good_matches]
    ).reshape(-1, 1, 2)
    homography, inlier_mask = cv2.findHomography(
        source_points, destination_points, cv2.RANSAC, 5.0
    )
    if homography is None or inlier_mask is None:
        return result

    score = float(np.count_nonzero(inlier_mask) / len(good_matches))
    result["score"] = score
    template_height, template_width = template.shape[:2]
    template_corners = np.float32(
        [
            [0, 0],
            [template_width, 0],
            [template_width, template_height],
            [0, template_height],
        ]
    ).reshape(-1, 1, 2)
    projected_corners = cv2.perspectiveTransform(template_corners, homography).reshape(-1, 2)
    if not np.isfinite(projected_corners).all():
        return result
    if score >= threshold:
        result["matched"] = True
        result["corners"] = projected_corners.tolist()
    return result


def main():
    request = json.load(sys.stdin)
    image = decode_image(request["image"])
    template = decode_image(request["template"])
    threshold = float(request["threshold"])

    if request["method"] == "template":
        result = template_match(image, template, threshold)
    elif request["method"] == "orb":
        result = orb_match(image, template, threshold, request.get("visualization"))
    elif request["method"] == "sift":
        result = sift_match(image, template, threshold, request.get("visualization"))
    else:
        raise ValueError("unsupported locator method")

    if request.get("rectify", False) and result["matched"]:
        height, width = template.shape[:2]
        source = decode_image(request["image"], cv2.IMREAD_UNCHANGED)
        rectified = rectify_match(source, result["corners"], (width, height))
        if rectified is not None:
            result["rectified_image"] = encode_image(rectified)

    json.dump(result, sys.stdout, allow_nan=False)


if __name__ == "__main__":
    try:
        main()
    except Exception as error:
        print(str(error), file=sys.stderr)
        sys.exit(1)
