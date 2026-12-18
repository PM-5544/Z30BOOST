"""Build the C30 research image locally. Never copies files to a camera."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parent


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--control", action="store_true",
                        help="also generate the v10.1 overexposure control for offline replay")
    parser.add_argument("--version", choices=["v10.2", "v11.0", "v11.1", "v11.2"], default="v10.2")
    args = parser.parse_args()
    if args.control and args.version != "v10.2":
        parser.error("--control applies only to v10.2")
    if not __debug__:
        parser.error("Python assertions must be enabled")
    for key in ("Z30_WL", "Z30_EG", "Z30_RESIDENT"):
        if not os.environ.get(key) or not Path(os.environ[key]).is_absolute():
            parser.error(f"Set {key} to an absolute path")
    for version in (["v10.1", "v10.2"] if args.control else [args.version]):
        fixed = version != "v10.1"
        twenty = version.startswith("v11.")
        source = ROOT / "v11" if twenty else ROOT
        out = (source / "output" if twenty else ROOT) / version / "candidate"
        frames = "20" if twenty else "5"
        command = ["env", f"CAPTURE_FRAMES={frames}", f"C30_STRIPES={int(version == 'v11.1')}", f"C30_MIPU={int(version == 'v11.2')}", "TWOF_PREPARE_B=1", "PLAIN_NEF=1",
                   "C30_AUTO=1", f"C30_EXPOSURE={int(fixed)}", "NATIVE_NEF=0",
                   "bash", "compile-observer.sh"]
        if sys.platform == "win32":
            command = ["wsl", "--exec", *command]
        subprocess.run(command, cwd=ROOT, check=True)
        subprocess.run([sys.executable, "build_observer.py", "--frames", frames,
                        *(["--series", version] if twenty else []),
                        "--exposure-fix" if fixed else "--c30", "--out", str(out)],
                       cwd=ROOT, check=True)
        (out / "build").mkdir(exist_ok=True)
        for name in ("symbols.txt", "observer.code"):
            shutil.copyfile(source / "build" / name, out / "build" / name)


if __name__ == "__main__":
    main()
