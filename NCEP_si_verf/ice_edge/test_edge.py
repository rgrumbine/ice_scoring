"""Run beside the compiled executable with netCDF4 installed."""
import subprocess
import tempfile
from pathlib import Path

from netCDF4 import Dataset


def test_edge():
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        skip = root / "skip"
        skip.touch()
        model = root / "model"
        model.write_text("2 2 lat lon area fraction thickness")
        with Dataset(root / "grid.nc", "w") as data:
            data.createDimension("n", 2)
            for name, values in (("lat", [[0, 0], [2, 2]]),
                                 ("lon", [[179, -179], [179, -179]]),
                                 ("fraction", [[1, 0], [0, 0]])):
                data.createVariable(name, "f4", ("n", "n"))[:] = values
        cmd = [Path(__file__).resolve().with_name("find_edge_cice"), skip,
               root / "grid.nc", "0.4", model]
        assert subprocess.check_output(cmd, text=True).splitlines() == [
            "180.000000 0.000000", "179.000000 1.000000"]
        model.write_text("3 2 lat lon area fraction thickness")
        assert subprocess.run(cmd).returncode != 0
