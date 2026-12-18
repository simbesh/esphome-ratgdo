"""Exercise ESPHome validation and the same interpolation used by the firmware."""

from pathlib import Path
import subprocess
import sys

from esphome import config_validation as cv
import pytest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))

from components.ratgdo import TRAVEL_PROFILE_SCHEMA, validate_protocol  # noqa: E402


def profile():
    return {
        "opening": {
            "points": [
                {"time": "0%", "position": "0%"},
                {"time": "25%", "position": "10%"},
                {"time": "100%", "position": "100%"},
            ]
        },
        "closing": {
            "stop_lead": "120ms",
            "points": [
                {"time": "0%", "position": "100%"},
                {"time": "60%", "position": "20%"},
                {"time": "100%", "position": "0%"},
            ],
        },
    }


def test_profile():
    parsed = TRAVEL_PROFILE_SCHEMA(profile())
    assert parsed["opening"]["points"][1] == {"time": 0.25, "position": 0.1}
    assert parsed["opening"]["stop_lead"].total_milliseconds == 0
    assert parsed["closing"]["stop_lead"].total_milliseconds == 120
    assert parsed["opening_start_delay"].total_milliseconds == 0


def test_opening_start_delay():
    parsed = TRAVEL_PROFILE_SCHEMA({**profile(), "opening_start_delay": "430ms"})
    assert parsed["opening_start_delay"].total_milliseconds == 430
    for invalid in ("-1ms", "5001ms"):
        with pytest.raises(cv.Invalid):
            TRAVEL_PROFILE_SCHEMA({**profile(), "opening_start_delay": invalid})


@pytest.mark.parametrize(
    ("direction", "index", "field", "value"),
    [
        ("opening", 0, "time", "2%"),
        ("opening", 1, "time", "0%"),
        ("opening", 1, "position", "100%"),
        ("opening", 1, "position", "99.999999%"),
        ("opening", 1, "position", float("nan")),
        ("closing", 1, "time", "101%"),
        ("closing", 1, "time", "100%"),
        ("closing", 0, "position", "0%"),
        ("closing", 1, "position", "0%"),
        ("closing", 2, "position", "1%"),
    ],
)
def test_invalid_curve(direction, index, field, value):
    config = profile()
    config[direction]["points"][index][field] = value
    with pytest.raises(cv.Invalid):
        TRAVEL_PROFILE_SCHEMA(config)


def test_reversed_segment():
    config = profile()
    config["closing"]["points"].insert(2, {"time": "80%", "position": "30%"})
    with pytest.raises(cv.Invalid):
        TRAVEL_PROFILE_SCHEMA(config)


def test_requires_both_directions():
    with pytest.raises(cv.Invalid):
        TRAVEL_PROFILE_SCHEMA({"opening": profile()["opening"]})


def test_negative_lead():
    config = profile()
    config["opening"]["stop_lead"] = "-1ms"
    with pytest.raises(cv.Invalid):
        TRAVEL_PROFILE_SCHEMA(config)


@pytest.mark.parametrize(
    "settings",
    [
        {"protocol": "secplusv1"},
        {"protocol": "drycontact"},
        {"protocol": "secplusv2", "encoder_sensor": "encoder"},
    ],
)
def test_incompatible_protocol(settings):
    with pytest.raises(cv.Invalid, match="requires Security"):
        validate_protocol({**settings, "travel_profile": profile()})


def test_firmware_interpolation(tmp_path):
    executable = tmp_path / "travel_profile"
    subprocess.run(
        [
            "c++",
            "-std=c++17",
            "-Wall",
            "-Wextra",
            "-Werror",
            "-I",
            ROOT,
            Path(__file__).with_suffix(".cpp"),
            "-o",
            executable,
        ],
        check=True,
    )
    subprocess.run([executable], check=True)
