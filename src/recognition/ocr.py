import base64
import json
import sys

import cv2
import numpy as np


def normalize_result(result):
    result = result.get("res", result)
    texts = result["rec_texts"]
    scores = result["rec_scores"]
    polygons = result["rec_polys"]

    if len(texts) != len(scores) or len(texts) != len(polygons):
        raise ValueError("OCR result fields have different lengths")

    return [
        {
            "text": str(text),
            "score": float(score),
            "polygon": np.asarray(polygon).tolist(),
        }
        for text, score, polygon in zip(texts, scores, polygons)
    ]


def main():
    request = json.load(sys.stdin)
    image_bytes = base64.b64decode(request["image"])
    image = cv2.imdecode(np.frombuffer(image_bytes, dtype=np.uint8), cv2.IMREAD_COLOR)
    if image is None:
        raise ValueError("input is not a decodable image")

    from paddleocr import PaddleOCR

    ocr = PaddleOCR(
        use_doc_orientation_classify=False,
        use_doc_unwarping=False,
        use_textline_orientation=False,
    )
    predictions = list(ocr.predict(image))
    if not predictions:
        raise RuntimeError("PaddleOCR returned no result")

    json.dump(normalize_result(predictions[0].json), sys.stdout, ensure_ascii=False)


if __name__ == "__main__":
    try:
        main()
    except Exception as error:
        print(str(error), file=sys.stderr)
        sys.exit(1)
