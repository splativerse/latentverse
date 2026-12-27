"""The registry, input edits and actual rule reads agree through the CLI."""
import json
import subprocess
import sys


def read(*args, data=None):
    return json.loads(subprocess.check_output([sys.argv[1], *args], text=True, input=data))


schema = read("--schema")
assert schema["format"] == "latentverse.schema/1"
assert schema["root"] == {"id": "founder", "kind": "founder"}
assert schema["mutations"]["inPlace"] is False
assert schema["mutations"]["kept"]["addEntries"] is False
assert schema["providers"] == []
for edge in schema["edges"]:
    assert edge["parent"] in schema["kinds"]
    for child in edge["children"]:
        assert child["child"] in schema["kinds"]
        assert any(p["name"] == child["count"] and edge["parent"] in p["kinds"] for p in schema["properties"])

original = read("3", "--inspect", "c1.eyes")
assert original["reads"] == [{"id": "c1", "property": "genes"}]
override = read("3", "--set", "c1.eyes=green", "--inspect", "c1.eyes")
assert override["origin"] == "stated" and override["value"] == "green" and not override["reads"]
assert read("3", "--inspect", "c1.eyes") == original
kept = subprocess.check_output([sys.argv[1], "3", "--keep"], text=True)
assert read("-", "--inspect", "c1.eyes", data=kept)["value"] == original["value"]
bad = subprocess.run([sys.argv[1], "-", "--set", "newperson.born=1735", "--inspect", "newperson.born"],
                     input=kept, text=True, capture_output=True)
assert bad.returncode and "kept file" in bad.stderr and not bad.stdout
