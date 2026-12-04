import base64
import json
import sys
import traceback

import cv2
import numpy as np


def evaluate(request):
    namespace = {"cv2": cv2, "np": np}
    output_names = set()
    for output in request["outputs"]:
        if output["name"] in output_names:
            raise ValueError(f"Duplicate output name: {output['name']}")
        output_names.add(output["name"])

    for name, value in request["inputs"].items():
        if isinstance(value, dict) and "__vision_image_png__" in value:
            image_bytes = np.frombuffer(
                base64.b64decode(value["__vision_image_png__"]), dtype=np.uint8
            )
            image = cv2.imdecode(image_bytes, cv2.IMREAD_UNCHANGED)
            namespace[name] = image
            namespace[f"{name}_cv"] = image
        elif isinstance(value, dict) and "__vision_float32_le__" in value:
            raw = base64.b64decode(value["__vision_float32_le__"])
            namespace[name] = np.frombuffer(raw, dtype="<f4").reshape(value["shape"]).copy()
        else:
            namespace[name] = value
    exec(request["code"], namespace)

    result = {}
    for output in request["outputs"]:
        name = output["name"]
        value = namespace[name]
        output_type = output["type"]

        if output_type == "bool":
            value = bool(value)
        elif output_type == "int":
            value = int(value)
        elif output_type == "float":
            value = float(value)
        elif output_type == "str":
            value = str(value)
        elif output_type == "list":
            value = np.asarray(value).tolist()
        else:
            raise ValueError(f"Unsupported output type: {output_type}")

        result[name] = value

    return result


if __name__ == "__main__":
    try:
        print(json.dumps(evaluate(json.load(sys.stdin)), ensure_ascii=False))
    except Exception as error:
        traceback.print_exc(file=sys.stderr)
        sys.exit(1)
