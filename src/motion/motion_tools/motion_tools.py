import base64
import json
import sys

import cv2
import numpy as np


class MotionWorker:
    def __init__(self):
        self.background_model = None
        self.background_config = None

    def apply_mog2(self, request):
        image = decode_image(request["image"], cv2.IMREAD_COLOR)
        config = (request["history"], request["variance"], request["detect_shadows"], image.shape)
        if request["reset"] or config != self.background_config:
            self.background_model = cv2.createBackgroundSubtractorMOG2(config[0], config[1], config[2])
            self.background_config = config
        mask = self.background_model.apply(image, learningRate=request["learning_rate"])
        return {"image": encode_image(mask)}

    def process(self, request):
        operation = request["operation"]
        if operation == "mog2":
            return self.apply_mog2(request)

        previous = decode_image(request["previous"], cv2.IMREAD_GRAYSCALE)
        current = decode_image(request["image"], cv2.IMREAD_GRAYSCALE)
        if previous.shape != current.shape:
            raise ValueError("previous and current frames must have the same size")

        if operation == "farneback":
            return dense_flow(previous, current, request["window"])
        if operation == "lk":
            return sparse_flow(previous, current, request["points"], request["window"], request["levels"])
        raise ValueError("unknown motion operation")


def decode_image(encoded, mode):
    data = np.frombuffer(base64.b64decode(encoded), np.uint8)
    image = cv2.imdecode(data, mode)
    if image is None:
        raise ValueError("could not decode frame")
    return image


def encode_image(image):
    ok, encoded = cv2.imencode(".png", image)
    if not ok:
        raise ValueError("could not encode image")
    return base64.b64encode(encoded).decode("ascii")


def dense_flow(previous, current, window):
    flow = cv2.calcOpticalFlowFarneback(previous, current, None, 0.5, 3, window, 3, 5, 1.2, 0)
    flow = flow.astype("<f4", copy=False)
    if not np.isfinite(flow).all():
        raise ValueError("flow contains non-finite values")
    response = {
        "__vision_float32_le__": base64.b64encode(flow.tobytes()).decode("ascii"),
        "shape": flow.shape,
    }

    # Hue shows direction; brightness saturates at 10 pixels per frame.
    magnitude, angle = cv2.cartToPolar(flow[..., 0], flow[..., 1], angleInDegrees=True)
    hsv = np.empty((*previous.shape, 3), dtype=np.uint8)
    hsv[..., 0] = angle / 2 % 180
    hsv[..., 1] = 255
    hsv[..., 2] = np.clip(magnitude * 25.5, 0, 255)
    preview = cv2.cvtColor(hsv, cv2.COLOR_HSV2BGR)
    return {"image": encode_image(preview), "response": response}


def sparse_flow(previous, current, points, window, levels):
    if not points:
        return {"points": [], "status": [], "errors": []}
    previous_points = np.asarray(points, dtype=np.float32)
    if previous_points.shape != (len(points), 2) or not np.isfinite(previous_points).all():
        raise ValueError("points must contain finite x, y coordinates")
    next_points, status, errors = cv2.calcOpticalFlowPyrLK(
        previous, current, previous_points.reshape(-1, 1, 2), None, winSize=(window, window), maxLevel=levels
    )
    point_list = []
    status_list = []
    error_list = []
    for index in range(len(points)):
        is_valid = status[index, 0] == 1
        if is_valid:
            point = next_points[index, 0]
            error = errors[index, 0]
            is_valid = np.isfinite(point).all() and np.isfinite(error)
        if is_valid:
            point_list.append(point.tolist())
            status_list.append(1)
            error_list.append(float(error))
        else:
            # OpenCV does not define the error for failed tracks; preserve the source index.
            point_list.append(None)
            status_list.append(0)
            error_list.append(None)
    return {"points": point_list, "status": status_list, "errors": error_list}


def main():
    worker = MotionWorker()
    for line in sys.stdin.buffer:
        try:
            result = worker.process(json.loads(line))
            response = json.dumps(result, allow_nan=False)
        except (KeyError, ValueError, cv2.error) as error:
            response = json.dumps({"error": str(error)})
        print(response, flush=True)


if __name__ == "__main__":
    main()
