"""Exercise the app launcher with the three real ARM binaries in a private fixture."""
import argparse
import hashlib
import importlib.util
from pathlib import Path
import shutil
import subprocess


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("eq2", "candidate", "successor", "candidate_writer", "eq2_reader"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    expected = "4244b133cec55307ab61999fbdda1da27f5ccd326bbb3bd5152afb621960048a"
    assert digest(args.eq2) == expected
    assert len({expected, digest(args.candidate), digest(args.successor)}) == 3
    fixture = Path(__file__).resolve().parents[2] / "tools/prototype-ui/tests/persistent_test.py"
    spec = importlib.util.spec_from_file_location("persistent_test", fixture)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    test = module.PersistenceTest()
    test.setUp()
    try:
        slot = test.root / "persist/bundles/p4-bb4720d565220646/app"
        slot.parent.mkdir(parents=True)
        test.app.rename(slot)
        (test.root / "run/radio4g-app-root").write_text(str(slot) + "\n")
        data = test.root / "preferences"
        data.mkdir(mode=0o700)

        def service(*argv):
            result = test.run_service(*argv)
            if result.returncode:
                raise RuntimeError(result.stdout + result.stderr)

        def install(binary):
            shutil.copyfile(binary, test.new)
            service("update", test.new, digest(binary))
            assert digest(slot / "current/radio4g-ui") == digest(binary)

        def preferences(probe, action):
            subprocess.run(["qemu-arm", "-L", "/usr/arm-linux-gnueabihf",
                            probe, action, data], check=True)

        install(args.eq2)
        install(args.candidate)
        preferences(args.candidate_writer, "write")
        service("rollback")
        assert digest(slot / "current/radio4g-ui") == expected
        preferences(args.eq2_reader, "read")
        install(args.candidate)
        install(args.successor)
        service("rollback")
        assert digest(slot / "current/radio4g-ui") == digest(args.candidate)
        print("PASS EQ2 -> A -> EQ2, preferences and EQ read by EQ2, A -> B -> A")
    finally:
        test.tearDown()


if __name__ == "__main__":
    main()
