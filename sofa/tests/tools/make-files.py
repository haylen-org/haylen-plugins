"""Writes the SOFA files of the tests into `data/`, each a few directions of short responses whose samples the tests know.

Run it from the folder `tests` with `uv run --no-project --with netCDF4 --with numpy python tools/make-files.py`.
"""

from pathlib import Path

import netCDF4
import numpy


class TestFiles:
    """Four directions of 16 samples at 48000 hertz. The left ear of a direction hears one sample of 0.125 for its place in the file, the right ear hears the negative of it, and the right ear is 2 samples late."""

    OUTPUT = Path("data")
    SAMPLE_RATE = 48000.0
    LENGTH = 16
    ONSET = 3
    EAR = 0.09
    DIRECTIONS = ((0.0, 0.0), (90.0, 0.0), (180.0, 0.0), (270.0, 45.0))

    @staticmethod
    def write_variable(file: netCDF4.Dataset, name: str, dimensions: tuple[str, ...], values: numpy.ndarray, kind: str | None = None, units: str | None = None) -> None:
        variable = file.createVariable(name, "f8", dimensions)
        variable[:] = values
        if kind is not None:
            variable.Type = kind
        if units is not None:
            variable.Units = units

    @staticmethod
    def write_file(name: str, convention: str, receivers: int) -> None:
        responses = numpy.zeros((len(TestFiles.DIRECTIONS), receivers, TestFiles.LENGTH))
        for index in range(len(TestFiles.DIRECTIONS)):
            for receiver in range(receivers):
                responses[index, receiver, TestFiles.ONSET] = 0.125 * (index + 1) * (1.0 if receiver == 0 else -1.0)

        ears = numpy.zeros((receivers, 3, 1))
        ears[0, 1, 0] = TestFiles.EAR
        ears[1, 1, 0] = -TestFiles.EAR
        delays = numpy.zeros((1, receivers))
        delays[0, 1] = 2.0

        with netCDF4.Dataset(TestFiles.OUTPUT / name, "w", format="NETCDF4") as file:
            file.setncatts(
                {
                    "Conventions": "SOFA",
                    "Version": "2.1",
                    "SOFAConventions": convention,
                    "SOFAConventionsVersion": "1.0",
                    "DataType": "FIR",
                    "RoomType": "free field",
                    "Title": "Haylen test",
                    "License": "MIT",
                }
            )
            for dimension, size in (("I", 1), ("C", 3), ("R", receivers), ("E", 1), ("N", TestFiles.LENGTH), ("M", len(TestFiles.DIRECTIONS))):
                file.createDimension(dimension, size)

            sources = numpy.array([[azimuth, elevation, 1.0] for azimuth, elevation in TestFiles.DIRECTIONS])
            TestFiles.write_variable(file, "ListenerPosition", ("I", "C"), numpy.zeros((1, 3)), "cartesian", "metre")
            TestFiles.write_variable(file, "ListenerUp", ("I", "C"), numpy.array([[0.0, 0.0, 1.0]]), "cartesian", "metre")
            TestFiles.write_variable(file, "ListenerView", ("I", "C"), numpy.array([[1.0, 0.0, 0.0]]), "cartesian", "metre")
            TestFiles.write_variable(file, "ReceiverPosition", ("R", "C", "I"), ears, "cartesian", "metre")
            TestFiles.write_variable(file, "SourcePosition", ("M", "C"), sources, "spherical", "degree, degree, metre")
            TestFiles.write_variable(file, "EmitterPosition", ("E", "C", "I"), numpy.zeros((1, 3, 1)), "cartesian", "metre")
            TestFiles.write_variable(file, "Data.IR", ("M", "R", "N"), responses)
            TestFiles.write_variable(file, "Data.SamplingRate", ("I",), numpy.array([TestFiles.SAMPLE_RATE]), None, "hertz")
            TestFiles.write_variable(file, "Data.Delay", ("I", "R"), delays)

    @staticmethod
    def main() -> None:
        TestFiles.OUTPUT.mkdir(parents=True, exist_ok=True)
        TestFiles.write_file("head.sofa", "SimpleFreeFieldHRIR", 2)
        TestFiles.write_file("room.sofa", "SingleRoomDRIR", 2)
        TestFiles.write_file("three-receivers.sofa", "SimpleFreeFieldHRIR", 3)

        whole = (TestFiles.OUTPUT / "head.sofa").read_bytes()
        (TestFiles.OUTPUT / "damaged.sofa").write_bytes(whole[: len(whole) // 2])


if __name__ == "__main__":
    TestFiles.main()
