"""Writes `content/heads/sphere.sofa`, a small SOFA file of the convention `SimpleFreeFieldHRIR` with the responses of a spherical head, which the sample loads.

Run it from the folder of the sample with `uv run --no-project --with netCDF4 --with numpy python tools/make-head.py`.
"""

import math
from pathlib import Path

import netCDF4
import numpy


class HeadFile:
    """The responses of a sphere of the size of a head, 36 directions of 64 samples at 44100 hertz, so the plugin resamples them to the rate of the mixer."""

    OUTPUT = Path("content/heads/sphere.sofa")
    SAMPLE_RATE = 44100.0
    LENGTH = 64
    RADIUS = 0.0875
    SPEED_OF_SOUND = 343.0
    AZIMUTHS = range(0, 360, 30)
    ELEVATIONS = (-30.0, 0.0, 30.0)
    ONSET = 4

    @staticmethod
    def response(lateral: float, ear: int) -> numpy.ndarray:
        """The response of one ear to a source whose lateral angle grows toward the left ear, with the delay of the path around the sphere and the shade of the head on the far ear."""
        facing = lateral if ear == 0 else -lateral
        delay = HeadFile.RADIUS / HeadFile.SPEED_OF_SOUND * (abs(facing) + math.sin(abs(facing))) if facing < 0 else 0.0
        start = HeadFile.ONSET + round(delay * HeadFile.SAMPLE_RATE)
        gain = 0.6 + 0.4 * math.sin(facing)
        samples = numpy.zeros(HeadFile.LENGTH)
        for index in range(start, HeadFile.LENGTH):
            samples[index] = gain * math.exp(-(index - start) / 3.0) * (1.0 if index == start else 0.25)
        return samples

    @staticmethod
    def write_variable(file: netCDF4.Dataset, name: str, dimensions: tuple[str, ...], values: numpy.ndarray, kind: str | None, units: str | None) -> None:
        variable = file.createVariable(name, "f8", dimensions)
        variable[:] = values
        if kind is not None:
            variable.Type = kind
        if units is not None:
            variable.Units = units

    @staticmethod
    def main() -> None:
        directions = [(azimuth, elevation) for elevation in HeadFile.ELEVATIONS for azimuth in HeadFile.AZIMUTHS]
        responses = numpy.zeros((len(directions), 2, HeadFile.LENGTH))
        for index, (azimuth, elevation) in enumerate(directions):
            lateral = math.asin(math.sin(math.radians(azimuth)) * math.cos(math.radians(elevation)))
            responses[index, 0] = HeadFile.response(lateral, 0)
            responses[index, 1] = HeadFile.response(lateral, 1)

        HeadFile.OUTPUT.parent.mkdir(parents=True, exist_ok=True)
        with netCDF4.Dataset(HeadFile.OUTPUT, "w", format="NETCDF4") as file:
            attributes = {
                "Conventions": "SOFA",
                "Version": "2.1",
                "SOFAConventions": "SimpleFreeFieldHRIR",
                "SOFAConventionsVersion": "1.0",
                "APIName": "Haylen Audio SOFA plugin sample",
                "APIVersion": "1.0",
                "AuthorContact": "",
                "Organization": "",
                "License": "MIT",
                "DataType": "FIR",
                "RoomType": "free field",
                "Title": "Spherical head",
                "DateCreated": "2026-12-21 00:00:00",
                "DateModified": "2026-12-21 00:00:00",
                "DatabaseName": "Haylen",
                "ListenerShortName": "sphere",
            }
            file.setncatts(attributes)
            for name, size in (("I", 1), ("C", 3), ("R", 2), ("E", 1), ("N", HeadFile.LENGTH), ("M", len(directions))):
                file.createDimension(name, size)

            HeadFile.write_variable(file, "ListenerPosition", ("I", "C"), numpy.zeros((1, 3)), "cartesian", "metre")
            HeadFile.write_variable(file, "ListenerUp", ("I", "C"), numpy.array([[0.0, 0.0, 1.0]]), "cartesian", "metre")
            HeadFile.write_variable(file, "ListenerView", ("I", "C"), numpy.array([[1.0, 0.0, 0.0]]), "cartesian", "metre")
            HeadFile.write_variable(file, "ReceiverPosition", ("R", "C", "I"), numpy.array([[[0.0], [HeadFile.RADIUS], [0.0]], [[0.0], [-HeadFile.RADIUS], [0.0]]]), "cartesian", "metre")
            sources = numpy.array([[azimuth, elevation, 1.2] for azimuth, elevation in directions])
            HeadFile.write_variable(file, "SourcePosition", ("M", "C"), sources, "spherical", "degree, degree, metre")
            HeadFile.write_variable(file, "EmitterPosition", ("E", "C", "I"), numpy.zeros((1, 3, 1)), "cartesian", "metre")
            HeadFile.write_variable(file, "Data.IR", ("M", "R", "N"), responses, None, None)
            HeadFile.write_variable(file, "Data.SamplingRate", ("I",), numpy.array([HeadFile.SAMPLE_RATE]), None, "hertz")
            HeadFile.write_variable(file, "Data.Delay", ("I", "R"), numpy.zeros((1, 2)), None, None)


if __name__ == "__main__":
    HeadFile.main()
