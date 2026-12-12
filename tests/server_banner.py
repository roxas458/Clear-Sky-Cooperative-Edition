"""Use the CI server checks when invoking a standalone script from tests/."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "ci"))
try:
    from server_ready import check_banner
finally:
    sys.path.pop(0)
