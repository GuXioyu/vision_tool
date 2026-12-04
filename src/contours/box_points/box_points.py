import json
import sys

import cv2


def box_points(box):
    return cv2.boxPoints(box).tolist()


def main():
    request = json.load(sys.stdin)
    points = box_points(request["box"])
    json.dump({"points": points}, sys.stdout)


if __name__ == "__main__":
    main()
