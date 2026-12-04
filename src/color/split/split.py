import base64
import json
import sys

import cv2
import numpy as np


def split_channels(image):
    return cv2.split(image)


def main():
    request = json.load(sys.stdin)
    image_bytes = base64.b64decode(request["image"])
    image = cv2.imdecode(np.frombuffer(image_bytes, dtype=np.uint8), cv2.IMREAD_UNCHANGED)
    blue, green, red = split_channels(image)
    channels = []
    for channel in (blue, green, red):
        encoded, image_bytes = cv2.imencode(".png", channel)
        if not encoded:
            raise ValueError("could not encode split channel")
        channels.append(base64.b64encode(image_bytes).decode("ascii"))
    json.dump({"channels": channels}, sys.stdout)


if __name__ == "__main__":
    main()
