import argparse
import shutil
import zipfile
from pathlib import Path


def package_runtime(stdlib_path, dlls_path, output_path):
    stdlib_path = Path(stdlib_path)
    dlls_path = Path(dlls_path)
    output_path = Path(output_path)
    output_path.mkdir(parents=True, exist_ok=True)

    zip_path = output_path / "python313.zip"
    with zipfile.ZipFile(zip_path, "w", zipfile.ZIP_DEFLATED) as archive:
        for file_path in stdlib_path.rglob("*"):
            if not file_path.is_file():
                continue

            relative_path = file_path.relative_to(stdlib_path)
            if "site-packages" in relative_path.parts:
                continue
            if "__pycache__" in relative_path.parts or file_path.suffix == ".pyc":
                continue

            archive.write(file_path, relative_path.as_posix())

    shutil.copytree(dlls_path, output_path / "DLLs", dirs_exist_ok=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--stdlib", required=True)
    parser.add_argument("--dlls", required=True)
    parser.add_argument("--output", required=True)
    args = parser.parse_args()
    package_runtime(args.stdlib, args.dlls, args.output)


if __name__ == "__main__":
    main()
