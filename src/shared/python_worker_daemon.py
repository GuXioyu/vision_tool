import base64
import io
import json
import os
import sys
import time

# 启动即预热高频视觉科学计算库，消除每次调用的进程与导入开销
import cv2  # noqa: F401
import numpy as np  # noqa: F401


_CODE_CACHE = {}


def _load_compiled(script_path):
    mtime = os.path.getmtime(script_path)
    cached = _CODE_CACHE.get(script_path)
    if cached is not None and cached[0] == mtime:
        return cached[1]
    with open(script_path, "rb") as f:
        source = f.read()
    code = compile(source, script_path, "exec")
    _CODE_CACHE[script_path] = (mtime, code)
    return code


def _run_job(script_path, stdin_bytes):
    code = _load_compiled(script_path)
    in_buf = io.BytesIO(stdin_bytes)
    out_buf = io.BytesIO()
    err_buf = io.BytesIO()

    old_stdin = sys.stdin
    old_stdout = sys.stdout
    old_stderr = sys.stderr
    old_argv = sys.argv[:]
    old_path = sys.path[:]

    script_dir = os.path.dirname(os.path.abspath(script_path))
    if not sys.path or sys.path[0] != script_dir:
        sys.path.insert(0, script_dir)
    sys.argv = [script_path]
    sys.stdin = io.TextIOWrapper(in_buf, encoding="utf-8")
    sys.stdout = io.TextIOWrapper(out_buf, encoding="utf-8", write_through=True)
    sys.stderr = io.TextIOWrapper(err_buf, encoding="utf-8", write_through=True)

    exit_code = 0
    t0 = time.perf_counter()
    try:
        ns = {
            "__name__": "__main__",
            "__file__": script_path,
            "__builtins__": __builtins__,
        }
        exec(code, ns)
    except SystemExit as exc:
        if exc.code is None:
            exit_code = 0
        elif isinstance(exc.code, int):
            exit_code = exc.code
        else:
            exit_code = 1
            sys.stderr.write(f"{exc.code}\n")
    except BaseException as exc:  # noqa: BLE001
        exit_code = 1
        sys.stderr.write(f"{exc}\n")
    finally:
        elapsed_ms = (time.perf_counter() - t0) * 1000.0
        try:
            sys.stdout.flush()
        except Exception:  # noqa: BLE001
            pass
        try:
            sys.stderr.flush()
        except Exception:  # noqa: BLE001
            pass
        out_bytes = out_buf.getvalue()
        err_bytes = err_buf.getvalue()
        sys.stdin = old_stdin
        sys.stdout = old_stdout
        sys.stderr = old_stderr
        sys.argv = old_argv
        sys.path[:] = old_path

    return exit_code, out_bytes, err_bytes, round(elapsed_ms, 2)


def main():
    real_in = sys.stdin.buffer
    real_out = sys.stdout.buffer

    while True:
        line = real_in.readline()
        if not line:
            break
        line = line.strip()
        if not line:
            continue
        req_id = 0
        try:
            req = json.loads(line.decode("utf-8"))
            req_id = req.get("id", 0)
            script_path = req["script"]
            stdin_bytes = base64.b64decode(req.get("stdin_b64", ""))
            if not os.path.isfile(script_path):
                resp = {
                    "id": req_id,
                    "exitCode": 1,
                    "stdout_b64": "",
                    "stderr_b64": base64.b64encode(
                        f"找不到脚本: {script_path}".encode("utf-8")
                    ).decode("ascii"),
                    "elapsedMs": 0.0,
                }
            else:
                code, out_b, err_b, elapsed_ms = _run_job(script_path, stdin_bytes)
                resp = {
                    "id": req_id,
                    "exitCode": code,
                    "stdout_b64": base64.b64encode(out_b).decode("ascii"),
                    "stderr_b64": base64.b64encode(err_b).decode("ascii"),
                    "elapsedMs": elapsed_ms,
                }
        except BaseException as exc:  # noqa: BLE001
            resp = {
                "id": req_id,
                "exitCode": 1,
                "stdout_b64": "",
                "stderr_b64": base64.b64encode(str(exc).encode("utf-8")).decode("ascii"),
                "elapsedMs": 0.0,
            }

        payload = (json.dumps(resp, separators=(",", ":")) + "\n").encode("utf-8")
        real_out.write(payload)
        real_out.flush()


if __name__ == "__main__":
    main()
