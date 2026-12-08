"""Generate CST's own tiny solid-colour UI surface; no original game assets."""
import argparse
import struct
import tempfile
from pathlib import Path

ASSET = Path("gamedata/textures/cst/menu_fill.dds")

def payload():
    # DDS_HEADER, 4x4 uncompressed A8R8G8B8. All pixels white; the native
    # renderer supplies each surface's colour using vertex/texture tint.
    header = [
        124, 0x100F, 4, 4, 16, 0, 0,
        *([0] * 11),
        32, 0x41, 0, 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000,
        0x1000, 0, 0, 0, 0,
    ]
    assert len(header) == 31
    return b"DDS " + struct.pack("<31I", *header) + b"\xff" * 64

def generate(stage):
    asset = stage / ASSET
    asset.parent.mkdir(parents=True, exist_ok=True)
    data = payload()
    if asset.exists():
        if not asset.is_file() or asset.read_bytes() != data:
            raise ValueError(f"Refusing to overwrite an unrelated resource: {asset}")
    else:
        asset.write_bytes(data)
    return asset

def self_test():
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        original = root / "fsgame.ltx"
        original.write_bytes(b"untouched")
        target = generate(root)
        data = target.read_bytes()
        assert len(data) == 192 and data[:4] == b"DDS "
        assert struct.unpack_from("<5I", data, 4) == (124, 0x100F, 4, 4, 16)
        assert data[128:] == b"\xff" * 64
        assert generate(root).read_bytes() == data
        target.write_bytes(b"unrelated")
        try:
            generate(root)
        except ValueError:
            pass
        else:
            raise AssertionError("Unrelated asset was accepted")
        assert original.read_bytes() == b"untouched"
        assert target.read_bytes() == b"unrelated"
    print("PASS original native UI texture generation and collision refusal")

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stage", type=Path, nargs="?")
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        self_test()
    elif args.stage is not None:
        print(generate(args.stage))
    else:
        parser.error("Provide a staging directory or --self-test")
