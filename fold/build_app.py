"""Build an installable Fold .tar from one app's C++ sources and metadata."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile

SDK = Path(__file__).resolve().parent

def build(source, target, output, compiler=None):
    sources = sorted(source.glob("*.cpp")) + sorted((source / "src").glob("*.cpp"))
    if not sources:
        raise ValueError("No application .cpp files")
    props = (source/"app.properties").read_text(encoding="utf-8").splitlines()
    abi = [line[4:] for line in props if line.startswith("abi=")]
    if abi != ["5"]:
        raise ValueError("Expected a single abi=5 in app.properties")
    binary = "main.app.elf" if target == "device" else "main.app.module"
    if target == "device":
        compiler = compiler or shutil.which("xtensa-esp32s3-elf-g++")
        if not compiler:
            raise ValueError("Activate ESP-IDF for ESP32-S3 or pass --compiler")
        flags = ["-shared", "-nostdlib", "-fPIC", "-mlongcalls", "-fno-exceptions", "-fno-rtti",
                 "-fno-threadsafe-statics", "-Wl,-e,app_main", "-Wl,--no-undefined",
                 f"-Wl,-T,{SDK / 'xtensa-sections.ld'}", "-Os"]
    else:
        compiler = compiler or os.environ.get("CXX", "c++")
        flags = ["-bundle" if sys.platform == "darwin" else "-shared", "-fPIC"]
    with tempfile.TemporaryDirectory() as tmp:
        image = Path(tmp) / binary
        subprocess.run([compiler, "-std=c++17", *flags, "-fvisibility=hidden", "-I", SDK/"include",
                        SDK/"src/app_entry.cpp", *sources, "-o", image], check=True)
        output.parent.mkdir(parents=True, exist_ok=True)
        with tarfile.open(output, "w", format=tarfile.USTAR_FORMAT) as archive:
            archive.add(source/"app.properties", "app.properties")
            archive.add(image, binary)
            if (source/"icon.bin").is_file():
                archive.add(source/"icon.bin", "icon.bin")
if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--target", required=True, choices=["desktop", "device"])
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--compiler")
    args = parser.parse_args()
    build(args.source, args.target, args.output, args.compiler)
