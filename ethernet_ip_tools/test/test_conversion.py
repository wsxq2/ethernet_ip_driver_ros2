from pathlib import Path

import pytest
import yaml

from ethernet_ip_tools.eds_to_yaml import convert, main, parse_eds

CONFIG = Path(__file__).resolve().parents[2] / "ethernet_ip_examples" / "config"
EDS = CONFIG / "generic_io.eds"


@pytest.fixture
def document():
    return parse_eds(EDS.read_bytes())


def test_eds_to_yaml(tmp_path):
    output = tmp_path / "device.yaml"
    main([str(EDS), str(output)])
    assert yaml.safe_load(output.read_text()) == yaml.safe_load(
        (CONFIG / "generic_io.yaml").read_text()
    )


def test_field_metadata(tmp_path):
    source = tmp_path / "device.eds"
    source.write_text(EDS.read_text().replace(
        '"TargetSpeed","",""', '"TargetSpeed","m/s","底盘线速度，向前为正"'
    ).replace('"Enable","",""', '"Enable","","使能"'), encoding="utf-8")
    output = tmp_path / "device.yaml"
    main([str(source), str(output)])
    enable, speed, counter = yaml.safe_load(output.read_text())["assemblies"][100]["fields"]
    assert enable["description"] == "使能" and "unit" not in enable
    assert speed["unit"] == "m/s"
    assert speed["description"] == "底盘线速度，向前为正"
    assert "description" not in counter and "unit" not in counter


def test_shared_layout_and_wide_point(document):
    connections = document["Connection Manager"]
    second = connections["Connection1"].copy()
    second[14] = "20 04 2C 64 2D 00 01 02"
    connections["Connection2"] = second
    unsupported = second.copy()
    unsupported[0] = 0x02010002
    connections["Connection3"] = unsupported
    result = convert(document)
    assert set(result["assemblies"]) == {100, 101, 513}
    assert set(result["connections"]) == {"Connection1", "Connection2"}
    assert result["connections"]["Connection2"]["input"]["assembly"] == 513


def test_gaps_and_unnamed_members(document):
    document["Assembly"]["Assem1"][6:] = [3, "", 1, "Param1", 4, "Param99", 32, "Param2"]
    output = convert(document)["assemblies"][100]
    assert output["fields"][0]["bit"] == 3
    assert output["fields"][1]["offset"] == 1
    document["Assembly"]["Assem1"][6:] = []
    assert convert(document)["assemblies"][100] == {"size": 7, "fields": []}


@pytest.mark.parametrize("path", [
    "20 04 2C [Param99] 2C 65", "20 04 2C 64", "20 04 2C 64 2C 64",
])
def test_bad_path(document, path):
    document["Connection Manager"]["Connection1"][14] = path
    with pytest.raises(ValueError, match="Connection1"):
        convert(document)


@pytest.mark.parametrize("members", [
    ["", "Param99"], [1, "", 32, "Param2"], [64, "Param2"],
    [8, "Param4", 8, "Param4"], [64, ""],
])
def test_bad_members(document, members):
    document["Assembly"]["Assem1"][6:] = members
    with pytest.raises(ValueError, match="Assem1"):
        convert(document)


def test_failure_preserves_existing_file(tmp_path):
    source = tmp_path / "invalid.eds"
    source.write_text(EDS.read_text().replace("[Param6]", "[Param99]"))
    destination = tmp_path / "existing.yaml"
    destination.write_text("original")
    with pytest.raises(SystemExit) as result:
        main([str(source), str(destination)])
    assert result.value.code != 0
    assert destination.read_text() == "original"
    assert len(list(tmp_path.iterdir())) == 2


@pytest.mark.parametrize("assembly,instance,limit", [
    ("Assem1", 100, 65529), ("Assem2", 101, 65533),
])
def test_large_size(document, assembly, instance, limit):
    record = document["Assembly"][assembly]
    record[2] = limit
    assert convert(document)["assemblies"][instance]["size"] == limit
    record[2] += 1
    with pytest.raises(ValueError, match="Large Forward Open"):
        convert(document)
