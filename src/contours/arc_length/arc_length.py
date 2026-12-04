import json
import sys

import cv2
import numpy as np


def arc_length(curve, closed=False):
    curve = np.asarray(curve, dtype=np.int32).reshape(-1, 1, 2)
    return cv2.arcLength(curve, closed=closed)


def main():
    request = json.load(sys.stdin)
    length = arc_length(request["curve"], request["closed"])
    json.dump({"length": length}, sys.stdout)


if __name__ == "__main__":
    main()
